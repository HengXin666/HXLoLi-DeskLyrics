#include "write/vscode_theme.h"

#include "write/vscode_settings.h"
#include "write/write_config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QUrl>

namespace hxdl::write {

namespace {

constexpr qint64 kMaxJson = 16 << 20;

QJsonObject readJsonc(const QString &path, QString *error) {
    QFile f(path);
    if (f.size() > kMaxJson || !f.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("读不了 ") + path;
        return {};
    }
    return parseJsonc(f.readAll(), error);
}

struct Contribution {
    QString file; // 主题 JSON 的绝对路径
};

// 在扩展的 package.json 里按 id 或 label 找 contributes.<kind>
Contribution findContribution(const QStringList &dirs, const QString &kind, const QString &name) {
    for (const QString &root : dirs) {
        const QFileInfoList exts =
            QDir(root).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed);
        for (const QFileInfo &ext : exts) {
            const QString pkg = ext.filePath() + QStringLiteral("/package.json");
            if (!QFileInfo::exists(pkg))
                continue;
            QString err;
            const QJsonObject o = readJsonc(pkg, &err);
            const QJsonArray list = o.value(QStringLiteral("contributes")).toObject().value(kind).toArray();
            for (const QJsonValue &v : list) {
                const QJsonObject t = v.toObject();
                if (t.value(QStringLiteral("id")).toString() == name ||
                    t.value(QStringLiteral("label")).toString() == name)
                    return {QDir::cleanPath(ext.filePath() + u'/' + t.value(QStringLiteral("path")).toString())};
            }
        }
    }
    return {};
}

// 主题可以 include 另一个主题; 先读被 include 的, 本文件的覆盖它
void loadTheme(const QString &path, VscodeLook &out, int depth = 0) {
    QString err;
    const QJsonObject o = readJsonc(path, &err);
    if (!err.isEmpty()) {
        out.error = err;
        return;
    }
    if (const QString inc = o.value(QStringLiteral("include")).toString(); !inc.isEmpty() && depth < 4)
        loadTheme(QDir::cleanPath(QFileInfo(path).absolutePath() + u'/' + inc), out, depth + 1);
    if (const QString t = o.value(QStringLiteral("type")).toString(); !t.isEmpty())
        out.type = t;
    const QJsonObject colors = o.value(QStringLiteral("colors")).toObject();
    for (auto it = colors.begin(); it != colors.end(); ++it)
        out.colors[it.key()] = it.value();
    for (const QJsonValue &v : o.value(QStringLiteral("tokenColors")).toArray())
        out.tokenColors << v;
}

QString iconPathOf(const VscodeLook &look, const QString &id) {
    if (id.isEmpty())
        return {};
    const QString rel = look.icons.value(QStringLiteral("iconDefinitions"))
                            .toObject()
                            .value(id)
                            .toObject()
                            .value(QStringLiteral("iconPath"))
                            .toString();
    if (rel.isEmpty())
        return {};
    const QString abs = QDir::cleanPath(look.iconBase + u'/' + rel);
    return QFileInfo::exists(abs) ? QUrl::fromLocalFile(abs).toString() : QString();
}

QString lookup(const VscodeLook &look, const QString &table, const QString &key) {
    return look.icons.value(table).toObject().value(key).toString();
}

// 常见扩展名对应的 VSCode 语言 id, 图标主题里只按语言给的类型靠它
QString languageOf(const QString &ext) {
    static const QHash<QString, QString> map{
        {QStringLiteral("md"), QStringLiteral("markdown")},   {QStringLiteral("markdown"), QStringLiteral("markdown")},
        {QStringLiteral("mdx"), QStringLiteral("mdx")},       {QStringLiteral("js"), QStringLiteral("javascript")},
        {QStringLiteral("ts"), QStringLiteral("typescript")}, {QStringLiteral("json"), QStringLiteral("json")},
        {QStringLiteral("css"), QStringLiteral("css")},       {QStringLiteral("html"), QStringLiteral("html")},
        {QStringLiteral("yml"), QStringLiteral("yaml")},      {QStringLiteral("yaml"), QStringLiteral("yaml")},
        {QStringLiteral("txt"), QStringLiteral("plaintext")},
    };
    return map.value(ext);
}

} // namespace

QStringList defaultExtensionDirs() {
    const QString home = QDir::homePath();
    return {home + QStringLiteral("/.vscode/extensions"), home + QStringLiteral("/.vscode-oss/extensions"),
            QStringLiteral("/usr/share/code/resources/app/extensions"),
            QStringLiteral("/opt/visual-studio-code/resources/app/extensions"),
            QStringLiteral("/usr/lib/code/extensions")};
}

VscodeLook readVscodeLook(const QString &settingsPath, const QStringList &extensionDirs) {
    VscodeLook out;
    const QString abs = expandHome(settingsPath.isEmpty() ? defaultVscodeSettingsPath() : settingsPath);
    QString err;
    const QJsonObject settings = readJsonc(abs, &err);
    if (!err.isEmpty()) {
        out.error = err;
        return out;
    }
    out.theme = settings.value(QStringLiteral("workbench.colorTheme")).toString();
    out.iconTheme = settings.value(QStringLiteral("workbench.iconTheme")).toString();
    if (!out.theme.isEmpty()) {
        const Contribution c = findContribution(extensionDirs, QStringLiteral("themes"), out.theme);
        if (c.file.isEmpty())
            out.error = QStringLiteral("没找到主题 ") + out.theme;
        else
            loadTheme(c.file, out);
    }
    if (!out.iconTheme.isEmpty()) {
        const Contribution c = findContribution(extensionDirs, QStringLiteral("iconThemes"), out.iconTheme);
        if (!c.file.isEmpty()) {
            QString ierr;
            out.icons = readJsonc(c.file, &ierr);
            out.iconBase = QFileInfo(c.file).absolutePath();
        }
    }
    return out;
}

QString iconUrl(const VscodeLook &look, const QString &rawName, bool dir, bool open, bool root) {
    if (look.icons.isEmpty())
        return {};
    const QString name = rawName.toLower();
    if (dir) {
        QString id = lookup(look, open ? QStringLiteral("folderNamesExpanded") : QStringLiteral("folderNames"), name);
        if (id.isEmpty() && root)
            id =
                look.icons.value(open ? QStringLiteral("rootFolderExpanded") : QStringLiteral("rootFolder")).toString();
        if (id.isEmpty())
            id = look.icons.value(open ? QStringLiteral("folderExpanded") : QStringLiteral("folder")).toString();
        return iconPathOf(look, id);
    }
    QString id = lookup(look, QStringLiteral("fileNames"), rawName);
    if (id.isEmpty())
        id = lookup(look, QStringLiteral("fileNames"), name);
    // 最长的扩展名先配: a.d.ts 先试 d.ts 再试 ts
    for (qsizetype at = name.indexOf(u'.'); id.isEmpty() && at >= 0; at = name.indexOf(u'.', at + 1))
        id = lookup(look, QStringLiteral("fileExtensions"), name.mid(at + 1));
    if (id.isEmpty())
        id = lookup(look, QStringLiteral("languageIds"), languageOf(QFileInfo(name).suffix()));
    if (id.isEmpty())
        id = look.icons.value(QStringLiteral("file")).toString();
    return iconPathOf(look, id);
}

} // namespace hxdl::write
