#include "write/writer.h"

#include "app/app_names.h"
#include "write/exact_preview.h"
#include "write/posts.h"
#include "write/proc.h"
#include "write/publisher.h"
#include "write/snippets.h"
#include "write/vscode_settings.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QGuiApplication>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

namespace hxdl::write {

namespace {

constexpr int kDefaultFontSize = 15;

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

QString tilde(const QString &path) {
    const QString home = QDir::homePath();
    return path.startsWith(home + u'/') ? u'~' + path.mid(home.size()) : path;
}

} // namespace

QString findWebDir() {
    const QString env = qEnvironmentVariable("HXDL_WRITE_WEB");
    const QString app = QCoreApplication::applicationDirPath();
    for (const QString &d : {env, app + QStringLiteral("/share/") + kAppId + QStringLiteral("/write"),
                             app + QStringLiteral("/../share/") + kAppId + QStringLiteral("/write")})
        if (!d.isEmpty() && QFileInfo::exists(d + QStringLiteral("/index.html")))
            return QDir::cleanPath(d);
    return {};
}

Writer::Writer(QObject *parent)
    : QObject(parent), webDir_(findWebDir()), cfg_(loadConfig()), p_(activeProfile(cfg_)),
      exact_(new ExactPreview(this)), pub_(new Publisher(this)) {
    connect(exact_, &ExactPreview::changed, this, &Writer::exactChanged);
    connect(pub_, &Publisher::changed, this, &Writer::publishChanged);
}

bool Writer::busy() const {
    return pub_->busy();
}

void Writer::post(const QJsonObject &req) {
    if (pageReady_)
        emit request(req);
    else
        pending_ << req;
}

QJsonArray Writer::takePending() {
    pageReady_ = true;
    return std::exchange(pending_, {});
}

void Writer::openCreated(const QJsonObject &r) {
    QJsonObject open = r;
    open[QStringLiteral("type")] = QStringLiteral("open");
    post(open);
    emit toast((r[QStringLiteral("created")].toBool() ? QStringLiteral("已新建 ") : QStringLiteral("已打开 ")) +
                   r[QStringLiteral("rel")].toString(),
               false);
}

void Writer::create(const QString &kind, const QString &title) {
    const NewPost r = createPost(p_, kind, title);
    if (!r.error.isEmpty()) {
        emit toast(r.error, true);
        return;
    }
    openCreated({{QStringLiteral("rel"), r.rel},
                 {QStringLiteral("line"), r.line},
                 {QStringLiteral("column"), r.column},
                 {QStringLiteral("created"), !r.existed}});
}

void Writer::requestNew(const QString &kind, const QString &title) {
    const Kind *k = p_.kind(kind);
    if (!k) // 也认标签名, 如 --new 日报
        for (const Kind &c : std::as_const(p_.kinds))
            if (c.label == kind)
                k = &c;
    if (!k) {
        emit toast(QStringLiteral("没有这种内容类型: ") + kind, true);
        return;
    }
    if (k->askTitle && title.trimmed().isEmpty()) {
        emit askTitle(k->id);
        return;
    }
    create(k->id, title);
}

void Writer::requestOpen(const QString &rel) {
    post({{QStringLiteral("type"), QStringLiteral("open")}, {QStringLiteral("rel"), rel}});
}

// ---- 配置 ----

void Writer::apply(const QJsonObject &cfg) {
    const QString err = saveConfig(cfg);
    if (!err.isEmpty()) {
        emit toast(QStringLiteral("设置没保存: ") + err, true);
        return;
    }
    cfg_ = cfg;
    p_ = activeProfile(cfg_);
    emit configChanged();
}

void Writer::setUi(const QString &key, const QJsonValue &v) {
    QJsonObject u = ui();
    if (u.value(key) == v)
        return;
    u[key] = v;
    QJsonObject cfg = cfg_;
    cfg[QStringLiteral("ui")] = u;
    apply(cfg);
}

void Writer::reload() {
    const QJsonObject cfg = loadConfig();
    if (cfg == cfg_)
        return;
    cfg_ = cfg;
    p_ = activeProfile(cfg_);
    emit configChanged();
}

void Writer::resetConfig() {
    apply(withRepo(defaultConfig(), p_.repo));
    emit toast(QStringLiteral("写作设置已恢复默认, 仓库路径保留"), false);
}

void Writer::openConfigFile() {
    if (!QFileInfo::exists(configPath()))
        saveConfig(cfg_);
    QDesktopServices::openUrl(QUrl::fromLocalFile(configPath()));
}

void Writer::setRepo(const QString &dir) {
    const QString path = QDir::cleanPath(dir.startsWith(QLatin1String("file:")) ? QUrl(dir).toLocalFile() : dir);
    if (path.isEmpty() || path == p_.repo)
        return;
    apply(withRepo(cfg_, path));
}

QJsonObject Writer::describeRepo(const QString &dir) const {
    const QDir d(dir);
    if (!QFileInfo::exists(d.filePath(QStringLiteral(".git"))))
        return {{QStringLiteral("text"), QStringLiteral("这里不是 git 仓库, 发布要用 git 与 gh")},
                {QStringLiteral("good"), false}};
    QStringList found;
    for (const QString &t : std::as_const(p_.tree))
        if (d.exists(t))
            found << t + u'/';
    if (found.isEmpty())
        return {{QStringLiteral("text"), QStringLiteral("是 git 仓库, 但没有 %1/ 目录").arg(p_.tree.value(0))},
                {QStringLiteral("good"), false}};
    return {{QStringLiteral("text"), QStringLiteral("博客仓库, 有 ") + found.join(QStringLiteral(", "))},
            {QStringLiteral("good"), true}};
}

QVariantList Writer::places() const {
    QVariantList out;
    QStringList seen;
    auto add = [&](const QString &name, const QString &path, bool mark) {
        if (path.isEmpty() || seen.contains(path) || !QFileInfo(path).isDir())
            return;
        seen << path;
        out << QVariantMap{
            {QStringLiteral("name"), name}, {QStringLiteral("path"), path}, {QStringLiteral("mark"), mark}};
    };
    add(QStringLiteral("主目录"), QDir::homePath(), false);
    if (hasRepo()) {
        add(QFileInfo(p_.repo).fileName(), p_.repo, true);
        add(QStringLiteral("上一级"), QFileInfo(p_.repo).absolutePath(), false);
    }
    add(QStringLiteral("文档"), QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation), false);
    add(QStringLiteral("桌面"), QStandardPaths::writableLocation(QStandardPaths::DesktopLocation), false);
    add(QStringLiteral("根目录"), QStringLiteral("/"), false);
    return out;
}

