#include "write/write_config.h"

#include "app/app_names.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace hxdl::write {

namespace {

// 同博客里粘贴的截图: 文件与文章同目录, 链接带 ##w## 定宽, 光标停在描述处
const QString kAssetName = QStringLiteral("HX_{YYYY}-{MM}-{DD}_{HH}-{mm}-{ss}.{ext}");
const QString kLink = QStringLiteral("![{cursor} ##w700##]({path})");
// 配置里是这一条时等同没设, 用 kLink
const QString kOldLink = QStringLiteral("![{name}]({path})");

constexpr auto kBlogPost = R"(---
authors: Heng_Xin
title: {title}
date: {YYYY}-{MM}-{DD} {HH}:{mm}:{ss}
tags:
    - {tag}
---

{cursor}

<!-- truncate -->
)";

QJsonObject kindJson(const QString &id, const QString &label, bool askTitle, bool once, const QString &title,
                     const QString &file, const QString &tag) {
    return QJsonObject{
        {QStringLiteral("id"), id},
        {QStringLiteral("label"), label},
        {QStringLiteral("askTitle"), askTitle},
        {QStringLiteral("once"), once},
        {QStringLiteral("title"), title},
        {QStringLiteral("dir"), QStringLiteral("blog/{YYYY}/{MM}/{DD}")},
        {QStringLiteral("file"), file},
        {QStringLiteral("template"), QString::fromUtf8(kBlogPost).replace(QStringLiteral("{tag}"), tag)},
        {QStringLiteral("assetDir"), QString()},
        {QStringLiteral("assetName"), kAssetName},
        {QStringLiteral("link"), kLink},
        {QStringLiteral("root"), QStringLiteral("blog")},
        {QStringLiteral("route"), QStringLiteral("/blog/{relNoExt}")},
    };
}

QStringList strings(const QJsonValue &v, const QStringList &fallback = {}) {
    if (!v.isArray())
        return fallback;
    QStringList out;
    for (const QJsonValue &x : v.toArray())
        out << x.toString();
    return out;
}

QString str(const QJsonObject &o, const char *key, const QString &fallback = {}) {
    const QJsonValue v = o.value(QLatin1String(key));
    return v.isString() ? v.toString() : fallback;
}

bool flag(const QJsonObject &o, const char *key, bool fallback) {
    const QJsonValue v = o.value(QLatin1String(key));
    return v.isBool() ? v.toBool() : fallback;
}

Kind parseKind(const QJsonObject &o) {
    Kind k;
    k.id = str(o, "id");
    k.label = str(o, "label", k.id);
    k.askTitle = flag(o, "askTitle", true);
    k.once = flag(o, "once", false);
    k.title = str(o, "title", k.label);
    k.dir = str(o, "dir");
    k.file = str(o, "file", QStringLiteral("{slug}.md"));
    k.tmpl = str(o, "template", QStringLiteral("---\ntitle: {title}\n---\n\n{cursor}\n"));
    k.assetDir = str(o, "assetDir");
    k.assetName = str(o, "assetName", kAssetName);
    k.link = str(o, "link", kLink);
    if (k.link == kOldLink)
        k.link = kLink;
    k.root = str(o, "root", k.dir.section(QLatin1Char('/'), 0, 0));
    k.route = str(o, "route");
    return k;
}

// dir 模板转正则: 日期记号匹配数字, 其余原样
QRegularExpression dirPattern(const QString &dir) {
    QString re = QRegularExpression::escape(dir);
    static const QRegularExpression token(QStringLiteral(R"(\\\{[A-Za-z]+\\\})"));
    re.replace(token, QStringLiteral("[^/]+"));
    return QRegularExpression(QStringLiteral("^") + re + QStringLiteral("/[^/]+$"));
}

} // namespace

const Kind *Profile::kind(const QString &id) const {
    for (const Kind &k : kinds)
        if (k.id == id)
            return &k;
    return nullptr;
}

const Kind *Profile::kindOf(const QString &rel) const {
    for (const Kind &k : kinds)
        if (dirPattern(k.dir).match(rel).hasMatch())
            return &k;
    for (const Kind &k : kinds)
        if (!k.root.isEmpty() && rel.startsWith(k.root + QLatin1Char('/')))
            return &k;
    return nullptr;
}

QString expandHome(const QString &path) {
    if (path == QLatin1String("~") || path.startsWith(QLatin1String("~/")))
        return QDir::homePath() + path.mid(1);
    return path;
}

