// 播放中三段频带的电平 (低, 中, 高), 给列表的正在播放标记; 暂停时不产生任何事件
#pragma once

#include <QList>
#include <QObject>
#include <atomic>

class QAudioBuffer;
class QAudioBufferOutput;
class QMediaPlayer;

namespace hxdl {

class LevelMeter : public QObject {
    Q_OBJECT
    Q_PROPERTY(QList<qreal> levels READ levels NOTIFY levelsChanged)
    // 只有窗口看得见时才算; 由主窗口写
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
public:
    explicit LevelMeter(QMediaPlayer *mp, QObject *parent = nullptr);

    QList<qreal> levels() const { return levels_; }
    bool enabled() const { return live_; }
    void setEnabled(bool on);

signals:
    void levelsChanged();
    void enabledChanged();

private:
    void clear();
    // 在解码线程里跑, 只碰下面的 Analysis
    void analyze(const QAudioBuffer &buf);

    struct Analysis {
        float lowLp = 0, midLp = 0;
        double sum[3] = {};
        float avgDb[3] = {-120, -120, -120};
        float shown[3] = {};
        int count = 0;
    };

    QAudioBufferOutput *out_;
    QList<qreal> levels_{0, 0, 0};
    std::atomic<bool> live_{true};
    Analysis a_;
};

} // namespace hxdl
