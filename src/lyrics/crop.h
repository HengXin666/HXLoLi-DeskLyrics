// 博客预处理模式的裁剪: 按包围盒时间轴取上下两块, 外扩 30/10, 只缩不放, 各自水平居中, 整体垂直居中.
// 桌面浮窗与博客不同: 每一刻的歌词块都铺满浮窗的高或宽 (不再只缩不放). 为了放大后仍清晰, 渲染画布按倍数 k
// 放大 (1920k x 1080k, libass 按新尺寸出字), k 取整首歌 80% 的块所需的放大倍数, 这些块都是从大图缩小画出;
// 浮窗不大于博客的裁剪尺寸时 k = 1, 缩小的结果与博客逐像素相同
#pragma once

#include <QJsonObject>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <optional>
#include <vector>

namespace hxdl {

struct Bounds {
    int topYMin = 0, topYMax = 0, btmYMin = 0, btmYMax = 0, left = 0, right = 0;
    std::optional<int> leftT, rightT, leftB, rightB;

    bool hasTop() const { return topYMax > 0; }
    bool hasBtm() const { return btmYMax > 0; }
    bool hasContent() const { return hasTop() || hasBtm() || right > 0; }
};

struct BoundsPoint {
    double t = 0; // 秒
    Bounds b;
};

// MusicTrackDetail 里的 assBoundsTimeline (优先) 或 assBounds
struct CropSource {
    std::vector<BoundsPoint> timeline;
    std::optional<Bounds> fixed;

    // 每个包围盒裁出来的宽与总高 (1920x1080 坐标, 含外扩); 没有包围盒时为整帧. 用来算画布倍数
    std::vector<QSize> extents;
    // 在 dst (物理像素) 里铺满时, 整首歌大多数块 (80 分位) 需要的放大倍数
    double maxScaleFor(QSize dst) const;

    static CropSource fromDetail(const QJsonObject &detail);
};

struct DrawOp {
    QRect src;  // 1920x1080 帧内
    QRectF dst; // 目标缓冲内 (物理像素)
};

// 同 AssLyrics.tsx interpolateBoundsAtTime; 无内容返回 nullopt
std::optional<Bounds> boundsAt(const std::vector<BoundsPoint> &timeline, double tSec);

// 同 cropAndDraw; 没有上下块时为空. canvas 宽不是 1920 时按 canvas.width() / 1920 放大包围盒
std::vector<DrawOp> cropLayout(const Bounds &b, QSize canvas, QSize dst);
// 一组包围盒裁出来的宽与总高 (1920x1080 坐标, 含外扩)
QSize cropExtent(const Bounds &b);
// 时间轴空区间时博客把整帧缩放居中
std::vector<DrawOp> fitLayout(QSize canvas, QSize dst);

// 某一时刻该怎么画: 有时间轴按时间轴, 否则用固定包围盒, 都没有则整帧
std::vector<DrawOp> layoutAt(const CropSource &src, double tSec, QSize canvas, QSize dst);

} // namespace hxdl