QString configPath() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QLatin1Char('/') + kAppId +
           QStringLiteral("/write.json");
}

QJsonObject defaultConfig() {
    const QString title = QStringLiteral("[docs(blog)]: {action} {title}");
    const QJsonObject hxloli{
        {QStringLiteral("id"), QStringLiteral("hxloli")},
        {QStringLiteral("name"), QStringLiteral("HXLoLi")},
        {QStringLiteral("repo"), QString()},
        {QStringLiteral("timezone"), QStringLiteral("Asia/Singapore")},
        {QStringLiteral("tree"), QJsonArray{QStringLiteral("blog")}},
        {QStringLiteral("kinds"),
         QJsonArray{kindJson(QStringLiteral("daily"), QStringLiteral("日报"), false, true,
                             QStringLiteral("日报 {YYYY}-{MM}-{DD}"), QStringLiteral("{seq}_日报.md"),
                             QStringLiteral("日常")),
                    kindJson(QStringLiteral("article"), QStringLiteral("文章"), true, false, QString(),
                             QStringLiteral("{seq}_{slug}.md"), QStringLiteral("分享"))}},
        {QStringLiteral("publish"),
         QJsonObject{
             {QStringLiteral("remote"), QStringLiteral("origin")},
             {QStringLiteral("base"), QStringLiteral("main")},
             {QStringLiteral("branch"), QStringLiteral("post/{YYYY}{MM}{DD}-{HH}{mm}{ss}")},
             {QStringLiteral("commitTitle"), title},
             {QStringLiteral("prTitle"), title},
             {QStringLiteral("prBody"), QStringLiteral("## Why\n\n{action}{kind}: {title}\n")},
             {QStringLiteral("check"), QString()},
             {QStringLiteral("checkLinks"), QJsonArray{QStringLiteral("node_modules")}},
             {QStringLiteral("merge"), QStringLiteral("auto")},
             {QStringLiteral("mergeMethod"), QStringLiteral("squash")},
             {QStringLiteral("liveUrl"), QStringLiteral("https://km.woa.qzz.io{route}")},
             {QStringLiteral("deployWorkflow"), QStringLiteral("documentation.yaml")},
         }},
        {QStringLiteral("exactPreview"),
         QJsonObject{
             {QStringLiteral("command"),
              QStringLiteral("nice -n 19 ionice -c3 npm run start -- --no-open --port {port}")},
             {QStringLiteral("port"), 3000},
             {QStringLiteral("url"), QStringLiteral("http://localhost:{port}/HXLoLi{route}")},
         }},
        {QStringLiteral("snippets"),
         QJsonObject{
             {QStringLiteral("builtin"), true},
             {QStringLiteral("file"), QString()},
             {QStringLiteral("vscode"), false},
             {QStringLiteral("vscodeDir"), QStringLiteral("~/.config/Code/User/snippets")},
         }},
        {QStringLiteral("editor"),
         QJsonObject{
             {QStringLiteral("command"), QStringLiteral("code")},
             {QStringLiteral("args"), QJsonArray{QStringLiteral("{workspace}"), QStringLiteral("-g"),
                                                 QStringLiteral("{file}:{line}:{column}")}},
             {QStringLiteral("workspace"), QString()},
         }},
    };
    return QJsonObject{
        {QStringLiteral("version"), 1},
        {QStringLiteral("active"), QStringLiteral("hxloli")},
        {QStringLiteral("profiles"), QJsonArray{hxloli}},
        {QStringLiteral("ui"), QJsonObject{{QStringLiteral("fontSize"), 15},
                                           {QStringLiteral("autosaveMs"), 800},
                                           {QStringLiteral("wordWrap"), true},
                                           {QStringLiteral("previewOpen"), true}}},
    };
}

QJsonObject loadConfig() {
    QFile f(configPath());
    if (!f.open(QIODevice::ReadOnly))
        return defaultConfig();
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning("[write] %s: %s, using defaults", qPrintable(configPath()), qPrintable(err.errorString()));
        return defaultConfig();
    }
    return doc.object();
}

