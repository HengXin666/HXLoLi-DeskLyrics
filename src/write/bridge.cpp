#include "write/bridge.h"

#include "write/exact_preview.h"
#include "write/posts.h"
#include "write/proc.h"
#include "write/publisher.h"
#include "write/snippets.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QWidget>

namespace hxdl::write {

namespace {

bool isDoc(const QFileInfo &f) {
    const QString s = f.suffix().toLower();
    return s == QLatin1String("md") || s == QLatin1String("mdx");
}

double mtimeOf(const QString &abs) {
    return double(QFileInfo(abs).lastModified().toMSecsSinceEpoch());
}

QString workspaceOf(const Profile &p) {
    if (!p.editor.workspace.isEmpty())
        return QDir::isAbsolutePath(p.editor.workspace) ? p.editor.workspace : p.repo + u'/' + p.editor.workspace;
    const QStringList ws = QDir(p.repo).entryList({QStringLiteral("*.code-workspace")}, QDir::Files, QDir::Name);
    return ws.isEmpty() ? p.repo : p.repo + u'/' + ws.first();
}

} // namespace

Bridge::Bridge(QWidget *window, QObject *parent)
    : QObject(parent), window_(window), cfg_(loadConfig()), p_(activeProfile(cfg_)), exact_(new ExactPreview(this)),
      pub_(new Publisher(this)) {
    connect(exact_, &ExactPreview::changed, this, &Bridge::exactChanged);
    connect(pub_, &Publisher::changed, this, &Bridge::publishChanged);
}

bool Bridge::publishing() const {
    return pub_->busy();
}

void Bridge::stopPreview() {
    exact_->stop();
}

void Bridge::post(const QJsonObject &req) {
    if (pageReady_)
        emit request(req);
    else
        pending_ << req;
}

QJsonArray Bridge::takePending() {
    pageReady_ = true;
    return std::exchange(pending_, {});
}

void Bridge::requestNew(const QString &kind, const QString &title) {
    const Kind *k = p_.kind(kind);
    if (!k) // 也认标签名, 如 --new 日报
        for (const Kind &c : std::as_const(p_.kinds))
            if (c.label == kind)
                k = &c;
    if (!k) {
        post({{QStringLiteral("type"), QStringLiteral("error")},
              {QStringLiteral("text"), QStringLiteral("没有这种内容类型: ") + kind}});
        return;
    }
    if (k->askTitle && title.trimmed().isEmpty()) {
        post({{QStringLiteral("type"), QStringLiteral("ask")}, {QStringLiteral("kind"), k->id}});
        return;
    }
    const QJsonObject r = newPost(k->id, title);
    if (r.contains(QStringLiteral("error"))) {
        post({{QStringLiteral("type"), QStringLiteral("error")}, {QStringLiteral("text"), r[QStringLiteral("error")]}});
        return;
    }
    QJsonObject open = r;
    open[QStringLiteral("type")] = QStringLiteral("open");
    post(open);
}

void Bridge::requestOpen(const QString &rel) {
    post({{QStringLiteral("type"), QStringLiteral("open")}, {QStringLiteral("rel"), rel}});
}

QString Bridge::saveConfig(const QJsonObject &cfg) {
    const QString err = write::saveConfig(cfg);
    if (!err.isEmpty())
        return err;
    cfg_ = cfg;
    p_ = activeProfile(cfg_);
    emit configChanged();
    return {};
}

QJsonObject Bridge::defaults() const {
    return defaultConfig();
}

QJsonObject Bridge::info() const {
    QJsonArray kinds;
    for (const Kind &k : p_.kinds)
        kinds << QJsonObject{
            {QStringLiteral("id"), k.id}, {QStringLiteral("label"), k.label}, {QStringLiteral("askTitle"), k.askTitle}};
    QJsonArray css;
    for (const QString &c : p_.css)
        if (const QString abs = resolveInRepo(p_, c); !abs.isEmpty() && QFileInfo(abs).isFile())
            css << QUrl::fromLocalFile(abs).toString();
    const bool hasRepo = !p_.repo.isEmpty() && QFileInfo(p_.repo).isDir();
    return QJsonObject{
        {QStringLiteral("profile"), p_.name},
        {QStringLiteral("repo"), p_.repo},
        {QStringLiteral("hasRepo"), hasRepo},
        {QStringLiteral("repoUrl"), hasRepo ? QUrl::fromLocalFile(p_.repo + u'/').toString() : QString()},
        {QStringLiteral("tree"), QJsonArray::fromStringList(p_.tree)},
        {QStringLiteral("css"), css},
        {QStringLiteral("kinds"), kinds},
        {QStringLiteral("merge"), p_.publish.merge},
        {QStringLiteral("hasExact"), !p_.exact.command.isEmpty() || !p_.exact.url.isEmpty()},
        {QStringLiteral("editor"), p_.editor.command},
        {QStringLiteral("ui"), cfg_.value(QStringLiteral("ui"))}};
}

QString Bridge::pickRepo() {
    const QString dir = QFileDialog::getExistingDirectory(window_, QStringLiteral("选择博客仓库目录"),
                                                          p_.repo.isEmpty() ? QDir::homePath() : p_.repo);
    if (dir.isEmpty())
        return {};
    const QString err = saveConfig(withRepo(cfg_, QDir::cleanPath(dir)));
    return err.isEmpty() ? dir : QString();
}

QJsonArray Bridge::list(const QString &rel) const {
    QJsonArray out;
    if (p_.repo.isEmpty())
        return out;
    if (rel.isEmpty()) {
        for (const QString &t : p_.tree)
            if (QFileInfo(resolveInRepo(p_, t)).isDir())
                out << QJsonObject{
                    {QStringLiteral("name"), t}, {QStringLiteral("rel"), t}, {QStringLiteral("dir"), true}};
        return out;
    }
    const QString abs = resolveInRepo(p_, rel);
    if (abs.isEmpty())
        return out;
    const QFileInfoList entries =
        QDir(abs).entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot, QDir::DirsFirst | QDir::Name);
    for (const QFileInfo &f : entries) {
        if (f.isFile() && !isDoc(f))
            continue;
        out << QJsonObject{{QStringLiteral("name"), f.fileName()},
                           {QStringLiteral("rel"), rel + u'/' + f.fileName()},
                           {QStringLiteral("dir"), f.isDir()}};
    }
    return out;
}

