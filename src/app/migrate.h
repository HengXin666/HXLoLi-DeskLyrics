// 自启动项, 以及从旧名 hx-desk-lyrics 的配置, 缓存与自启动项迁到 hxloli-studio (旧的除曲库文件外原样保留)
#pragma once

#include <QString>

namespace hxdl {

QString autostartPath();

// 本程序的可执行文件; AppImage 里 applicationFilePath 是挂载点里的临时路径, 要用 $APPIMAGE
QString selfExecutable();

// 写一个以 --hidden 启动本程序的自启动项
bool writeAutostartEntry(const QString &path);

// 新目录不存在时才复制, 曲库文件只在还有按 tag 分的目录时收拢, 所以每次启动都可以调用
void migrateLegacyDirs();

// 旧自启动项换成指向本程序的新项, 免得登录时起两份
void migrateLegacyAutostart();

} // namespace hxdl
