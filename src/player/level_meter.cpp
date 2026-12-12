#include "player/level_meter.h"

#include <QAudioBuffer>
#include <QAudioBufferOutput>
#include <QMediaPlayer>
#include <algorithm>
#include <cmath>

namespace hxdl {

namespace {
constexpr int kRate = 22050;
// 100 ms 一帧: 列表最多每秒重画 10 次
constexpr int kWindow = kRate / 10;
// 一阶低通的系数: 200 Hz 以下算低频, 2 kHz 以上算高频
const float kLowA = 1.f - std::exp(-2.f * float(M_PI) * 200.f / kRate);
const float kMidA = 1.f - std::exp(-2.f * float(M_PI) * 2000.f / kRate);
// 每段相对自己约 1 s 的平均响度显示, 平均处半高, 上下各 6 dB 到顶到底; 鼓点在低频条上一下一下跳
constexpr float kRangeDb = 12.f;
constexpr float kAvgA = 0.1f;
constexpr float kSilenceDb = -60.f;
// 量化成 12 级, 级数不变就不发信号
constexpr int kSteps = 12;
} // namespace

LevelMeter::LevelMeter(QMediaPlayer *mp, QObject *parent) : QObject(parent) {
    QAudioFormat f;
    f.setSampleFormat(QAudioFormat::Float);
    f.setChannelCount(1);
    f.setSampleRate(kRate);
    out_ = new QAudioBufferOutput(f, this);
    // 直连: 在解码线程算完, 每 100 ms 才排队回主线程一次
    connect(
        out_, &QAudioBufferOutput::audioBufferReceived, out_, [this](const QAudioBuffer &b) { analyze(b); },
        Qt::DirectConnection);
    mp->setAudioBufferOutput(out_);
    // 换歌和暂停时归零, 不留上一刻的高度
    connect(mp, &QMediaPlayer::sourceChanged, this, &LevelMeter::clear);
    connect(mp, &QMediaPlayer::playbackStateChanged, this, &LevelMeter::clear);
}

void LevelMeter::clear() {
    if (levels_ == QList<qreal>{0, 0, 0})
        return;
    levels_ = {0, 0, 0};
    emit levelsChanged();
}

void LevelMeter::setEnabled(bool on) {
    if (on == live_)
        return;
    live_ = on;
    emit enabledChanged();
}

void LevelMeter::analyze(const QAudioBuffer &buf) {
    if (!live_ || buf.format().sampleFormat() != QAudioFormat::Float)
        return;
    const float *s = buf.constData<float>();
    const qsizetype n = buf.sampleCount();
    Analysis &a = a_;
    for (qsizetype i = 0; i < n; ++i) {
        const float x = s[i];
        a.lowLp += kLowA * (x - a.lowLp);
        a.midLp += kMidA * (x - a.midLp);
        const float band[3] = {a.lowLp, a.midLp - a.lowLp, x - a.midLp};
        for (int k = 0; k < 3; ++k)
            a.sum[k] += double(band[k]) * band[k];
        if (++a.count < kWindow)
            continue;
        QList<qreal> next(3);
        for (int k = 0; k < 3; ++k) {
            const float db = 10.f * std::log10(float(a.sum[k] / a.count) + 1e-12f);
            float v = 0.f;
            if (db >= kSilenceDb) {
                a.avgDb[k] = a.avgDb[k] < kSilenceDb ? db : a.avgDb[k] + kAvgA * (db - a.avgDb[k]);
                v = std::clamp(0.5f + (db - a.avgDb[k]) / kRangeDb, 0.f, 1.f);
            }
            // 起得快, 落得慢一半, 不至于一帧一闪
            a.shown[k] = std::max(v, a.shown[k] * 0.5f);
            next[k] = std::round(a.shown[k] * kSteps) / kSteps;
            a.sum[k] = 0;
        }
        a.count = 0;
        QMetaObject::invokeMethod(
            this,
            [this, next] {
                if (next == levels_)
                    return;
                levels_ = next;
                emit levelsChanged();
            },
            Qt::QueuedConnection);
    }
}

} // namespace hxdl