bool Writer::hasRepo() const {
    return !p_.repo.isEmpty() && QFileInfo(p_.repo).isDir();
}

QVariantList Writer::kinds() const {
    QVariantList out;
    for (const Kind &k : p_.kinds)
        out << QVariantMap{
            {QStringLiteral("id"), k.id}, {QStringLiteral("label"), k.label}, {QStringLiteral("askTitle"), k.askTitle}};
    return out;
}

QString Writer::mergeHint() const {
    const QString &m = p_.publish.merge;
    const QString how = m == QLatin1String("now")      ? QStringLiteral("推送后开 PR 并立即合并")
                        : m == QLatin1String("manual") ? QStringLiteral("推送后只开 PR, 由你合并")
                                                       : QStringLiteral("推送后开 PR, 检查通过后自动合并");
    return how + QStringLiteral("; 在独立 worktree 里提交, 不动你的主检出");
}

int Writer::fontSize() const {
    return ui().value(QStringLiteral("fontSize")).toInt(kDefaultFontSize);
}

void Writer::setFontSize(int px) {
    setUi(QStringLiteral("fontSize"), std::clamp(px, 10, 30));
}

bool Writer::wordWrap() const {
    return ui().value(QStringLiteral("wordWrap")).toBool(true);
}

void Writer::setWordWrap(bool on) {
    setUi(QStringLiteral("wordWrap"), on);
}

