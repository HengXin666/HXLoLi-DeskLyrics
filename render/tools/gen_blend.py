#!/usr/bin/env python3
"""由 fork 的 src/SubtitleOctopus.cpp 生成 render/blend.cpp.

只做下列文本替换, 其余逐字保留 (renderBlend / ReusableBuffer2D / VSFilterMod 贴图逻辑一字不改):
  1. 去掉 `#include "libass.cpp"` (WebIDL 包装, 原生不用)
  2. `#define emscripten_get_now() 0.0` -> 返回 CLOCK_MONOTONIC 毫秒 (与 emscripten_get_now 同单位)
  3. 字面量 "/assets/fonts.conf" -> hxdl_fonts_conf_path() (原生字体集目录各自生成 fonts.conf)
  4. 去掉 `int main(...)` 与末尾 `#ifdef __EMSCRIPTEN__ #include "./SubOctpInterface.cpp"` 块
然后在文件末尾追加 blend.h 里 hxdl::OctopusRenderer 的薄包装.

用法: gen_blend.py <SubtitleOctopus.cpp> <out blend.cpp>
"""
import sys

src_path, out_path = sys.argv[1], sys.argv[2]
src = open(src_path, encoding="utf-8").read()


def must_replace(text, old, new):
    if text.count(old) != 1:
        raise SystemExit(f"gen_blend: 期望恰好 1 处 {old!r}, 实际 {text.count(old)}")
    return text.replace(old, new)


src = must_replace(src, '#include "libass.cpp"\n', '/* hxdl: 去掉 #include "libass.cpp" (WebIDL 包装) */\n')
src = must_replace(
    src,
    "#define emscripten_get_now() 0.0\n",
    "static double emscripten_get_now() { /* hxdl: 原生计时, 毫秒 */\n"
    "    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);\n"
    "    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;\n"
    "}\n",
)
src = must_replace(src, '"/assets/fonts.conf"', "hxdl_fonts_conf_path() /* hxdl: 原为 \"/assets/fonts.conf\" */")
src = must_replace(src, "int main(int argc, char *argv[]) { return 0; }\n", "/* hxdl: 去掉 main */\n")
src = must_replace(
    src,
    '#ifdef __EMSCRIPTEN__\n#include "./SubOctpInterface.cpp"\n#endif\n',
    "/* hxdl: 去掉 SubOctpInterface.cpp (WebIDL 绑定) */\n",
)

prelude = """// 由 tools/gen_blend.py 从 third_party/octopus/SubtitleOctopus.cpp 生成, 不要手改.
// 来源: https://github.com/HengXin666/JavascriptSubtitlesOctopus src/SubtitleOctopus.cpp @ 91ba0f7
// 替换项见 gen_blend.py 文件头; 其余逐字保留.
#include "blend.h"
#include <time.h>
static std::string g_hxdl_fonts_conf;
static const char *hxdl_fonts_conf_path() { return g_hxdl_fonts_conf.c_str(); }
// ---------------- 以下为 fork 源码 ----------------
"""

facade = """
// ---------------- 以上为 fork 源码 ----------------
namespace hxdl {

struct OctopusRenderer::Impl {
    SubtitleOctopus oct;
};

OctopusRenderer::OctopusRenderer(int frameW, int frameH, const std::string &defaultFont,
                                 const std::string &fontsConf, int logLevel)
    : m_impl(new Impl) {
    g_hxdl_fonts_conf = fontsConf;
    m_impl->oct.setLogLevel(logLevel);
    // 与 pre-worker.js 同序: initLibrary(w, h, "/fonts/.fallback-...") -> setDropAnimations(false)
    m_impl->oct.initLibrary(frameW, frameH, const_cast<char *>(defaultFont.c_str()));
    m_impl->oct.setDropAnimations(0);
}

OctopusRenderer::~OctopusRenderer() { m_impl->oct.quitLibrary(); }

void OctopusRenderer::createTrack(const std::string &assPath) {
    // 与 Worker 的 setTrack 相同: createTrack = reloadLibrary + ass_read_file + scanAnimations
    m_impl->oct.createTrack(const_cast<char *>(assPath.c_str()));
}

void OctopusRenderer::resizeCanvas(int frameW, int frameH) { m_impl->oct.resizeCanvas(frameW, frameH); }

BlendFrame OctopusRenderer::renderBlend(double timeS, bool force) {
    RenderBlendResult *r = m_impl->oct.renderBlend(timeS, force ? 1 : 0);
    BlendFrame f{};
    f.changed = r->changed;
    f.blendMs = r->blend_time;
    if (r->image) {
        f.x = r->dest_x;
        f.y = r->dest_y;
        f.w = r->dest_width;
        f.h = r->dest_height;
        f.rgba = r->image;
    }
    return f;
}

ASS_Track *OctopusRenderer::track() const { return m_impl->oct.track; }
ASS_Renderer *OctopusRenderer::assRenderer() const { return m_impl->oct.ass_renderer; }

} // namespace hxdl
"""

open(out_path, "w", encoding="utf-8").write(prelude + src + facade)
print(f"gen_blend: 写出 {out_path}")
