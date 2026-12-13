#include "write/publisher.h"

#include "app/app_names.h"

#include "write/posts.h"
#include "write/proc.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <memory>

namespace hxdl::write {

namespace {

constexpr int kChecksEveryMs = 20000;
constexpr int kChecksRounds = 180; // 1 小时
constexpr int kNoChecksRounds = 6; // 2 分钟仍没有检查就当仓库没配检查
constexpr int kDeployEveryMs = 30000;
constexpr int kDeployRounds = 60;
constexpr int kHeaderMax = 72;
constexpr int kLogLines = 400;

QString worktreeRoot() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QLatin1Char('/') + kAppId +
           QStringLiteral("/write-worktrees");
}

QString lastLine(const QString &s) {
    const QStringList lines = s.trimmed().split(u'\n');
    return lines.isEmpty() ? QString() : lines.last().trimmed();
}

} // namespace

Publisher::Publisher(QObject *parent) : QObject(parent), timer_(new QTimer(this)) {
    timer_->setSingleShot(true);
}

Publisher::~Publisher() {
    if (proc_)
        stopGroup(proc_);
}

QJsonObject Publisher::state() const {
    QJsonArray stages;
    for (const Stage &s : stages_)
        stages << QJsonObject{{QStringLiteral("label"), s.label}, {QStringLiteral("status"), s.status}};
    return QJsonObject{{QStringLiteral("phase"), phase_},
                       {QStringLiteral("dryRun"), dryRun_},
                       {QStringLiteral("doc"), doc_},
                       {QStringLiteral("stages"), stages},
                       {QStringLiteral("log"), log_.join(u'\n')},
                       {QStringLiteral("prUrl"), prUrl_},
                       {QStringLiteral("liveUrl"), liveUrl_},
                       {QStringLiteral("branch"), branch_},
                       {QStringLiteral("error"), error_}};
}

void Publisher::emitState() {
    emit changed(state());
}

void Publisher::log(const QString &line) {
    static const QRegularExpression ansi(QStringLiteral("\x1b\\[[0-9;]*[A-Za-z]"));
    for (const QString &l : QString(line).remove(ansi).split(u'\n'))
        log_ << l;
    if (log_.size() > kLogLines)
        log_.erase(log_.begin(), log_.begin() + (log_.size() - kLogLines));
    emitState();
}

void Publisher::start(const Profile &p, const QString &docRel, bool dryRun) {
    if (busy_)
        return;
    p_ = p;
    doc_ = docRel;
    dryRun_ = dryRun;
    busy_ = true;
    phase_ = QStringLiteral("running");
    at_ = -1;
    wt_.clear();
    branch_.clear();
    prUrl_.clear();
    liveUrl_.clear();
    error_.clear();
    log_.clear();
    files_.clear();
    buildStages();
    next();
}

void Publisher::cancel() {
    if (!busy_)
        return;
    timer_->stop();
    if (QProcess *p = std::exchange(proc_, nullptr)) {
        p->disconnect(this);
        stopGroup(p);
        p->deleteLater();
    }
    finish(prUrl_.isEmpty() ? QStringLiteral("已取消") : QStringLiteral("已取消, PR 保留: ") + prUrl_);
}

void Publisher::next() {
    if (at_ >= 0 && stages_[at_].status == QLatin1String("run"))
        stages_[at_].status = QStringLiteral("ok");
    if (++at_ >= stages_.size()) {
        finish({});
        return;
    }
    stages_[at_].status = QStringLiteral("run");
    emitState();
    stages_[at_].run();
}

void Publisher::skip() {
    stages_[at_].status = QStringLiteral("skip");
    next();
}

void Publisher::finish(const QString &error) {
    timer_->stop();
    if (!error.isEmpty() && at_ >= 0 && at_ < stages_.size())
        stages_[at_].status = QStringLiteral("fail");
    error_ = error;
    phase_ = error.isEmpty() ? QStringLiteral("done") : QStringLiteral("failed");
    if (!error.isEmpty())
        log(QStringLiteral("✗ ") + error);
    cleanup();
    busy_ = false;
    emitState();
}

