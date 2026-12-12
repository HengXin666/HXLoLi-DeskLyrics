// 性能页的数据: 只在页面打开时 (active) 每秒取一次 /proc 与渲染计数, 留近 30 秒; 页面关着时不开定时器
#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantList>

namespace hxdl {

class LyricsSession;

class PerfMonitor : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(double cpu READ cpu NOTIFY sampled)       // 本进程, 占单核的百分比
    Q_PROPERTY(double cpuAvg READ cpuAvg NOTIFY sampled) // 近 30 秒平均
    Q_PROPERTY(double rssMb READ rssMb NOTIFY sampled)
    Q_PROPERTY(int threads READ threads NOTIFY sampled)
    Q_PROPERTY(double fps READ fps NOTIFY sampled)             // 合成出新图的帧率
    Q_PROPERTY(double blendMs READ blendMs NOTIFY sampled)     // 每帧 libass + 混合
    Q_PROPERTY(double composeMs READ composeMs NOTIFY sampled) // 每帧裁剪缩放
    Q_PROPERTY(double canvasScale READ canvasScale NOTIFY sampled)
    Q_PROPERTY(QString outSize READ outSize NOTIFY sampled)
    Q_PROPERTY(double driftMs READ driftMs NOTIFY sampled) // 时钟平滑校正的平均 |偏差|
    Q_PROPERTY(QString owner READ owner NOTIFY sampled)
    Q_PROPERTY(QVariantList cpuHistory READ cpuHistory NOTIFY sampled)
    Q_PROPERTY(QVariantList frameHistory READ frameHistory NOTIFY sampled) // 每秒的每帧总耗时 (毫秒)
public:
    explicit PerfMonitor(const LyricsSession *session, QObject *parent = nullptr);

    bool active() const { return timer_.isActive(); }
    void setActive(bool on);
    double cpu() const { return cpu_; }
    double cpuAvg() const;
    double rssMb() const { return rssMb_; }
    int threads() const { return threads_; }
    double fps() const { return fps_; }
    double blendMs() const { return blendMs_; }
    double composeMs() const { return composeMs_; }
    double canvasScale() const { return canvasScale_; }
    QString outSize() const { return outSize_; }
    double driftMs() const { return driftMs_; }
    QString owner() const;
    QVariantList cpuHistory() const { return cpuHistory_; }
    QVariantList frameHistory() const { return frameHistory_; }

signals:
    void activeChanged();
    void sampled();

private:
    void sample();

    const LyricsSession *session_;
    QTimer timer_;
    qint64 lastTicks_ = -1;
    qint64 lastAt_ = 0;
    quint64 lastFrames_ = 0;
    double lastBlend_ = 0, lastCompose_ = 0, lastDrift_ = 0;
    quint64 lastDriftN_ = 0;
    double cpu_ = 0, rssMb_ = 0, fps_ = 0, blendMs_ = 0, composeMs_ = 0, canvasScale_ = 1, driftMs_ = 0;
    int threads_ = 0;
    QString outSize_;
    QVariantList cpuHistory_;
    QVariantList frameHistory_;
};

} // namespace hxdl
