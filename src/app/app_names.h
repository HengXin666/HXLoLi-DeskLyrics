// 应用的名字: 命令与目录名, 显示名, 界面字体, 以及改名前的旧目录名 (只给迁移用)
#pragma once

#include <QString>

namespace hxdl {

inline const QString kAppId = QStringLiteral("hxloli-studio");
inline const QString kDisplayName = QStringLiteral("HXLoLi Studio");
inline const QString kAppIcon = QStringLiteral(":/icons/hxloli-studio.png");
// 整个界面 (主窗口, 写作页, 网页里的界面文字) 一个字体, 不跟系统默认字体走
inline const QString kUiFont = QStringLiteral("Noto Sans CJK SC");
inline const QString kLegacyAppId = QStringLiteral("hx-desk-lyrics");

} // namespace hxdl