void Publisher::cleanup() {
    if (wt_.isEmpty())
        return;
    auto git = [this](const QStringList &args) {
        QProcess g;
        g.setProcessEnvironment(cleanEnv());
        g.start(QStringLiteral("git"), QStringList{QStringLiteral("-C"), p_.repo} + args);
        g.waitForFinished(15000);
    };
    git({QStringLiteral("worktree"), QStringLiteral("remove"), QStringLiteral("--force"), wt_});
    // 推送过的分支留在远端由 PR 管; 本地分支只是 worktree 的落脚点
    git({QStringLiteral("branch"), QStringLiteral("-D"), branch_});
    log(QStringLiteral("已删除 worktree ") + wt_);
    wt_.clear();
}

void Publisher::run(const QString &cwd, const QString &program, const QStringList &args, Done done, bool allowFail) {
    log(QStringLiteral("$ ") + program + u' ' + args.join(u' '));
    proc_ = new QProcess(this);
    proc_->setWorkingDirectory(cwd);
    proc_->setProcessChannelMode(QProcess::MergedChannels);
    auto out = std::make_shared<QString>();
    connect(proc_, &QProcess::readyRead, this, [this, out] {
        const QString chunk = QString::fromUtf8(proc_->readAll());
        *out += chunk;
        if (!chunk.trimmed().isEmpty())
            log(chunk.trimmed());
    });
    connect(proc_, &QProcess::finished, this, [this, done, allowFail, program, out](int code, QProcess::ExitStatus st) {
        QProcess *p = std::exchange(proc_, nullptr);
        const QString tail = QString::fromUtf8(p->readAll());
        p->deleteLater();
        *out += tail;
        if (!tail.trimmed().isEmpty())
            log(tail.trimmed());
        const QString rest = out->trimmed();
        if (!busy_)
            return;
        if (st != QProcess::NormalExit || (code != 0 && !allowFail)) {
            finish(QStringLiteral("%1 失败 (退出码 %2)").arg(program).arg(code));
            return;
        }
        done(code, rest);
    });
    connect(proc_, &QProcess::errorOccurred, this, [this, program](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart && busy_)
            finish(program + QStringLiteral(" 启动失败, 检查是否已安装并在 PATH 里"));
    });
    startInGroup(proc_, program, args);
}

void Publisher::later(int ms, std::function<void()> fn) {
    timer_->disconnect();
    connect(timer_, &QTimer::timeout, this, std::move(fn));
    timer_->start(ms);
}

QString Publisher::tokens(QString text) const {
    Tokens t = dateTokens(nowIn(p_));
    t[QStringLiteral("action")] = action_;
    t[QStringLiteral("kind")] = kind_;
    t[QStringLiteral("file")] = doc_;
    t[QStringLiteral("branch")] = branch_;
    t[QStringLiteral("route")] = route_;
    t[QStringLiteral("slug")] = slugify(title_);
    t[QStringLiteral("title")] = title_;
    return expand(text, t);
}

// 文档里相对路径引用且在仓库里存在的文件 (图片等)
QStringList Publisher::referencedFiles() const {
    static const QRegularExpression ref(
        QStringLiteral(R"(\]\(\s*<?([^)\s>]+)>?(?:\s+"[^"]*")?\s*\)|src=["']([^"']+)["'])"));
    const QDir docDir = QFileInfo(resolveInRepo(p_, doc_)).absoluteDir();
    QStringList out;
    for (auto it = ref.globalMatch(docText_); it.hasNext();) {
        const auto m = it.next();
        QString target = m.captured(1).isEmpty() ? m.captured(2) : m.captured(1);
        target = QUrl::fromPercentEncoding(target.section(u'#', 0, 0).toUtf8());
        if (target.isEmpty() || target.contains(QLatin1String("://")) || target.startsWith(u'/'))
            continue;
        const QString abs = QDir::cleanPath(docDir.filePath(target));
        if (!abs.startsWith(p_.repo + u'/') || !QFileInfo(abs).isFile())
            continue;
        const QString rel = QDir(p_.repo).relativeFilePath(abs);
        if (!out.contains(rel) && rel != doc_)
            out << rel;
    }
    return out;
}

