#include "lyrics/render_worker.h"

#include "blend.h"
#include "fontset.h"

#include <QPainter>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <unistd.h>

namespace hxdl {

namespace {

constexpr int kFrameW = 1920;
constexpr int kFrameH = 1080;
// 画布最多放大到 3 倍 (5760x3240); 再大 libass 每帧的像素量太多

double msSince(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

} // namespace

EventIndex EventIndex::build(std::vector<EventSpan> spans) {
    std::sort(spans.begin(), spans.end(), [](const EventSpan &a, const EventSpan &b) { return a.startMs < b.startMs; });
    EventIndex idx;
    qint64 m = std::numeric_limits<qint64>::min();
    for (const EventSpan &s : spans) {
        idx.starts.push_back(s.startMs);
        m = std::max(m, s.endMs);
        idx.maxEnd.push_back(m);
    }
    return idx;
}

bool EventIndex::activeAt(qint64 ms) const {
    const auto it = std::upper_bound(starts.begin(), starts.end(), ms);
    if (it == starts.begin())
        return false;
    return maxEnd[size_t(it - starts.begin()) - 1] > ms;
}

qint64 EventIndex::nextStartAfter(qint64 ms) const {
    const auto it = std::upper_bound(starts.begin(), starts.end(), ms);
    return it == starts.end() ? -1 : *it;
}

RenderWorker::RenderWorker() = default;
RenderWorker::~RenderWorker() = default;

void RenderWorker::unloadTrack() {
    renderer_.reset();
    dirty_.clear();
}

void RenderWorker::loadTrack(const TrackAssets &a, quint64 token) {
    const auto t0 = std::chrono::steady_clock::now();
    renderer_.reset();
    try {
        const FontSet fs = makeFontSet(a.fontsDir.toStdString(), a.workDir.toStdString());
        // \1img 的相对路径按 ASS 所在目录找 (博客把相对路径原样写进 Worker FS); 只有这个线程用相对路径
        if (::chdir(a.assDir.toLocal8Bit().constData()) != 0)
            throw std::runtime_error("chdir " + a.assDir.toStdString());
        renderer_ = std::make_unique<OctopusRenderer>(kFrameW, kFrameH, fs.defaultFont, fs.fontsConf);
        renderer_->createTrack(a.assFile.toStdString());
    } catch (const std::exception &e) {
        renderer_.reset();
        emit trackFailed(token, QString::fromUtf8(e.what()));
        return;
    }
    ASS_Track *tr = renderer_->track();
    if (!tr) {
        renderer_.reset();
        emit trackFailed(token, QStringLiteral("libass could not read ") + a.assFile);
        return;
    }
    std::vector<EventSpan> spans;
    spans.reserve(size_t(tr->n_events));
    for (int i = 0; i < tr->n_events; ++i)
        spans.push_back({tr->events[i].Start, tr->events[i].Start + tr->events[i].Duration});
    crop_ = a.crop;
    canvasScale_ = 1.0;
    scaledFor_ = {};
    canvas_ = QImage(kFrameW, kFrameH, QImage::Format_ARGB32_Premultiplied);
    canvas_.fill(Qt::transparent);
    dirty_.clear();
    lastPx_ = {};
    emit trackLoaded(token, EventIndex::build(std::move(spans)), msSince(t0));
}

void RenderWorker::setMaxCanvasScale(double k) {
    maxScale_ = std::max(1.0, k);
    scaledFor_ = {}; // 下一帧重算倍数
}

void RenderWorker::render(const FrameRequest &req) {
    const auto t0 = std::chrono::steady_clock::now();
    if (!renderer_ || req.devicePx.isEmpty()) {
        emit frameReady(req.seq, QImage(), true, 0, QRectF());
        return;
    }
    // 浮窗变了才重算画布倍数: 取整首歌最需要放大的那一块, 向上取到 0.25 档, 让每块都是从更大的图缩小画出
    if (req.devicePx != scaledFor_) {
        scaledFor_ = req.devicePx;
        const double k = std::clamp(std::ceil(crop_.maxScaleFor(req.devicePx) * 4 - 1e-6) / 4, 1.0, maxScale_);
        if (k != canvasScale_) {
            canvasScale_ = k;
            const QSize c(int(std::lround(kFrameW * k)), int(std::lround(kFrameH * k)));
            renderer_->resizeCanvas(c.width(), c.height());
            canvas_ = QImage(c, QImage::Format_ARGB32_Premultiplied);
            canvas_.fill(Qt::transparent);
            dirty_.clear();
            lastPx_ = {};
            qInfo("[render] canvas x%.2f (%dx%d) for %dx%d", k, c.width(), c.height(), req.devicePx.width(),
                  req.devicePx.height());
        }
    }
    const bool force = req.force || req.devicePx != lastPx_;
    // 与浏览器一样把毫秒换成秒的 double, fork 代码里再 (int)(tm*1000)
    const double tSec = double(req.timeMs) / 1000.0;
    const ClusterFrame &cf = renderer_->renderClusters(tSec, force);
    if (cf.changed == 0 && !force) {
        emit frameReady(req.seq, QImage(), false, msSince(t0), QRectF());
        return;
    }
    lastPx_ = req.devicePx;
    const double blendMs = msSince(t0);

    // 把各簇写回 1920x1080 画布 (非预乘 RGBA -> 预乘, 同 putImageData)
    QPainter cp(&canvas_);
    cp.setCompositionMode(QPainter::CompositionMode_Source);
    for (const QRect &r : dirty_)
        cp.fillRect(r, Qt::transparent);
    dirty_.clear();
    for (const BlendPiece &pc : cf.pieces) {
        const QImage piece(cf.rgba.data() + pc.offset, pc.w, pc.h, pc.w * 4, QImage::Format_RGBA8888);
        cp.drawImage(QPoint(pc.x, pc.y), piece);
        dirty_.push_back(QRect(pc.x, pc.y, pc.w, pc.h));
    }
    cp.end();

    if (cf.pieces.empty()) {
        emit frameReady(req.seq, QImage(), true, msSince(t0), QRectF());
        return;
    }
    QImage out(req.devicePx, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QRectF drawn;
    for (const DrawOp &op : layoutAt(crop_, tSec, canvas_.size(), req.devicePx)) {
        p.drawImage(op.dst, canvas_, op.src);
        drawn = drawn.united(op.dst);
    }
    p.end();
    out.setDevicePixelRatio(req.dpr);
    const double total = msSince(t0);
    blendMs_ += blendMs;
    composeMs_ += total - blendMs;
    emit frameStats(blendMs, total - blendMs, canvasScale_);
    if (++stats_ % 300 == 0)
        qInfo("[render] last %d frames: libass+blend %.2f ms, crop+scale %.2f ms (%zu pieces, out %dx%d)", 300,
              blendMs_ / 300, composeMs_ / 300, cf.pieces.size(), req.devicePx.width(), req.devicePx.height());
    if (stats_ % 300 == 0)
        blendMs_ = composeMs_ = 0;
    emit frameReady(req.seq, out, true, total, drawn);
}

} // namespace hxdl
