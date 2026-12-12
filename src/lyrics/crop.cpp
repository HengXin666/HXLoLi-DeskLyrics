#include "lyrics/crop.h"

#include <QJsonArray>
#include <algorithm>
#include <cmath>

namespace hxdl {

namespace {

// JS Math.round: 0.5 向正无穷
int jsRound(double v) {
    return int(std::floor(v + 0.5));
}

std::optional<int> optInt(const QJsonObject &o, const char *key) {
    const QJsonValue v = o.value(QLatin1String(key));
    if (!v.isDouble())
        return std::nullopt;
    return int(v.toDouble());
}

Bounds parseBounds(const QJsonObject &o) {
    Bounds b;
    b.topYMin = o.value(QLatin1String("topYMin")).toInt();
    b.topYMax = o.value(QLatin1String("topYMax")).toInt();
    b.btmYMin = o.value(QLatin1String("btmYMin")).toInt();
    b.btmYMax = o.value(QLatin1String("btmYMax")).toInt();
    b.left = o.value(QLatin1String("left")).toInt();
    b.right = o.value(QLatin1String("right")).toInt();
    b.leftT = optInt(o, "leftT");
    b.rightT = optInt(o, "rightT");
    b.leftB = optInt(o, "leftB");
    b.rightB = optInt(o, "rightB");
    return b;
}

} // namespace

CropSource CropSource::fromDetail(const QJsonObject &detail) {
    CropSource s;
    for (const QJsonValue &v : detail.value(QLatin1String("assBoundsTimeline")).toArray()) {
        const QJsonObject o = v.toObject();
        s.timeline.push_back({o.value(QLatin1String("t")).toDouble(), parseBounds(o)});
    }
    const QJsonObject fixed = detail.value(QLatin1String("assBounds")).toObject();
    if (s.timeline.empty() && !fixed.isEmpty()) {
        // 博客只取 assBounds 的基本 6 个字段
        Bounds b = parseBounds(fixed);
        b.leftT = b.rightT = b.leftB = b.rightB = std::nullopt;
        if (b.hasContent())
            s.fixed = b;
    }
    auto add = [&s](const Bounds &b) {
        if (!b.hasTop() && !b.hasBtm())
            return;
        const QSize e = cropExtent(b);
        if (e.width() > 0 && e.height() > 0)
            s.extents.push_back(e);
    };
    for (const BoundsPoint &p : s.timeline)
        add(p.b);
    if (s.fixed)
        add(*s.fixed);
    return s;
}

double CropSource::maxScaleFor(QSize dst) const {
    // 时间轴空区间与没有包围盒时整帧铺满
    const double frame = std::min(dst.width() / 1920.0, dst.height() / 1080.0);
    if (extents.empty())
        return frame;
    // 取 80 分位而不是最大: 个别很短的块 (一个字) 要放大很多, 为它把整首歌的画布都放大太费 CPU, 它略微拉伸即可
    std::vector<double> need;
    need.reserve(extents.size());
    for (const QSize &e : extents)
        need.push_back(std::min(dst.width() / double(e.width()), dst.height() / double(e.height())));
    const size_t k = std::min(need.size() - 1, size_t(double(need.size()) * 0.8));
    std::nth_element(need.begin(), need.begin() + std::ptrdiff_t(k), need.end());
    return std::max(frame, need[k]);
}

std::optional<Bounds> boundsAt(const std::vector<BoundsPoint> &tl, double t) {
    const size_t n = tl.size();
    if (n == 0)
        return std::nullopt;
    if (n == 1 || t <= tl[0].t)
        return tl[0].b.hasContent() ? std::optional(tl[0].b) : std::nullopt;
    if (t >= tl[n - 1].t)
        return tl[n - 1].b.hasContent() ? std::optional(tl[n - 1].b) : std::nullopt;
    size_t lo = 0, hi = n - 1;
    while (lo < hi - 1) {
        const size_t mid = (lo + hi) >> 1;
        if (tl[mid].t <= t)
            lo = mid;
        else
            hi = mid;
    }
    const BoundsPoint &a = tl[lo];
    const BoundsPoint &b = tl[hi];
    if (!a.b.hasContent() && !b.b.hasContent())
        return std::nullopt;
    if (!a.b.hasContent())
        return b.b;
    if (!b.b.hasContent())
        return a.b;
    const double dt = b.t - a.t;
    if (dt <= 0)
        return a.b;
    const double r = (t - a.t) / dt;
    auto lerp = [r](int v1, int v2) { return jsRound(v1 + (v2 - v1) * r); };
    auto lerpOpt = [&](std::optional<int> v1, std::optional<int> v2) -> std::optional<int> {
        if (!v1 || !v2)
            return std::nullopt;
        return lerp(*v1, *v2);
    };
    Bounds out;
    out.topYMin = lerp(a.b.topYMin, b.b.topYMin);
    out.topYMax = lerp(a.b.topYMax, b.b.topYMax);
    out.btmYMin = lerp(a.b.btmYMin, b.b.btmYMin);
    out.btmYMax = lerp(a.b.btmYMax, b.b.btmYMax);
    out.left = lerp(a.b.left, b.b.left);
    out.right = lerp(a.b.right, b.b.right);
    out.leftT = lerpOpt(a.b.leftT, b.b.leftT);
    out.rightT = lerpOpt(a.b.rightT, b.b.rightT);
    out.leftB = lerpOpt(a.b.leftB, b.b.leftB);
    out.rightB = lerpOpt(a.b.rightB, b.b.rightB);
    return out;
}

namespace {

constexpr int kBaseW = 1920;
constexpr int kPadX = 30;
constexpr int kPadY = 10;

// 两块的源矩形 (画布坐标); k 为画布相对 1920x1080 的倍数
struct Blocks {
    QRect top, btm;
};

Blocks blocksOf(const Bounds &b, QSize canvas) {
    const double k = canvas.width() / double(kBaseW);
    auto sc = [k](int v) { return k == 1.0 ? v : int(std::lround(v * k)); };
    const bool hasTop = b.hasTop();
    const bool hasBtm = b.hasBtm();
    const int cw = canvas.width();
    const int ch = canvas.height();
    auto pad = [](int v, int d, int lo, int hi) { return std::max(lo, std::min(hi, v + d)); };
    const bool splitT = b.leftT && b.rightT && *b.rightT > 0;
    const bool splitB = b.leftB && b.rightB && *b.rightB > 0;
    const int px = sc(kPadX);
    const int py = sc(kPadY);
    const int topL = pad(sc(splitT ? *b.leftT : b.left), -px, 0, cw);
    const int topR = pad(sc(splitT ? *b.rightT : b.right), px, 0, cw);
    const int btmL = pad(sc(splitB ? *b.leftB : b.left), -px, 0, cw);
    const int btmR = pad(sc(splitB ? *b.rightB : b.right), px, 0, cw);
    const int topY0 = hasTop ? pad(sc(b.topYMin), -py, 0, ch) : 0;
    const int topY1 = hasTop ? pad(sc(b.topYMax), py, 0, ch) : 0;
    const int btmY0 = hasBtm ? pad(sc(b.btmYMin), -py, 0, ch) : 0;
    const int btmY1 = hasBtm ? pad(sc(b.btmYMax), py, 0, ch) : 0;
    Blocks out;
    if (hasTop)
        out.top = QRect(topL, topY0, topR - topL, topY1 - topY0);
    if (hasBtm)
        out.btm = QRect(btmL, btmY0, btmR - btmL, btmY1 - btmY0);
    return out;
}

} // namespace

QSize cropExtent(const Bounds &b) {
    const Blocks k = blocksOf(b, QSize(1920, 1080));
    return QSize(std::max(k.top.width(), k.btm.width()), k.top.height() + k.btm.height());
}

std::vector<DrawOp> cropLayout(const Bounds &b, QSize canvas, QSize dst) {
    if (!b.hasTop() && !b.hasBtm())
        return {};
    const Blocks k = blocksOf(b, canvas);
    const int topW = k.top.width();
    const int btmW = k.btm.width();
    const int topH = k.top.height();
    const int btmH = k.btm.height();
    const int totalH = topH + btmH;
    if (totalH <= 0)
        return {};
    const double maxW = std::max({topW, btmW, 1});
    // 铺满浮窗的高或宽 (博客这里还有 1.0 的上限: 只缩不放)
    const double scale = std::min(dst.width() / maxW, dst.height() / double(totalH));
    const double offY = (dst.height() - totalH * scale) / 2;
    std::vector<DrawOp> ops;
    if (topH > 0 && topW > 0)
        ops.push_back({k.top, QRectF((dst.width() - topW * scale) / 2, offY, topW * scale, topH * scale)});
    if (btmH > 0 && btmW > 0)
        ops.push_back(
            {k.btm, QRectF((dst.width() - btmW * scale) / 2, offY + topH * scale, btmW * scale, btmH * scale)});
    return ops;
}

std::vector<DrawOp> fitLayout(QSize canvas, QSize dst) {
    const double scale = std::min(dst.width() / double(canvas.width()), dst.height() / double(canvas.height()));
    const double w = canvas.width() * scale;
    const double h = canvas.height() * scale;
    return {{QRect(QPoint(), canvas), QRectF((dst.width() - w) / 2, (dst.height() - h) / 2, w, h)}};
}

std::vector<DrawOp> layoutAt(const CropSource &src, double t, QSize canvas, QSize dst) {
    if (!src.timeline.empty()) {
        const auto b = boundsAt(src.timeline, t);
        return b ? cropLayout(*b, canvas, dst) : fitLayout(canvas, dst);
    }
    if (src.fixed)
        return cropLayout(*src.fixed, canvas, dst);
    return fitLayout(canvas, dst);
}

} // namespace hxdl