void Publisher::buildStages() {
    stages_ = {
        {QStringLiteral("准备"),
         [this] {
             const QString abs = resolveInRepo(p_, doc_);
             QFile f(abs);
             if (abs.isEmpty() || !f.open(QIODevice::ReadOnly))
                 return finish(QStringLiteral("读不到文档 ") + doc_);
             docText_ = QString::fromUtf8(f.readAll());
             for (const char *tool : {"git", "gh"})
                 if (QStandardPaths::findExecutable(QString::fromLatin1(tool)).isEmpty())
                     return finish(QString::fromLatin1(tool) + QStringLiteral(" 不在 PATH 里"));
             const Kind *k = p_.kindOf(doc_);
             kind_ = k ? k->label : QString();
             title_ = frontMatterField(docText_, QStringLiteral("title"));
             if (title_.isEmpty())
                 title_ = QFileInfo(doc_).completeBaseName();
             route_ = routeOf(p_, doc_, docText_);
             files_ = QStringList{doc_} + referencedFiles();
             branch_ = tokens(p_.publish.branch);
             log(QStringLiteral("文档 %1, 附带 %2 个文件, 分支 %3").arg(doc_).arg(files_.size() - 1).arg(branch_));
             next();
         }},
        {QStringLiteral("拉取 ") + p_.publish.base,
         [this] {
             run(p_.repo, QStringLiteral("git"),
                 {QStringLiteral("fetch"), QStringLiteral("-q"), p_.publish.remote, p_.publish.base},
                 [this](int, const QString &) { next(); });
         }},
        {QStringLiteral("建 worktree"),
         [this] {
             const QString path = worktreeRoot() + u'/' + p_.id + u'-' + QString(branch_).replace(u'/', u'-');
             QDir().mkpath(worktreeRoot());
             run(p_.repo, QStringLiteral("git"),
                 {QStringLiteral("worktree"), QStringLiteral("add"), QStringLiteral("--quiet"), QStringLiteral("-b"),
                  branch_, path, p_.publish.remote + u'/' + p_.publish.base},
                 [this, path](int, const QString &) {
                     wt_ = path;
                     next();
                 });
         }},
        {QStringLiteral("复制改动"),
         [this] {
             action_ = QFileInfo::exists(wt_ + u'/' + doc_) ? QStringLiteral("更新") : QStringLiteral("新增");
             for (const QString &rel : std::as_const(files_)) {
                 const QString dst = wt_ + u'/' + rel;
                 QDir().mkpath(QFileInfo(dst).absolutePath());
                 QFile::remove(dst);
                 if (!QFile::copy(p_.repo + u'/' + rel, dst))
                     return finish(QStringLiteral("复制失败: ") + rel);
             }
             run(wt_, QStringLiteral("git"),
                 QStringList{QStringLiteral("status"), QStringLiteral("--porcelain"), QStringLiteral("--")} + files_,
                 [this](int, const QString &out) {
                     if (out.trimmed().isEmpty())
                         return finish(QStringLiteral("和 ") + p_.publish.base + QStringLiteral(" 相比没有改动"));
                     next();
                 });
         }},
        {QStringLiteral("发布前检查"),
         [this] {
             if (p_.publish.check.trimmed().isEmpty())
                 return skip();
             for (const QString &l : std::as_const(p_.publish.checkLinks)) {
                 const QString src = p_.repo + u'/' + l;
                 if (QFileInfo::exists(src) && !QFileInfo::exists(wt_ + u'/' + l))
                     QFile::link(src, wt_ + u'/' + l);
             }
             run(wt_, QStringLiteral("bash"), {QStringLiteral("-lc"), tokens(p_.publish.check)},
                 [this](int, const QString &) {
                     for (const QString &l : std::as_const(p_.publish.checkLinks))
                         if (QFileInfo(wt_ + u'/' + l).isSymLink())
                             QFile::remove(wt_ + u'/' + l);
                     next();
                 });
         }},
        {QStringLiteral("提交"),
         [this] {
             run(wt_, QStringLiteral("git"), QStringList{QStringLiteral("add"), QStringLiteral("--")} + files_,
                 [this](int, const QString &) {
                     QString header = tokens(p_.publish.commitTitle);
                     if (header.size() > kHeaderMax)
                         log(QStringLiteral("提交标题超过 %1 字, 仓库的提交检查可能不过").arg(kHeaderMax));
                     run(wt_, QStringLiteral("git"),
                         {QStringLiteral("commit"), QStringLiteral("-m"), header, QStringLiteral("-m"),
                          tokens(p_.publish.prBody).remove(QStringLiteral("## Why")).trimmed()},
                         [this](int, const QString &) { next(); });
                 });
         }},
        {QStringLiteral("推送"),
         [this] {
             QStringList args{QStringLiteral("push")};
             if (dryRun_)
                 args << QStringLiteral("--dry-run");
             args << p_.publish.remote << QStringLiteral("HEAD:refs/heads/") + branch_;
             run(wt_, QStringLiteral("git"), args, [this](int, const QString &) { next(); });
         }},
        {QStringLiteral("开 PR"),
         [this] {
             const QStringList args{QStringLiteral("pr"),      QStringLiteral("create"),   QStringLiteral("--base"),
                                    p_.publish.base,           QStringLiteral("--head"),   branch_,
                                    QStringLiteral("--title"), tokens(p_.publish.prTitle), QStringLiteral("--body"),
                                    tokens(p_.publish.prBody)};
             if (dryRun_) {
                 log(QStringLiteral("(试运行) 将运行: gh ") + args.join(u' '));
                 return skip();
             }
             run(wt_, QStringLiteral("gh"), args, [this](int, const QString &out) {
                 prUrl_ = lastLine(out);
                 next();
             });
         }},
        {QStringLiteral("等检查通过"),
         [this] {
             if (dryRun_ || p_.publish.merge != QLatin1String("auto"))
                 return skip();
             later(kChecksEveryMs, [this] { pollChecks(1); });
         }},
        {QStringLiteral("合并"),
         [this] {
             if (dryRun_ || p_.publish.merge == QLatin1String("manual"))
                 return skip();
             // 在临时目录跑: 不让 gh 去切换 worktree 的分支
             run(QDir::tempPath(), QStringLiteral("gh"),
                 {QStringLiteral("pr"), QStringLiteral("merge"), prUrl_, QStringLiteral("--") + p_.publish.mergeMethod},
                 [this](int, const QString &) { next(); });
         }},
        {QStringLiteral("等部署"),
         [this] {
             if (!route_.isEmpty() && !p_.publish.liveUrl.isEmpty())
                 liveUrl_ = expand(p_.publish.liveUrl, {{QStringLiteral("route"), route_}});
             if (dryRun_ || p_.publish.merge == QLatin1String("manual") || p_.publish.deployWorkflow.isEmpty())
                 return skip();
             run(QDir::tempPath(), QStringLiteral("gh"),
                 {QStringLiteral("pr"), QStringLiteral("view"), prUrl_, QStringLiteral("--json"),
                  QStringLiteral("mergeCommit"), QStringLiteral("-q"), QStringLiteral(".mergeCommit.oid")},
                 [this](int, const QString &out) { pollDeploy(lastLine(out), 1); });
         }},
    };
}

