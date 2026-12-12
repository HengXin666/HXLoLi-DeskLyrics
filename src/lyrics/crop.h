// 博客预处理模式的裁剪: 按包围盒时间轴取上下两块, 外扩 30/10, 只缩不放, 各自水平居中, 整体垂直居中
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

    static CropSource fromDetail(const QJsonObject &detail);
};

struct DrawOp {
    QRect src;  // 1920x1080 帧内
    QRectF dst; // 目标缓冲内 (物理像素)
};

// 同 AssLyrics.tsx interpolateBoundsAtTime; 无内容返回 nullopt
std::optional<Bounds> boundsAt(const std::vector<BoundsPoint> &timeline, double tSec);

// 同 cropAndDraw; 没有上下块时为空
std::vector<DrawOp> cropLayout(const Bounds &b, QSize canvas, QSize dst);
// 时间轴空区间时博客把整帧缩放居中
std::vector<DrawOp> fitLayout(QSize canvas, QSize dst);

// 某一时刻该怎么画: 有时间轴按时间轴, 否则用固定包围盒, 都没有则整帧
std::vector<DrawOp> layoutAt(const CropSource &src, double tSec, QSize canvas, QSize dst);

} // namespace hxdl