bool Writer::timer() const {
    return ui().value(QStringLiteral("timer")).toBool(false);
}

void Writer::setTimer(bool on) {
    setUi(QStringLiteral("timer"), on);
}

bool Writer::snippetSuggest() const {
    return ui().value(QStringLiteral("snippetSuggest")).toBool(true);
}

void Writer::setSnippetSuggest(bool on) {
    setUi(QStringLiteral("snippetSuggest"), on);
}

void Writer::setSnippetVscode(bool on) {
    QJsonObject cfg = cfg_;
    QJsonArray profiles = cfg.value(QStringLiteral("profiles")).toArray();
    for (int i = 0; i < profiles.size(); ++i) {
        QJsonObject o = profiles[i].toObject();
        if (o.value(QStringLiteral("id")).toString() != p_.id)
            continue;
        QJsonObject sn = o.value(QStringLiteral("snippets")).toObject();
        sn[QStringLiteral("vscode")] = on;
        o[QStringLiteral("snippets")] = sn;
        profiles[i] = o;
    }
    cfg[QStringLiteral("profiles")] = profiles;
    apply(cfg);
}

bool Writer::followVscode() const {
    return ui().value(QStringLiteral("followVscode")).toBool(true);
}

void Writer::setFollowVscode(bool on) {
    setUi(QStringLiteral("followVscode"), on);
}

QString Writer::vscodeSettings() const {
    return ui().value(QStringLiteral("vscodeSettings")).toString(tilde(defaultVscodeSettingsPath()));
}

void Writer::setVscodeSettings(const QString &path) {
    setUi(QStringLiteral("vscodeSettings"), path.trimmed());
}

QString Writer::vscodeStatus() const {
    if (!followVscode())
        return QStringLiteral("用下面的字号与换行, 等宽字体用本程序默认的");
    const VscodeEditor v = readVscodeEditor(vscodeSettings());
    if (!v.error.isEmpty())
        return v.error + QStringLiteral(", 先用本程序的默认值");
    if (v.options.isEmpty())
        return QStringLiteral("VSCode 里没有编辑器设置, 用本程序的默认值");
    QStringList parts;
    if (v.options.contains(QStringLiteral("fontFamily")))
        parts << v.options[QStringLiteral("fontFamily")].toString().remove(u'\'').remove(u'"');
    if (v.options.contains(QStringLiteral("fontSize")))
        parts << QString::number(v.options[QStringLiteral("fontSize")].toDouble()) + QStringLiteral(" px");
    return QStringLiteral("已沿用 %1 项: ").arg(v.options.size()) +
           (parts.isEmpty() ? QStringList(v.options.keys()).join(QStringLiteral(", "))
                            : parts.join(QStringLiteral(", ")));
}

QJsonObject Writer::editorOptions(const QString &language) const {
    QJsonObject o{
        {QStringLiteral("fontFamily"), QStringLiteral("\"JetBrains Mono\", \"Noto Sans Mono CJK SC\", monospace")},
        {QStringLiteral("fontSize"), fontSize()},
        {QStringLiteral("lineHeight"), 1.7},
        {QStringLiteral("wordWrap"), wordWrap() ? QStringLiteral("on") : QStringLiteral("off")},
    };
    if (followVscode()) {
        const QJsonObject vs = readVscodeEditor(vscodeSettings(), language).options;
        for (auto it = vs.begin(); it != vs.end(); ++it)
            o[it.key()] = it.value();
    }
    return o;
}

