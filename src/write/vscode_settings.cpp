#include "write/vscode_settings.h"

#include "write/write_config.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSet>

namespace hxdl::write {

namespace {

constexpr qint64 kMaxSettingsFile = 4 << 20;

// 与 Monaco 同名同义的编辑器设置; 小地图, 补全, 格式化这类写作编辑器自己定的不沿用
const QSet<QString> &knownKeys() {
    static const QSet<QString> keys{
        QStringLiteral("fontFamily"),
        QStringLiteral("fontSize"),
        QStringLiteral("fontWeight"),
        QStringLiteral("fontLigatures"),
        QStringLiteral("fontVariations"),
        QStringLiteral("lineHeight"),
        QStringLiteral("letterSpacing"),
        QStringLiteral("tabSize"),
        QStringLiteral("insertSpaces"),
        QStringLiteral("wordWrap"),
        QStringLiteral("wordWrapColumn"),
        QStringLiteral("wrappingIndent"),
        QStringLiteral("cursorStyle"),
        QStringLiteral("cursorBlinking"),
        QStringLiteral("cursorWidth"),
        QStringLiteral("cursorSmoothCaretAnimation"),
        QStringLiteral("cursorSurroundingLines"),
        QStringLiteral("renderWhitespace"),
        QStringLiteral("renderLineHighlight"),
        QStringLiteral("renderControlCharacters"),
        QStringLiteral("lineNumbers"),
        QStringLiteral("smoothScrolling"),
        QStringLiteral("mouseWheelScrollSensitivity"),
        QStringLiteral("fastScrollSensitivity"),
        QStringLiteral("mouseWheelZoom"),
        QStringLiteral("scrollBeyondLastLine"),
        QStringLiteral("rulers"),
        QStringLiteral("roundedSelection"),
        QStringLiteral("linkedEditing"),
        QStringLiteral("guides"),
        QStringLiteral("bracketPairColorization"),
        QStringLiteral("stickyScroll"),
    };
    return keys;
}

// a.b.c = v 写成 {a: {b: {c: v}}}
void putNested(QJsonObject &out, const QStringList &parts, const QJsonValue &v) {
    if (parts.size() == 1) {
        out[parts.first()] = v;
        return;
    }
    QJsonObject sub = out.value(parts.first()).toObject();
    putNested(sub, parts.mid(1), v);
    out[parts.first()] = sub;
}

void merge(QJsonObject &out, const QJsonObject &settings) {
    for (auto it = settings.begin(); it != settings.end(); ++it) {
        if (!it.key().startsWith(QLatin1String("editor.")))
            continue;
        const QStringList parts = it.key().mid(7).split(u'.');
        if (knownKeys().contains(parts.first()))
            putNested(out, parts, it.value());
    }
}

} // namespace

QString defaultVscodeSettingsPath() {
    return QDir::homePath() + QStringLiteral("/.config/Code/User/settings.json");
}

QJsonObject parseJsonc(const QByteArray &text, QString *error) {
    QByteArray out;
    out.reserve(text.size());
    const qsizetype n = text.size();
    for (qsizetype i = 0; i < n; ++i) {
        const char c = text[i];
        if (c == '"') {
            const qsizetype start = i;
            for (++i; i < n && text[i] != '"'; ++i)
                if (text[i] == '\\')
                    ++i;
            out += text.mid(start, i - start + 1);
        } else if (c == '/' && i + 1 < n && text[i + 1] == '/') {
            while (i < n && text[i] != '\n')
                ++i;
            out += '\n';
        } else if (c == '/' && i + 1 < n && text[i + 1] == '*') {
            const qsizetype end = text.indexOf("*/", i + 2);
            i = end < 0 ? n : end + 1;
            out += ' ';
        } else if (c == ',') {
            // 结尾逗号: 往后跳过空白与注释, 紧接着是 } 或 ] 就丢掉
            qsizetype j = i + 1;
            while (j < n) {
                if (QByteArrayView(" \t\r\n").contains(text[j]))
                    ++j;
                else if (text[j] == '/' && j + 1 < n && text[j + 1] == '/')
                    while (j < n && text[j] != '\n')
                        ++j;
                else if (text[j] == '/' && j + 1 < n && text[j + 1] == '*') {
                    const qsizetype end = text.indexOf("*/", j + 2);
                    j = end < 0 ? n : end + 2;
                } else
                    break;
            }
            if (j >= n || (text[j] != '}' && text[j] != ']'))
                out += c;
        } else {
            out += c;
        }
    }
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(out, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = err.error != QJsonParseError::NoError ? err.errorString() : QStringLiteral("不是 JSON 对象");
        return {};
    }
    return doc.object();
}

QJsonObject monacoOptions(const QJsonObject &settings, const QString &language) {
    QJsonObject out;
    merge(out, settings);
    // "[markdown]" 与 "[markdown][mdx]" 这类语言覆盖, 后写的覆盖先写的
    QStringList langs{QStringLiteral("markdown")};
    if (language != QLatin1String("markdown"))
        langs << language;
    for (const QString &lang : std::as_const(langs))
        for (auto it = settings.begin(); it != settings.end(); ++it)
            if (it.key().startsWith(u'[') && it.key().contains(u'[' + lang + u']') && it.value().isObject())
                merge(out, it.value().toObject());
    return out;
}

QJsonObject readVscodeSettings(const QString &path, QString *error) {
    const QString abs = expandHome(path.isEmpty() ? defaultVscodeSettingsPath() : path);
    QFile f(abs);
    if (!f.exists()) {
        *error = QStringLiteral("找不到 ") + abs;
        return {};
    }
    if (f.size() > kMaxSettingsFile || !f.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("读不了 ") + abs;
        return {};
    }
    QString err;
    const QJsonObject settings = parseJsonc(f.readAll(), &err);
    if (!err.isEmpty())
        *error = QStringLiteral("解析失败: ") + err;
    return settings;
}

VscodeEditor readVscodeEditor(const QString &path, const QString &language) {
    QString err;
    const QJsonObject settings = readVscodeSettings(path, &err);
    if (!err.isEmpty())
        return {{}, err};
    return {monacoOptions(settings, language), {}};
}

} // namespace hxdl::write
