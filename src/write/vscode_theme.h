// 在用户装的 VSCode 扩展里找 settings.json 选中的配色主题与文件图标主题, 读出配色和图标映射; 运行时读, 不打包进程序
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace hxdl::write {

struct VscodeLook {
    QString theme;          // workbench.colorTheme, 如 One Dark Pro Darker
    QString type;           // dark | light | hc
    QJsonObject colors;     // 工作台颜色, 如 editor.background, sideBar.background
    QJsonArray tokenColors; // TextMate 规则 [{scope, settings}]
    QString iconTheme;      // workbench.iconTheme, 如 vscode-icons
    QString iconBase;       // 图标主题 JSON 所在目录, iconPath 相对它
    QJsonObject icons;      // 图标主题 JSON
    QString error;          // 找不到或解析失败, 空表示都读到了
    bool operator==(const VscodeLook &) const = default;
};

// 默认的扩展目录: ~/.vscode/extensions, VSCodium 与系统内置扩展
QStringList defaultExtensionDirs();
// settingsPath 可带 ~
VscodeLook readVscodeLook(const QString &settingsPath, const QStringList &extensionDirs = defaultExtensionDirs());
// 文件树一行的图标 (file:// 地址); 没有图标主题时为空
QString iconUrl(const VscodeLook &look, const QString &name, bool dir, bool open, bool root);

} // namespace hxdl::write