void Publisher::pollChecks(int round) {
    run(
        QDir::tempPath(), QStringLiteral("gh"), {QStringLiteral("pr"), QStringLiteral("checks"), prUrl_},
        [this, round](int code, const QString &out) {
            if (code == 0)
                return next();
            const bool none = out.contains(QLatin1String("no checks reported"));
            if (none && round >= kNoChecksRounds) {
                log(QStringLiteral("仓库没有报告任何检查, 直接合并"));
                return next();
            }
            if (code != 8 && !none)
                return finish(QStringLiteral("检查没通过, PR 保留: ") + prUrl_);
            if (round >= kChecksRounds)
                return finish(QStringLiteral("等检查超时, PR 保留: ") + prUrl_);
            later(kChecksEveryMs, [this, round] { pollChecks(round + 1); });
        },
        true);
}

void Publisher::pollDeploy(const QString &sha, int round) {
    run(p_.repo, QStringLiteral("gh"),
        {QStringLiteral("run"), QStringLiteral("list"), QStringLiteral("--workflow"), p_.publish.deployWorkflow,
         QStringLiteral("--commit"), sha, QStringLiteral("--json"), QStringLiteral("status,conclusion,url"),
         QStringLiteral("-L"), QStringLiteral("1")},
        [this, sha, round](int, const QString &out) {
            const QJsonArray runs = QJsonDocument::fromJson(out.toUtf8()).array();
            const QJsonObject r = runs.isEmpty() ? QJsonObject() : runs.first().toObject();
            if (r.value(QStringLiteral("status")).toString() == QLatin1String("completed")) {
                if (r.value(QStringLiteral("conclusion")).toString() != QLatin1String("success"))
                    return finish(QStringLiteral("已合入, 但部署失败: ") + r.value(QStringLiteral("url")).toString());
                log(QStringLiteral("已上线: ") + liveUrl_);
                return next();
            }
            if (round >= kDeployRounds) {
                log(QStringLiteral("已合入, 部署还没跑完, 不再等待"));
                return next();
            }
            later(kDeployEveryMs, [this, sha, round] { pollDeploy(sha, round + 1); });
        });
}

} // namespace hxdl::write
