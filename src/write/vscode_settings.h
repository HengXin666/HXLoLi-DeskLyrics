// 读 VSCode 用户设置 (settings.json, JSONC) 里编辑器的项, 转成 Monaco 的选项; 写作编辑器沿用 VSCode 的字体, 行高,
// 光标等
#pragma once

#include <QJsonObject>
#include <QString>

namespace hxdl::write {

// VSCode 默认的用户设置文件
QString defaultVscodeSettingsPath();
// JSONC (注释, 结尾逗号) 转 JSON; 出错时 error 非空并返回空对象
QJsonObject parseJsonc(const QByteArray &text, QString *error);
// settings 里 editor.* 与 "[language]" 覆盖中 Monaco 认识的项, 键去掉 editor. 前缀, 点分键拆成嵌套对象
QJsonObject monacoOptions(const QJsonObject &settings, const QString &language);

// 整份用户设置; path 可带 ~, 空为默认位置; 文件缺失或解析失败时 error 非空并返回空对象
QJsonObject readVscodeSettings(const QString &path, QString *error);

struct VscodeEditor {
    QJsonObject options; // 空表示没读到
    QString error;       // 文件缺失或解析失败
};
// path 可带 ~; language 是 markdown 或 mdx (mdx 也吃 [markdown] 覆盖)
VscodeEditor readVscodeEditor(const QString &path, const QString &language = QStringLiteral("markdown"));

} // namespace hxdl::write