QJsonObject Writer::info() const {
    QJsonArray css;
    for (const QString &c : p_.css)
        if (const QString abs = resolveInRepo(p_, c); !abs.isEmpty() && QFileInfo(abs).isFile())
            css << QUrl::fromLocalFile(abs).toString();
    return QJsonObject{
        {QStringLiteral("repo"), p_.repo},
        {QStringLiteral("hasRepo"), hasRepo()},
        {QStringLiteral("css"), css},
        {QStringLiteral("hasExact"), hasExact()},
        {QStringLiteral("editor"), p_.editor.command},
        {QStringLiteral("uiFont"), QGuiApplication::font().family()},
    };
}

// ---- 文件 ----

QJsonArray Writer::list(const QString &rel) const {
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

QJsonObject Writer::read(const QString &rel) const {
    const QString abs = resolveInRepo(p_, rel);
    QFile f(abs);
    if (abs.isEmpty() || !f.open(QIODevice::ReadOnly))
        return {{QStringLiteral("error"), QStringLiteral("打不开 ") + rel}};
    return {{QStringLiteral("text"), QString::fromUtf8(f.readAll())},
            {QStringLiteral("mtime"), mtimeOf(abs)},
            {QStringLiteral("dirUrl"), QUrl::fromLocalFile(QFileInfo(abs).absolutePath() + u'/').toString()}};
}

QJsonObject Writer::stat(const QString &rel) const {
    const QString abs = resolveInRepo(p_, rel);
    return {{QStringLiteral("exists"), !abs.isEmpty() && QFileInfo::exists(abs)},
            {QStringLiteral("mtime"), mtimeOf(abs)}};
}

QJsonObject Writer::write(const QString &rel, const QString &text, double mtime) {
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

QJsonObject Writer::saveAsset(const QString &docRel, const QString &base64, const QString &ext, const QString &name) {
    const SavedAsset r = write::saveAsset(p_, docRel, QByteArray::fromBase64(base64.toLatin1()), ext, name);
    if (!r.error.isEmpty())
        return {{QStringLiteral("error"), r.error}};
    return {{QStringLiteral("rel"), r.rel}, {QStringLiteral("link"), r.link}};
}

QString Writer::openInEditor(const QString &rel, int line, int column) {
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

void Writer::openUrl(const QString &url) {
    const QUrl u(url);
    if (u.scheme() == QLatin1String("http") || u.scheme() == QLatin1String("https"))
        QDesktopServices::openUrl(u);
}

// ---- 预览与发布 ----

void Writer::exactStart(const QString &rel, const QString &text) {
    exact_->start(p_, routeOf(p_, rel, text));
}

void Writer::exactStop() {
    exact_->stop();
}

QString Writer::exactUrl(const QString &rel, const QString &text) const {
    return exact_->urlFor(p_, routeOf(p_, rel, text));
}

QJsonObject Writer::exactState() const {
    return exact_->state();
}

void Writer::publish(const QString &rel, bool dryRun) {
    pub_->start(p_, rel, dryRun);
}

void Writer::cancelPublish() {
    pub_->cancel();
}

QJsonObject Writer::publishState() const {
    return pub_->state();
}

// ---- 编辑器 ----

QJsonObject Writer::snippets() const {
    QJsonObject r = snippetSources(p_);
    r[QStringLiteral("profileFile")] = profileSnippetPath(p_);
    return r;
}

QString Writer::clipboardText() const {
    return QGuiApplication::clipboard()->text();
}

void Writer::report(const QJsonObject &doc) {
    if (const QJsonValue t = doc.value(QStringLiteral("tabs")); t.isArray() && t.toArray() != tabs_) {
        tabs_ = t.toArray();
        emit tabsChanged();
    }
    QJsonObject next = doc_;
    for (auto it = doc.begin(); it != doc.end(); ++it)
        if (it.key() != QLatin1String("tabs"))
            next[it.key()] = it.value();
    if (next == doc_)
        return;
    doc_ = next;
    emit docChanged();
}

void Writer::notify(const QString &text, bool error) {
    emit toast(text, error);
}

} // namespace hxdl::write
