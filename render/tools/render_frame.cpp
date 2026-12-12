// hxdl-render-frame <ass> <fonts_dir> <time_ms[,time_ms...]> <out.png>
// 按博客预处理模式 (1920x1080) 渲染一帧: fork libass + renderBlend, 输出:
//   out.png   整帧 1920x1080 非预乘 RGBA (无损)
//   out.rgba  renderBlend 原始包围盒字节 (w*h*4)
//   out.json  {time_ms, changed, x, y, w, h, render_ms, blend_ms}
// 多个时刻时 out.png 视为前缀, 写 <前缀>-<t>.png 等; HXDL_CLUSTERS=1 时走按簇合成再拼回.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <unistd.h>

#include "blend.h"
#include "fontset.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

namespace fs = std::filesystem;

static std::vector<long long> parseTimes(const std::string &s) {
    std::vector<long long> v;
    size_t p = 0;
    while (p <= s.size()) {
        size_t q = s.find(',', p);
        if (q == std::string::npos)
            q = s.size();
        if (q > p)
            v.push_back(std::stoll(s.substr(p, q - p)));
        p = q + 1;
    }
    return v;
}

int main(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "用法: %s <ass> <fonts_dir> <time_ms[,..]> <out.png>\n", argv[0]);
        return 2;
    }
    const std::string ass = fs::absolute(argv[1]).string();
    const auto times = parseTimes(argv[3]);
    const std::string out = fs::absolute(argv[4]).string();
    const std::string work = fs::temp_directory_path().string() + "/hxdl-render-" + std::to_string(getpid());

    hxdl::FontSet fset;
    try {
        fset = hxdl::makeFontSet(argv[2], work);
    } catch (const std::exception &e) {
        std::fprintf(stderr, "字体集错误: %s\n", e.what());
        return 3;
    }
    // \1img 路径相对 ASS 所在目录 (博客把相对路径原样写进 Worker FS, cwd 为 /)
    fs::current_path(fs::path(ass).parent_path());

    const int W = 1920, H = 1080;
    // HXDL_CLUSTERS=1: 用 renderClusters (按簇合成) 代替 renderBlend
    const bool clusters = std::getenv("HXDL_CLUSTERS") && std::string(std::getenv("HXDL_CLUSTERS")) == "1";
    // HXDL_ASS_LOG=6 打开 libass 详细日志 (字体选择等); 默认 1 只报错误
    const char *logEnv = std::getenv("HXDL_ASS_LOG");
    hxdl::OctopusRenderer r(W, H, fset.defaultFont, fset.fontsConf, logEnv ? std::atoi(logEnv) : 1);
    auto t0 = std::chrono::steady_clock::now();
    r.createTrack(ass);
    auto t1 = std::chrono::steady_clock::now();
    std::fprintf(stderr, "createTrack %.1f ms, events=%d\n",
                 std::chrono::duration<double, std::milli>(t1 - t0).count(), r.track()->n_events);

    for (long long tms : times) {
        std::string base = out;
        if (base.size() > 4 && base.substr(base.size() - 4) == ".png")
            base.resize(base.size() - 4);
        if (times.size() > 1)
            base += "-" + std::to_string(tms);

        auto a = std::chrono::steady_clock::now();
        // 与浏览器一致: JS 传秒 (ms/1000 的 double), C++ 里 (int)(tm*1000)
        hxdl::BlendFrame f;
        std::vector<unsigned char> assembled;
        if (clusters) {
            // 按簇合成后拼回整体包围盒, 与 renderBlend 的输出逐字节可比
            const hxdl::ClusterFrame &c = r.renderClusters(static_cast<double>(tms) / 1000.0, true);
            f.changed = c.changed;
            f.blendMs = c.blendMs;
            if (c.hasImage) {
                f.x = c.unionX;
                f.y = c.unionY;
                f.w = c.unionW;
                f.h = c.unionH;
                assembled.assign(static_cast<size_t>(f.w) * f.h * 4, 0);
                for (const hxdl::BlendPiece &pc : c.pieces)
                    for (int y = 0; y < pc.h; ++y)
                        std::memcpy(&assembled[(static_cast<size_t>(pc.y - f.y + y) * f.w + (pc.x - f.x)) * 4],
                                    &c.rgba[pc.offset + static_cast<size_t>(y) * pc.w * 4], static_cast<size_t>(pc.w) * 4);
                f.rgba = assembled.data();
            }
            std::fprintf(stderr, "clusters: %zu pieces\n", c.pieces.size());
        } else {
            f = r.renderBlend(static_cast<double>(tms) / 1000.0, true);
        }
        auto b = std::chrono::steady_clock::now();
        const double totalMs = std::chrono::duration<double, std::milli>(b - a).count();

        std::vector<unsigned char> full(static_cast<size_t>(W) * H * 4, 0);
        if (f.rgba) {
            std::ofstream(base + ".rgba", std::ios::binary)
                .write(reinterpret_cast<const char *>(f.rgba), static_cast<std::streamsize>(f.w) * f.h * 4);
            for (int y = 0; y < f.h; ++y) {
                const int fy = f.y + y;
                if (fy < 0 || fy >= H)
                    continue;
                for (int x = 0; x < f.w; ++x) {
                    const int fx = f.x + x;
                    if (fx < 0 || fx >= W)
                        continue;
                    std::memcpy(&full[(static_cast<size_t>(fy) * W + fx) * 4], f.rgba + (static_cast<size_t>(y) * f.w + x) * 4, 4);
                }
            }
        }
        stbi_write_png((base + ".png").c_str(), W, H, 4, full.data(), W * 4);
        std::ofstream(base + ".json") << "{\"time_ms\":" << tms << ",\"changed\":" << f.changed
                                      << ",\"x\":" << f.x << ",\"y\":" << f.y << ",\"w\":" << f.w
                                      << ",\"h\":" << f.h << ",\"render_blend_ms\":" << totalMs
                                      << ",\"blend_ms\":" << f.blendMs << "}\n";
        std::printf("%lld ms: bbox %d,%d %dx%d changed=%d %.2f ms -> %s.png\n", tms, f.x, f.y, f.w, f.h,
                    f.changed, totalMs, base.c_str());
    }
    std::error_code ec;
    fs::remove_all(work, ec);
    return 0;
}
