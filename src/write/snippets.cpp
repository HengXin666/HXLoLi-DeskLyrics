#include "write/snippets.h"

#include "app/app_names.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QStandardPaths>

namespace hxdl::write {

namespace {

constexpr qint64 kMaxSnippetFile = 1 << 20;

// 与 VSCode 里 markdown.json 的 mdBlogBegin, mdTime 相同
constexpr auto kHxloliSnippets = R"json({
    "HXLoLi 博客前置元数据": {
        "scope": "markdown,mdx",
        "prefix": "mdBlogBegin",
        "body": [
            "---",
            "authors: Heng_Xin",
            "title: ${1:${TM_FILENAME_BASE}}",
            "date: ${CURRENT_YEAR}-${CURRENT_MONTH}-${CURRENT_DATE} ${CURRENT_HOUR}:${CURRENT_MINUTE}:${CURRENT_SECOND}",
            "tags:",
            "    - ${2:标签}",
            "---",
            "",
            "${3:简介}",
            "",
            "<!-- truncate -->"
        ],
        "description": "博客文章开头: 作者, 标题, 时间, 标签, 简介与截断标记"
    },
    "HXLoLi 时间戳名": {
        "scope": "markdown,mdx",
        "prefix": "mdTime",
        "body": "${1:HX_${CURRENT_YEAR}-${CURRENT_MONTH}-${CURRENT_DATE}_${CURRENT_HOUR}-${CURRENT_MINUTE}-${CURRENT_SECOND}}",
        "description": "HX_年-月-日_时-分-秒, 图片文件名用"
    }
})json";

QString expandHome(const QString &path) {
    if (path == QLatin1String("~") || path.startsWith(QLatin1String("~/")))
        return QDir::homePath() + path.mid(1);
    return path;
}

QJsonObject source(const QString &kind, const QString &path, const QString &scope, const QString &text) {
    return QJsonObject{{QStringLiteral("source"), kind},
                       {QStringLiteral("path"), path},
                       {QStringLiteral("scope"), scope},
                       {QStringLiteral("text"), text}};
}

// 不存在或为空返回 false (VSCode 也把空文件当作没有); 太大或读不了记进 errors
bool readSnippetFile(const QString &path, QString &text, QJsonArray &errors) {
    const QFileInfo fi(path);
    if (!fi.isFile() || fi.size() == 0)
        return false;
    QFile f(path);
    if (fi.size() > kMaxSnippetFile || !f.open(QIODevice::ReadOnly)) {
        errors << path + QStringLiteral(": 读不了或超过 1 MB");
        return false;
    }
    text = QString::fromUtf8(f.readAll());
    return !text.trimmed().isEmpty();
}

} // namespace

QString profileSnippetPath(const Profile &p) {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QLatin1Char('/') +
                         kAppId + QLatin1Char('/');
    if (p.snippets.file.isEmpty())
        return base + QStringLiteral("snippets/") + p.id + QStringLiteral(".code-snippets");
    const QString f = expandHome(p.snippets.file);
    return QDir::isAbsolutePath(f) ? f : base + f;
}

QJsonObject snippetSources(const Profile &p) {
    QJsonArray files, errors;
    QString text;
    if (const QString own = profileSnippetPath(p); readSnippetFile(own, text, errors))
        files << source(QStringLiteral("profile"), own, QString(), text);
    if (p.snippets.vscode) {
        const QDir dir(expandHome(p.snippets.vscodeDir));
        if (!dir.exists())
            errors << QStringLiteral("VSCode snippets 目录不存在: ") + dir.path();
        // 语言文件的 scope 由文件名给出, .code-snippets 每条自带 scope (空为所有语言)
        for (const QString &lang : {QStringLiteral("markdown"), QStringLiteral("mdx")})
            if (const QString f = dir.filePath(lang + QStringLiteral(".json")); readSnippetFile(f, text, errors))
                files << source(QStringLiteral("vscode"), f, lang, text);
        for (const QString &name : dir.entryList({QStringLiteral("*.code-snippets")}, QDir::Files, QDir::Name))
            if (readSnippetFile(dir.filePath(name), text, errors))
                files << source(QStringLiteral("vscode"), dir.filePath(name), QString(), text);
    }
    if (p.snippets.builtin)
        files << source(QStringLiteral("builtin"), QString(), QString(), QString::fromUtf8(kHxloliSnippets));
    return QJsonObject{{QStringLiteral("files"), files}, {QStringLiteral("errors"), errors}};
}

} // namespace hxdl::write
