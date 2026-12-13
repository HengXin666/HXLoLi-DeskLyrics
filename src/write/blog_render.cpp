#include "write/blog_render.h"

#include "app/app_names.h"
#include "write/proc.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QProcess>
#include <QStandardPaths>

namespace hxdl::write {

namespace {
constexpr int kErrMax = 4000;
} // namespace

BlogRender::BlogRender(QObject *parent) : QObject(parent) {}

BlogRender::~BlogRender() {
    stop();
}

void BlogRender::fatal(const QString &text) {
    emit event(QJsonObject{{QStringLiteral("type"), QStringLiteral("fatal")}, {QStringLiteral("error"), text}});
}

bool BlogRender::ensure(const QString &script, const QString &repo, const QString &liveBase) {
    const QString key = script + u'\n' + repo + u'\n' + liveBase;
    if (proc_ && key == key_)
        return true;
    stop();
    if (repo.isEmpty())
        return false;
    const QString node = QStandardPaths::findExecutable(QStringLiteral("node"));
    if (node.isEmpty()) {
        fatal(QStringLiteral("找不到 node: 预览用博客自己的 Docusaurus 渲染, 需要 Node.js"));
        return false;
    }
    if (!QFileInfo::exists(repo + QStringLiteral("/node_modules/@docusaurus/mdx-loader"))) {
        fatal(QStringLiteral("博客仓库还没装依赖: 在 %1 里跑 npm ci").arg(repo));
        return false;
    }
    key_ = key;
    out_.clear();
    err_.clear();
    proc_ = new QProcess(this);
    proc_->setWorkingDirectory(repo);
    connect(proc_, &QProcess::readyReadStandardOutput, this, [this] {
        out_ += proc_->readAllStandardOutput();
        for (qsizetype i; (i = out_.indexOf('\n')) >= 0;) {
            const QJsonObject m = QJsonDocument::fromJson(out_.left(i)).object();
            out_.remove(0, i + 1);
            if (!m.isEmpty())
                emit event(m);
        }
    });
    connect(proc_, &QProcess::readyReadStandardError, this, [this] {
        err_ += QString::fromUtf8(proc_->readAllStandardError());
        if (err_.size() > kErrMax)
            err_ = err_.right(kErrMax);
    });
    connect(proc_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        proc_->deleteLater();
        proc_ = nullptr;
        key_.clear();
        fatal(QStringLiteral("预览渲染进程起不来: node 无法运行"));
    });
    connect(proc_, &QProcess::finished, this, [this](int code) {
        const QString tail = err_.trimmed();
        proc_->deleteLater();
        proc_ = nullptr;
        key_.clear();
        fatal(QStringLiteral("预览渲染进程退出了 (退出码 %1), 下次编辑时重启\n%2").arg(code).arg(tail.right(1200)));
    });
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u'/' + kAppId +
                          QStringLiteral("/blog-style");
    startInGroup(proc_, node, {script, repo, liveBase, cache});
    return true;
}

void BlogRender::render(const QString &script, const QString &repo, const QString &liveBase, const QString &rel,
                        const QString &text) {
    if (!ensure(script, repo, liveBase))
        return;
    const QJsonObject req{{QStringLiteral("id"), ++seq_}, {QStringLiteral("rel"), rel}, {QStringLiteral("text"), text}};
    proc_->write(QJsonDocument(req).toJson(QJsonDocument::Compact) + '\n');
}

void BlogRender::stop() {
    if (QProcess *p = std::exchange(proc_, nullptr)) {
        p->disconnect(this);
        stopGroup(p);
        p->deleteLater();
    }
    key_.clear();
}

} // namespace hxdl::write
