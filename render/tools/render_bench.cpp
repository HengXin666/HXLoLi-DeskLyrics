// hxdl-render-bench <ass> <fonts_dir> <start_ms> <dur_ms> [fps=30] [rounds=1]
// 按 Worker blendRender 的方式 (force=0) 连续渲染 dur_ms 毫秒, 统计每帧 render+blend 耗时与 changed 分布; HXDL_CLUSTERS=1 测按簇合成.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include <sys/resource.h>
#include <unistd.h>

#include "blend.h"
#include "fontset.h"

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

static double cpuMs() {
    rusage ru{};
    getrusage(RUSAGE_SELF, &ru);
    return (ru.ru_utime.tv_sec + ru.ru_stime.tv_sec) * 1000.0 + (ru.ru_utime.tv_usec + ru.ru_stime.tv_usec) / 1000.0;
}

int main(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "用法: %s <ass> <fonts_dir> <start_ms> <dur_ms> [fps=30] [rounds=1]\n", argv[0]);
        return 2;
    }
    const std::string ass = fs::absolute(argv[1]).string();
    const long long start = std::stoll(argv[3]), dur = std::stoll(argv[4]);
    const int fps = argc > 5 ? std::stoi(argv[5]) : 30;
    const int rounds = argc > 6 ? std::stoi(argv[6]) : 1;
    // HXDL_CLUSTERS=1: 测按簇合成 (renderClusters)
    const char *ce = std::getenv("HXDL_CLUSTERS");
    const bool clusters = ce && std::string(ce) == "1";
    const std::string work = fs::temp_directory_path().string() + "/hxdl-bench-" + std::to_string(getpid());
    hxdl::FontSet fset = hxdl::makeFontSet(argv[2], work);
    fs::current_path(fs::path(ass).parent_path());

    hxdl::OctopusRenderer r(1920, 1080, fset.defaultFont, fset.fontsConf);
    r.createTrack(ass);

    const int n = static_cast<int>(dur * fps / 1000);
    for (int round = 0; round < rounds; ++round) {
        std::vector<double> all, drawn;
        int changed0 = 0, changed1 = 0, changed2 = 0;
        long long pixels = 0;
        double blendSum = 0;
        const double c0 = cpuMs();
        const auto w0 = Clock::now();
        for (int i = 0; i < n; ++i) {
            const double t = (start + i * 1000.0 / fps) / 1000.0;
            const auto a = Clock::now();
            int changed = 0;
            bool has = false;
            long long px = 0;
            double bms = 0;
            if (clusters) {
                const hxdl::ClusterFrame &c = r.renderClusters(t, false);
                changed = c.changed;
                has = !c.pieces.empty();
                for (const auto &pc : c.pieces)
                    px += static_cast<long long>(pc.w) * pc.h;
                bms = c.blendMs;
            } else {
                hxdl::BlendFrame f = r.renderBlend(t, false);
                changed = f.changed;
                has = f.rgba != nullptr;
                px = static_cast<long long>(f.w) * f.h;
                bms = f.blendMs;
            }
            const double ms = std::chrono::duration<double, std::milli>(Clock::now() - a).count();
            all.push_back(ms);
            (changed == 0 ? changed0 : changed == 1 ? changed1 : changed2)++;
            if (has) {
                drawn.push_back(ms);
                pixels += px;
                blendSum += bms;
            }
        }
        const double wall = std::chrono::duration<double, std::milli>(Clock::now() - w0).count();
        const double cpu = cpuMs() - c0;
        std::sort(all.begin(), all.end());
        auto pct = [&](double p) { return all.empty() ? 0.0 : all[std::min<size_t>(all.size() - 1, size_t(p * all.size()))]; };
        double sum = 0;
        for (double v : all)
            sum += v;
        std::printf("round %d: frames=%d fps=%d changed0=%d changed1=%d changed2=%d blended=%zu\n", round, n, fps,
                    changed0, changed1, changed2, drawn.size());
        std::printf("  per-frame ms: mean=%.3f p50=%.3f p95=%.3f max=%.3f; blend mean (blended frames)=%.3f; "
                    "mean bbox px=%.0f\n",
                    sum / n, pct(0.5), pct(0.95), all.back(), drawn.empty() ? 0 : blendSum / drawn.size(),
                    drawn.empty() ? 0.0 : double(pixels) / drawn.size());
        std::printf("  wall=%.1f ms, cpu=%.1f ms for %.1f s of playback -> single-core %.2f%%, of 32 threads %.3f%%\n",
                    wall, cpu, dur / 1000.0, cpu / dur * 100.0, cpu / dur * 100.0 / 32);
    }
    return 0;
}
