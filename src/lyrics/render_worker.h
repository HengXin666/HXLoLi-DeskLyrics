// 渲染线程: fork libass 按簇合成 1920x1080, 再按博客的裁剪规则缩放到浮层的物理像素缓冲
#pragma once

#include "assets/track_loader.h"

#include <QImage>
#include <QObject>
#include <memory>
#include <vector>

namespace hxdl {

class OctopusRenderer;

struct EventSpan {
    qint64 startMs;
    qint64 endMs;
};

// 按开始时间排好, 附前缀最大结束时间, 用来判断 "此刻有没有字幕" 与 "下一句什么时候开始"
struct EventIndex {
    std::vector<qint64> starts;
    std::vector<qint64> maxEnd; // maxEnd[i] = max(end[0..i])

    static EventIndex build(std::vector<EventSpan> spans);
    bool activeAt(qint64 ms) const;
    // 下一句开始时刻, 没有返回 -1
    qint64 nextStartAfter(qint64 ms) const;
};

struct FrameRequest {
    quint64 seq = 0;
    qint64 timeMs = 0; // 已含偏移, 传给 libass 前按博客换算成秒
    QSize devicePx;
    qreal dpr = 1;
    bool force = false; // 尺寸或曲目变了: libass 报未变化也重新合成
};

class RenderWorker : public QObject {
    Q_OBJECT
public:
    RenderWorker();
    ~RenderWorker() override;

public slots:
    void loadTrack(const hxdl::TrackAssets &assets, quint64 token);
    void unloadTrack();
    void render(const hxdl::FrameRequest &req);
    void setMaxCanvasScale(double k);

signals:
    void trackLoaded(quint64 token, const hxdl::EventIndex &index, double parseMs);
    void trackFailed(quint64 token, const QString &why);
    // image 为空表示没有可画的内容; changed=false 表示与上一帧相同, 不必重绘
    // drawn: 歌词实际画到的范围 (物理像素), 解锁时浮窗把它标出来
    void frameReady(quint64 seq, const QImage &image, bool changed, double renderMs, const QRectF &drawn);
    // 合成了一帧: libass+混合与裁剪缩放的耗时, 当前画布倍数 (性能页用)
    void frameStats(double blendMs, double composeMs, double canvasScale);

private:
    std::unique_ptr<OctopusRenderer> renderer_;
    CropSource crop_;
    double canvasScale_ = 1.0; // 画布相对 1920x1080 的倍数 (浮窗大时放大)
    double maxScale_ = 1.5;    // 倍数上限, 由清晰度设置决定
    QSize scaledFor_;          // canvasScale_ 按这个输出尺寸算的
    QImage canvas_;            // 1920x1080 预乘, 对应博客的 renderCanvas
    std::vector<QRect> dirty_; // 上一帧写过的块, 下一帧先清掉
    QSize lastPx_;
    // 耗时统计: libass+合成 / 裁剪缩放
    int stats_ = 0;
    double blendMs_ = 0;
    double composeMs_ = 0;
};

} // namespace hxdl

Q_DECLARE_METATYPE(hxdl::EventIndex)
Q_DECLARE_METATYPE(hxdl::FrameRequest)
