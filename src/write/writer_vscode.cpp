// Writer 里沿用 VSCode 的部分: 编辑器设置, 配色主题与文件图标主题
#include "write/writer.h"

#include "write/vscode_settings.h"

#include <QDir>

namespace hxdl::write {

namespace {

QString tilde(const QString &path) {
    const QString home = QDir::homePath();
    return path.startsWith(home + u'/') ? u'~' + path.mid(home.size()) : path;
}

} // namespace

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

void Writer::refreshLook() {
    VscodeLook next = followVscode() ? readVscodeLook(vscodeSettings()) : VscodeLook{};
    if (next == look_)
        return;
    look_ = std::move(next);
    emit lookChanged();
}

QJsonObject Writer::look() const {
    return {{QStringLiteral("theme"), look_.colors.isEmpty() ? QString() : look_.theme},
            {QStringLiteral("type"), look_.type},
            {QStringLiteral("colors"), look_.colors},
            {QStringLiteral("icons"), !look_.icons.isEmpty()}};
}

QJsonObject Writer::editorTheme() const {
    if (look_.colors.isEmpty())
        return {};
    return {{QStringLiteral("name"), look_.theme},
            {QStringLiteral("type"), look_.type},
            {QStringLiteral("colors"), look_.colors},
            {QStringLiteral("tokenColors"), look_.tokenColors}};
}

QString Writer::fileIcon(const QString &name, bool dir, bool open, bool root) const {
    return iconUrl(look_, name, dir, open, root);
}

} // namespace hxdl::write