QString saveConfig(const QJsonObject &cfg) {
    const QJsonArray profiles = cfg.value(QStringLiteral("profiles")).toArray();
    if (profiles.isEmpty())
        return QStringLiteral("至少要有一个 profile");
    QStringList ids;
    for (const QJsonValue &p : profiles) {
        const QString id = p.toObject().value(QStringLiteral("id")).toString();
        if (id.isEmpty() || ids.contains(id))
            return QStringLiteral("profile 的 id 不能为空或重复: ") + id;
        ids << id;
    }
    QDir().mkpath(QFileInfo(configPath()).absolutePath());
    QSaveFile f(configPath());
    if (!f.open(QIODevice::WriteOnly))
        return f.errorString();
    f.write(QJsonDocument(cfg).toJson(QJsonDocument::Indented));
    return f.commit() ? QString() : f.errorString();
}

Profile activeProfile(const QJsonObject &cfg) {
    const QJsonArray profiles = cfg.value(QStringLiteral("profiles")).toArray();
    const QString active = cfg.value(QStringLiteral("active")).toString();
    QJsonObject o = profiles.isEmpty() ? QJsonObject() : profiles.first().toObject();
    for (const QJsonValue &p : profiles)
        if (p.toObject().value(QStringLiteral("id")).toString() == active)
            o = p.toObject();

    Profile p;
    p.id = str(o, "id");
    p.name = str(o, "name", p.id);
    p.repo = QDir::cleanPath(str(o, "repo"));
    if (p.repo == QLatin1String("."))
        p.repo.clear();
    p.timezone = str(o, "timezone");
    p.tree = strings(o.value(QStringLiteral("tree")));
    for (const QJsonValue &k : o.value(QStringLiteral("kinds")).toArray())
        p.kinds << parseKind(k.toObject());

    const QJsonObject pub = o.value(QStringLiteral("publish")).toObject();
    p.publish.remote = str(pub, "remote", p.publish.remote);
    p.publish.base = str(pub, "base", p.publish.base);
    p.publish.branch = str(pub, "branch", QStringLiteral("post/{YYYY}{MM}{DD}-{HH}{mm}{ss}"));
    p.publish.commitTitle = str(pub, "commitTitle", QStringLiteral("{action}{kind}: {title}"));
    p.publish.prTitle = str(pub, "prTitle", p.publish.commitTitle);
    p.publish.prBody = str(pub, "prBody", QStringLiteral("## Why\n\n{action}{kind}: {title}\n"));
    p.publish.check = str(pub, "check");
    p.publish.checkLinks = strings(pub.value(QStringLiteral("checkLinks")));
    p.publish.merge = str(pub, "merge", p.publish.merge);
    p.publish.mergeMethod = str(pub, "mergeMethod", p.publish.mergeMethod);
    p.publish.liveUrl = str(pub, "liveUrl");
    p.publish.deployWorkflow = str(pub, "deployWorkflow");

    const QJsonObject ex = o.value(QStringLiteral("exactPreview")).toObject();
    p.exact.command = str(ex, "command");
    p.exact.port = ex.value(QStringLiteral("port")).toInt(p.exact.port);
    p.exact.url = str(ex, "url", QStringLiteral("http://localhost:{port}{route}"));

    const QJsonObject ed = o.value(QStringLiteral("editor")).toObject();
    p.editor.command = str(ed, "command", p.editor.command);
    p.editor.args = strings(ed.value(QStringLiteral("args")), {QStringLiteral("{workspace}"), QStringLiteral("-g"),
                                                               QStringLiteral("{file}:{line}:{column}")});
    p.editor.workspace = str(ed, "workspace");

    // 没写 snippets 的旧配置: HXLoLi profile 照样有内置的
    const QJsonObject sn = o.value(QStringLiteral("snippets")).toObject();
    p.snippets.builtin = flag(sn, "builtin", p.id == QLatin1String("hxloli"));
    p.snippets.file = str(sn, "file");
    p.snippets.vscode = flag(sn, "vscode", false);
    p.snippets.vscodeDir = str(sn, "vscodeDir", p.snippets.vscodeDir);
    return p;
}

QJsonObject withRepo(QJsonObject cfg, const QString &repo) {
    QJsonArray profiles = cfg.value(QStringLiteral("profiles")).toArray();
    const QString active = activeProfile(cfg).id;
    for (int i = 0; i < profiles.size(); ++i) {
        QJsonObject o = profiles[i].toObject();
        if (o.value(QStringLiteral("id")).toString() != active)
            continue;
        o[QStringLiteral("repo")] = repo;
        profiles[i] = o;
    }
    cfg[QStringLiteral("profiles")] = profiles;
    return cfg;
}

} // namespace hxdl::write
