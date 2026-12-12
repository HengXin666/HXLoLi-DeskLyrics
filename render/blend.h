#pragma once
// fork (HengXin666/JavascriptSubtitlesOctopus) 的 SubtitleOctopus + renderBlend 原生版.
// 实现在 blend.cpp (由 tools/gen_blend.py 从 fork 源码生成, 逐字保留合成逻辑).

#include <memory>
#include <string>

#include <ass/ass.h>

namespace hxdl {

/// renderBlend 的结果: 非预乘 RGBA8, 只覆盖所有图层的包围盒, 坐标在帧内.
struct BlendFrame {
    int changed = 0;              ///< 同 ass_render_frame 的 detect_change (0/1/2)
    double blendMs = 0;           ///< fork 自己计的混合耗时 (毫秒)
    int x = 0, y = 0, w = 0, h = 0;
    const unsigned char *rgba = nullptr; ///< w*h*4, 下一次 renderBlend 前有效; 无图像为空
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

    ASS_Track *track() const;
    ASS_Renderer *assRenderer() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace hxdl
