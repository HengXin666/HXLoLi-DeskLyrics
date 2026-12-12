#pragma once
// 字体集: 一个目录 + 一份只认这个目录的 fonts.conf (与 fork assets/fonts.conf 同形).

#include <string>

namespace hxdl {

struct FontSet {
    std::string dir;         ///< 字体目录 (Worker 的 /fonts)
    std::string defaultFont; ///< <dir>/.fallback-default.woff2
    std::string fontsConf;   ///< 生成的 fonts.conf 路径
};

/// 在 workDir 写 fonts.conf (dir=fontsDir, 别名同 fork, cachedir=workDir/fc-cache),
/// 并用 FcConfigParseAndLoad 自检, 失败抛 std::runtime_error (防止 libass 静默回落系统字体).
FontSet makeFontSet(const std::string &fontsDir, const std::string &workDir);

} // namespace hxdl
