#pragma once
// fork (HengXin666/JavascriptSubtitlesOctopus) 的 SubtitleOctopus + renderBlend 原生版.
// 实现在 blend.cpp (由 tools/gen_blend.py 从 fork 源码生成, 逐字保留合成逻辑).

#include <memory>
#include <string>
#include <vector>

#include <ass/ass.h>

namespace hxdl {

/// renderBlend 的结果: 非预乘 RGBA8, 只覆盖所有图层的包围盒, 坐标在帧内.
struct BlendFrame {
    int changed = 0;              ///< 同 ass_render_frame 的 detect_change (0/1/2)
    double blendMs = 0;           ///< fork 自己计的混合耗时 (毫秒)
    int x = 0, y = 0, w = 0, h = 0;
    const unsigned char *rgba = nullptr; ///< w*h*4, 下一次 renderBlend 前有效; 无图像为空
};

/// renderClusters 的一块: 坐标在帧内, rgba 为 ClusterFrame::rgba 里从 offset 起的 w*h*4 字节 (非预乘)
struct BlendPiece {
    int x = 0, y = 0, w = 0, h = 0;
    size_t offset = 0;
};

/// 按簇合成的结果: 各块包围盒互不相交; 拼回 union 包围盒 (其余填 0) 与 renderBlend 逐字节相同
struct ClusterFrame {
    int changed = 0;
    double blendMs = 0;
    bool hasImage = false; ///< 同 renderBlend 有无图像
    int unionX = 0, unionY = 0, unionW = 0, unionH = 0;
    std::vector<BlendPiece> pieces;
    std::vector<unsigned char> rgba;
};

class OctopusRenderer {
public:
    /// defaultFont: 对应 Worker 的 "/fonts/.fallback-default.woff2";
    /// fontsConf: 对应 "/assets/fonts.conf" (只含字体目录与三条别名)
    OctopusRenderer(int frameW, int frameH, const std::string &defaultFont,
                    const std::string &fontsConf, int logLevel = 1);
    ~OctopusRenderer();
    OctopusRenderer(const OctopusRenderer &) = delete;
    OctopusRenderer &operator=(const OctopusRenderer &) = delete;

    /// 同 Worker setTrack: 重建 library/renderer 后读入 ASS 文件 (失败时 fork 代码直接 exit(4))
    void createTrack(const std::string &assPath);
    void resizeCanvas(int frameW, int frameH);
    /// 同 Worker blendRender: tm 为秒, 内部 (int)(tm*1000)
    BlendFrame renderBlend(double timeS, bool force);
    /// 与 renderBlend 同一时刻同一结果, 但只合成有图层的簇, 跳过行与行之间的空白; 结果在下一次调用前有效
    const ClusterFrame &renderClusters(double timeS, bool force);

    ASS_Track *track() const;
    ASS_Renderer *assRenderer() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace hxdl