QJsonObject Bridge::read(const QString &rel) const {
    const QString abs = resolveInRepo(p_, rel);
    QFile f(abs);
    if (abs.isEmpty() || !f.open(QIODevice::ReadOnly))
        return {{QStringLiteral("error"), QStringLiteral("打不开 ") + rel}};
    return {{QStringLiteral("text"), QString::fromUtf8(f.readAll())},
            {QStringLiteral("mtime"), mtimeOf(abs)},
            {QStringLiteral("dirUrl"), QUrl::fromLocalFile(QFileInfo(abs).absolutePath() + u'/').toString()}};
}

QJsonObject Bridge::stat(const QString &rel) const {
    const QString abs = resolveInRepo(p_, rel);
    return {{QStringLiteral("exists"), !abs.isEmpty() && QFileInfo::exists(abs)},
            {QStringLiteral("mtime"), mtimeOf(abs)}};
}

QJsonObject Bridge::write(const QString &rel, const QString &text, double mtime) {
    const QString abs = resolveInRepo(p_, rel);
    if (abs.isEmpty())
        return {{QStringLiteral("error"), QStringLiteral("路径越出了仓库")}};
    // 外部 (VSCode, git) 改过就不覆盖, 交给页面让用户选
    if (mtime > 0 && QFileInfo::exists(abs) && mtimeOf(abs) != mtime)
        return {{QStringLiteral("conflict"), true}, {QStringLiteral("error"), QStringLiteral("文件在外部被修改过")}};
    QSaveFile f(abs);
    const QByteArray data = text.toUtf8();
    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit())
        return {{QStringLiteral("error"), f.errorString()}};
    return {{QStringLiteral("mtime"), mtimeOf(abs)}};
}

QJsonObject Bridge::newPost(const QString &kind, const QString &title) {
    const NewPost r = createPost(p_, kind, title);
    if (!r.error.isEmpty())
        return {{QStringLiteral("error"), r.error}};
    return {{QStringLiteral("rel"), r.rel},
            {QStringLiteral("line"), r.line},
            {QStringLiteral("column"), r.column},
            {QStringLiteral("created"), !r.existed}};
}

QJsonObject Bridge::saveAsset(const QString &docRel, const QString &base64, const QString &ext, const QString &name) {
    const SavedAsset r = write::saveAsset(p_, docRel, QByteArray::fromBase64(base64.toLatin1()), ext, name);
    if (!r.error.isEmpty())
        return {{QStringLiteral("error"), r.error}};
    return {{QStringLiteral("rel"), r.rel}, {QStringLiteral("link"), r.link}};
}

QString Bridge::openInEditor(const QString &rel, int line, int column) {
    const QString abs = resolveInRepo(p_, rel);
    if (abs.isEmpty())
        return QStringLiteral("没有打开的文件");
    const QString program = QStandardPaths::findExecutable(p_.editor.command);
    if (program.isEmpty())
        return QStringLiteral("找不到 %1, 在设置里改成编辑器的完整路径, 或把它加进 PATH").arg(p_.editor.command);
    const Tokens t{{QStringLiteral("workspace"), workspaceOf(p_)},
                   {QStringLiteral("repo"), p_.repo},
                   {QStringLiteral("file"), abs},
                   {QStringLiteral("line"), QString::number(std::max(1, line))},
                   {QStringLiteral("column"), QString::number(std::max(1, column))}};
    QStringList args;
    for (const QString &a : std::as_const(p_.editor.args))
        args << expand(a, t);
    QProcess proc;
    proc.setProgram(program);
    proc.setArguments(args);
    proc.setProcessEnvironment(cleanEnv());
    proc.setWorkingDirectory(p_.repo);
    return proc.startDetached() ? QString() : QStringLiteral("启动 %1 失败").arg(program);
}

void Bridge::openUrl(const QString &url) {
    const QUrl u(url);
    if (u.scheme() == QLatin1String("http") || u.scheme() == QLatin1String("https"))
        QDesktopServices::openUrl(u);
}

QString Bridge::route(const QString &rel, const QString &text) const {
    return routeOf(p_, rel, text);
}

void Bridge::exactStart(const QString &rel, const QString &text) {
    exact_->start(p_, routeOf(p_, rel, text));
}

void Bridge::exactStop() {
    exact_->stop();
}

QString Bridge::exactUrl(const QString &rel, const QString &text) const {
    return exact_->urlFor(p_, routeOf(p_, rel, text));
}

void Bridge::publish(const QString &rel, bool dryRun) {
    pub_->start(p_, rel, dryRun);
}

void Bridge::cancelPublish() {
    pub_->cancel();
}

QJsonObject Bridge::publishState() const {
    return pub_->state();
}

void Bridge::setFullScreen(bool on) {
    if (on)
        window_->showFullScreen();
    else
        window_->showNormal();
}

QJsonObject Bridge::snippets() const {
    QJsonObject r = snippetSources(p_);
    r[QStringLiteral("profileFile")] = profileSnippetPath(p_);
    return r;
}

QString Bridge::clipboardText() const {
    return QGuiApplication::clipboard()->text();
}

} // namespace hxdl::write
