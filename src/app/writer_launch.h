// 写作窗口在独立进程里: --write / --new / --open 走这里, 按需加载写作插件 (QtWebEngine), 播放器进程不碰它
#pragma once

#include <QStringList>

namespace hxdl {

// 命令行里有写作参数
bool wantsWriter(int argc, char *argv[]);
int runWriter(int argc, char *argv[]);
// 从托盘或主窗口打开: 另起一个本程序的 --write 进程 (已在运行就交给它)
void openWriter(const QStringList &extra = {});
// AppImage 里 applicationFilePath 是挂载点里的临时路径, 要用 $APPIMAGE
QString selfExecutable();

} // namespace hxdl
