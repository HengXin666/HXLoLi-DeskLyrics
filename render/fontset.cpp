#include "fontset.h"

#include <filesystem>
#include <fstream>
#include <stdexcept>

#include <fontconfig/fontconfig.h>

namespace hxdl {

namespace fs = std::filesystem;

FontSet makeFontSet(const std::string &fontsDir, const std::string &workDir) {
    FontSet s;
    s.dir = fs::absolute(fontsDir).lexically_normal().string();
    if (!s.dir.empty() && s.dir.back() == '/')
        s.dir.pop_back();
    s.defaultFont = s.dir + "/.fallback-default.woff2";
    if (!fs::exists(s.defaultFont))
        throw std::runtime_error("缺少兜底字体: " + s.defaultFont);

    fs::create_directories(workDir);
    const std::string cache = fs::absolute(workDir).string() + "/fc-cache";
    s.fontsConf = fs::absolute(workDir).string() + "/fonts.conf";
    std::ofstream out(s.fontsConf, std::ios::trunc);
    // 与 fork assets/fonts.conf 相同, 只把 /fonts 与 /fontconfig 换成本机路径
    out << "<?xml version=\"1.0\"?>\n<!DOCTYPE fontconfig SYSTEM \"fonts.dtd\">\n<fontconfig>\n"
        << "\t<dir>" << s.dir << "</dir>\n";
    for (auto [from, to] : {std::pair{"mono", "monospace"}, std::pair{"sans serif", "sans-serif"},
                            std::pair{"sans", "sans-serif"}}) {
        out << "\t<match target=\"pattern\">\n\t\t<test qual=\"any\" name=\"family\">\n\t\t\t<string>"
            << from << "</string>\n\t\t</test>\n\t\t<edit name=\"family\" mode=\"assign\" "
            << "binding=\"same\">\n\t\t\t<string>" << to << "</string>\n\t\t</edit>\n\t</match>\n";
    }
    out << "\t<cachedir>" << cache << "</cachedir>\n"
        << "\t<config>\n\t\t<rescan>\n\t\t\t<int>30</int>\n\t\t</rescan>\n\t</config>\n</fontconfig>\n";
    out.close();

    FcConfig *cfg = FcConfigCreate();
    const bool ok = FcConfigParseAndLoad(cfg, reinterpret_cast<const FcChar8 *>(s.fontsConf.c_str()), FcTrue);
    FcConfigDestroy(cfg);
    if (!ok)
        throw std::runtime_error("fonts.conf 解析失败: " + s.fontsConf);
    return s;
}

} // namespace hxdl
