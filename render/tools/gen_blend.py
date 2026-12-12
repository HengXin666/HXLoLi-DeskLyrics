#!/usr/bin/env python3
"""由 fork 的 src/SubtitleOctopus.cpp 生成 render/blend.cpp.

只做下列文本替换, 其余逐字保留 (renderBlend / ReusableBuffer2D / VSFilterMod 贴图逻辑一字不改):
  1. 去掉 `#include "libass.cpp"` (WebIDL 包装, 原生不用)
  2. `#define emscripten_get_now() 0.0` -> 返回 CLOCK_MONOTONIC 毫秒 (与 emscripten_get_now 同单位)
  3. 字面量 "/assets/fonts.conf" -> hxdl_fonts_conf_path() (原生字体集目录各自生成 fonts.conf)
  4. renderBlend 在 ass_render_frame 之后拆成 blendList(img) (函数体不变, 供按簇合成)
  5. 去掉 `int main(...)` 与末尾 `#ifdef __EMSCRIPTEN__ #include "./SubOctpInterface.cpp"` 块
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
# renderBlend 的合成部分拆成 blendList(img), 供 OctopusRenderer::renderClusters 按簇调用; 两段函数体都不改
src = must_replace(
    src,
    "            return &m_blendResult;\n"
    "        }\n"
    "\n"
    "        double start_blend_time = emscripten_get_now();\n",
    "            return &m_blendResult;\n"
    "        }\n"
    "        return blendList(img); /* hxdl: 合成拆到 blendList */\n"
    "    }\n"
    "\n"
    "    RenderBlendResult* blendList(ASS_Image *img) { /* hxdl: 原 renderBlend 的后半段 */\n"
    "        double start_blend_time = emscripten_get_now();\n",
)
src = must_replace(
    src,
    '#ifdef __EMSCRIPTEN__\n#include "./SubOctpInterface.cpp"\n#endif\n',
    "/* hxdl: 去掉 SubOctpInterface.cpp (WebIDL 绑定) */\n",
)

prelude = """// 由 tools/gen_blend.py 从 third_party/octopus/SubtitleOctopus.cpp 生成, 不要手改.
// 来源: https://github.com/HengXin666/JavascriptSubtitlesOctopus src/SubtitleOctopus.cpp @ 91ba0f7
// 替换项见 gen_blend.py 文件头; 其余逐字保留.
#include "blend.h"
#include <algorithm>
#include <time.h>
#include <vector>
static std::string g_hxdl_fonts_conf;
static const char *hxdl_fonts_conf_path() { return g_hxdl_fonts_conf.c_str(); }
// ---------------- 以下为 fork 源码 ----------------
"""

facade = """
// ---------------- 以上为 fork 源码 ----------------
namespace hxdl {

struct OctopusRenderer::Impl {
    SubtitleOctopus oct;
    ClusterFrame clusters;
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

// 按簇合成: 图层按矩形相交 (含 kClusterGap 像素间隙) 聚成包围盒互不相交的簇, 每簇用 fork 的 blendList 单独合成.
// 不同簇的图层不覆盖同一像素, 簇内保持原顺序, 所以每个像素的运算与整块合成完全相同; 簇外像素在整块输出里本来就是 0
namespace {
constexpr int kClusterGap = 4;

struct Box {
    int x0, y0, x1, y1; // 含 x0, 不含 x1
    bool touches(const Box &o) const {
        return x0 < o.x1 + kClusterGap && o.x0 < x1 + kClusterGap && y0 < o.y1 + kClusterGap && o.y0 < y1 + kClusterGap;
    }
    void unite(const Box &o) {
        x0 = std::min(x0, o.x0);
        y0 = std::min(y0, o.y0);
        x1 = std::max(x1, o.x1);
        y1 = std::max(y1, o.y1);
    }
};
} // namespace

const ClusterFrame &OctopusRenderer::renderClusters(double timeS, bool force) {
    ClusterFrame &out = m_impl->clusters;
    out.changed = 0;
    out.blendMs = 0;
    out.hasImage = false;
    out.pieces.clear();
    out.rgba.clear();
    SubtitleOctopus &oct = m_impl->oct;
    ASS_Image *img = ass_render_frame(oct.ass_renderer, oct.track, (int)(timeS * 1000), &out.changed);
    if (img == NULL || (out.changed == 0 && !force))
        return out;

    // 与 renderBlend 相同的整体包围盒 (首个图层即使为空也计入)
    int min_x = img->dst_x, min_y = img->dst_y;
    int max_x = img->dst_x + img->w - 1, max_y = img->dst_y + img->h - 1;
    std::vector<ASS_Image *> layers;
    for (ASS_Image *cur = img; cur != NULL; cur = cur->next) {
        if (cur != img && cur->w != 0 && cur->h != 0) {
            min_x = std::min(min_x, cur->dst_x);
            min_y = std::min(min_y, cur->dst_y);
            max_x = std::max(max_x, cur->dst_x + cur->w - 1);
            max_y = std::max(max_y, cur->dst_y + cur->h - 1);
        }
        if (cur->w != 0 && cur->h != 0)
            layers.push_back(cur);
    }
    if (max_x - min_x + 1 == 0 || max_y - min_y + 1 == 0 || layers.empty())
        return out;
    out.unionX = min_x;
    out.unionY = min_y;
    out.unionW = max_x - min_x + 1;
    out.unionH = max_y - min_y + 1;
    out.hasImage = true;

    // 聚簇: 反复合并相交的包围盒直到互不相交
    std::vector<Box> boxes;
    std::vector<int> owner(layers.size());
    boxes.reserve(layers.size());
    for (size_t i = 0; i < layers.size(); ++i) {
        const ASS_Image *l = layers[i];
        boxes.push_back({l->dst_x, l->dst_y, l->dst_x + l->w, l->dst_y + l->h});
        owner[i] = int(i);
    }
    std::vector<int> alive(boxes.size());
    for (size_t i = 0; i < alive.size(); ++i)
        alive[i] = int(i);
    for (bool merged = true; merged;) {
        merged = false;
        for (size_t a = 0; a < alive.size(); ++a) {
            for (size_t b = a + 1; b < alive.size();) {
                if (boxes[alive[a]].touches(boxes[alive[b]])) {
                    boxes[alive[a]].unite(boxes[alive[b]]);
                    for (int &o : owner)
                        if (o == alive[b])
                            o = alive[a];
                    alive.erase(alive.begin() + b);
                    merged = true;
                } else {
                    ++b;
                }
            }
        }
    }

    // 每簇: 浅拷贝图层并重连 next (不动 libass 自己的链表, 它下一帧要拿来比较), 交给 blendList
    std::vector<ASS_Image> chain;
    for (int c : alive) {
        chain.clear();
        for (size_t i = 0; i < layers.size(); ++i)
            if (owner[i] == c)
                chain.push_back(*layers[i]);
        for (size_t i = 0; i < chain.size(); ++i)
            chain[i].next = i + 1 < chain.size() ? &chain[i + 1] : NULL;
        RenderBlendResult *r = oct.blendList(&chain[0]);
        if (!r->image)
            continue;
        out.blendMs += r->blend_time;
        const size_t bytes = size_t(r->dest_width) * r->dest_height * 4;
        out.pieces.push_back({r->dest_x, r->dest_y, r->dest_width, r->dest_height, out.rgba.size()});
        out.rgba.insert(out.rgba.end(), r->image, r->image + bytes);
    }
    return out;
}

ASS_Track *OctopusRenderer::track() const { return m_impl->oct.track; }
ASS_Renderer *OctopusRenderer::assRenderer() const { return m_impl->oct.ass_renderer; }

} // namespace hxdl
"""

open(out_path, "w", encoding="utf-8").write(prelude + src + facade)
print(f"gen_blend: 写出 {out_path}")
