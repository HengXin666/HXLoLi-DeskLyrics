#include "write/git_repo.h"

#include "write/proc.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QProcess>

namespace hxdl::write {

namespace {

// 文件树下的目录最多盯这么多个, 免得占满 inotify
constexpr qsizetype kMaxWatched = 4000;

QProcess *gitProcess(QObject *parent, const QString &dir) {
    auto *p = new QProcess(parent);
    p->setProcessEnvironment(cleanEnv());
    p->setWorkingDirectory(dir);
    p->setProgram(QStringLiteral("git"));
    return p;
}

} // namespace

GitRepo::GitRepo(QObject *parent) : QObject(parent) {
    debounce_.setSingleShot(true);
    debounce_.setInterval(200);
    connect(&debounce_, &QTimer::timeout, this, &GitRepo::run);
    connect(&watch_, &QFileSystemWatcher::directoryChanged, this, &GitRepo::onDirChanged);
}

void GitRepo::setRoot(const QString &dir, const QStringList &treeDirs) {
    if (dir == root_ && treeDirs == treeDirs_)
        return;
    root_ = dir;
    treeDirs_ = treeDirs;
    top_.clear();
    prefix_.clear();
    gitDir_.clear();
    if (!watched_.isEmpty())
        watch_.removePaths(watched_.values());
    watched_.clear();
    publish({});
    locate();
}

void GitRepo::locate() {
    if (root_.isEmpty() || !QFileInfo(root_).isDir())
        return;
    QProcess *p = gitProcess(this, root_);
    const QString asked = root_;
    connect(p, &QProcess::finished, this, [this, p, asked](int code, QProcess::ExitStatus st) {
        p->deleteLater();
        if (asked != root_ || st != QProcess::NormalExit || code != 0)
            return; // 不是 Git 仓库 (或没装 git): 没有装饰
        const QStringList lines = QString::fromUtf8(p->readAllStandardOutput()).split(u'\n');
        if (lines.size() < 3)
            return;
        top_ = lines[0];
        gitDir_ = lines[1];
        prefix_ = lines[2];
        // index 与 HEAD 由 git 写临时文件再改名, 盯目录才收得到
        watched_.insert(gitDir_);
        watch_.addPath(gitDir_);
        for (const QString &d : std::as_const(treeDirs_))
            watchTree(d);
        refresh();
    });
    p->setArguments({QStringLiteral("rev-parse"), QStringLiteral("--show-toplevel"),
                     QStringLiteral("--absolute-git-dir"), QStringLiteral("--show-prefix")});
    p->start();
}

void GitRepo::watchTree(const QString &dir) {
    QStringList add;
    if (!watched_.contains(dir) && QFileInfo(dir).isDir())
        add << dir;
    QDirIterator it(dir, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext() && watched_.size() + add.size() < kMaxWatched) {
        const QString d = it.next();
        if (!watched_.contains(d))
            add << d;
    }
    for (const QString &d : std::as_const(add))
        watched_.insert(d);
    if (!add.isEmpty())
        watch_.addPaths(add);
}

void GitRepo::onDirChanged(const QString &dir) {
    const QStringList live = watch_.directories(); // 删掉的目录已不在监视里
    watched_ = QSet<QString>(live.begin(), live.end());
    if (dir != gitDir_)
        watchTree(dir);
    refresh();
}

void GitRepo::refresh() {
    if (!top_.isEmpty())
        debounce_.start();
}

void GitRepo::run() {
    if (proc_) {
        again_ = true;
        return;
    }
    proc_ = gitProcess(this, root_);
    const QString asked = root_;
    connect(proc_, &QProcess::finished, this, [this, asked](int code, QProcess::ExitStatus st) {
        QProcess *p = std::exchange(proc_, nullptr);
        p->deleteLater();
        // 换了仓库时这次的结果作废, 但排着的那次照跑
        if (asked == root_ && st == QProcess::NormalExit && code == 0)
            publish(foldStatus(parsePorcelainV2(p->readAllStandardOutput()), prefix_));
        if (std::exchange(again_, false))
            refresh();
    });
    // 不拿 index 锁也不回写 index, 免得自己触发 .git 的监视
    proc_->setArguments({QStringLiteral("--no-optional-locks"), QStringLiteral("status"),
                         QStringLiteral("--porcelain=v2"), QStringLiteral("-z"), QStringLiteral("--branch"),
                         QStringLiteral("--untracked-files=all"), QStringLiteral("--ignored=matching"),
                         QStringLiteral("--"), QStringLiteral(".")});
    proc_->start();
}

void GitRepo::publish(const QJsonObject &s) {
    if (s == state_)
        return;
    state_ = s;
    emit changed();
}

GitRepo::Base GitRepo::headText(const QString &rel) const {
    if (top_.isEmpty() || state_.value(QStringLiteral("head")).toString().isEmpty())
        return {};
    QProcess p;
    p.setProcessEnvironment(cleanEnv());
    p.setWorkingDirectory(root_);
    p.start(QStringLiteral("git"),
            {QStringLiteral("--no-optional-locks"), QStringLiteral("show"), QStringLiteral("HEAD:./") + rel});
    if (!p.waitForFinished(3000) || p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0)
        return {};
    return {true, p.readAllStandardOutput()};
}

} // namespace hxdl::write
