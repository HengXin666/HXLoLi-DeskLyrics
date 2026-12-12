#include "ui/perf_monitor.h"

#include "app/lyrics_session.h"

#include <QDateTime>
#include <QFile>
#include <unistd.h>

namespace hxdl {

namespace {

constexpr int kHistory = 30;

// /proc/self/stat 的 utime + stime (时钟滴答) 与线程数
bool readStat(qint64 *ticks, int *threads) {
    QFile f(QStringLiteral("/proc/self/stat"));
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QByteArray s = f.readAll();
    const int close = s.lastIndexOf(')'); // 进程名里可能有空格
    const QList<QByteArray> v = s.mid(close + 2).split(' ');
    // 字段从 state (第 3 项) 起: utime 第 14, stime 第 15, num_threads 第 20
    if (v.size() < 18)
        return false;
    *ticks = v[11].toLongLong() + v[12].toLongLong();
    *threads = v[17].toInt();
    return true;
}

double readRssMb() {
    QFile f(QStringLiteral("/proc/self/statm"));
    if (!f.open(QIODevice::ReadOnly))
        return 0;
    const QList<QByteArray> v = f.readAll().split(' ');
    return v.size() > 1 ? v[1].toDouble() * double(sysconf(_SC_PAGESIZE)) / (1024.0 * 1024.0) : 0;
}

void push(QVariantList &l, double v) {
    l << v;
    while (l.size() > kHistory)
        l.removeFirst();
}

} // namespace

PerfMonitor::PerfMonitor(const LyricsSession *session, QObject *parent) : QObject(parent), session_(session) {
    timer_.setInterval(1000);
    connect(&timer_, &QTimer::timeout, this, &PerfMonitor::sample);
}

void PerfMonitor::setActive(bool on) {
    if (on == active())
        return;
    if (on) {
        // 进页面时从零开始, 不拿关着期间的累计
        lastTicks_ = -1;
        cpuHistory_.clear();
        frameHistory_.clear();
        sample();
        timer_.start();
    } else {
        timer_.stop();
    }
    emit activeChanged();
}

double PerfMonitor::cpuAvg() const {
    if (cpuHistory_.isEmpty())
        return 0;
    double s = 0;
    for (const QVariant &v : cpuHistory_)
        s += v.toDouble();
    return s / double(cpuHistory_.size());
}

QString PerfMonitor::owner() const {
    return session_->ownerName();
}

void PerfMonitor::sample() {
    qint64 ticks = 0;
    int threads = 0;
    const bool ok = readStat(&ticks, &threads);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const RenderCounters &c = session_->counters();
    if (ok && lastTicks_ >= 0 && now > lastAt_) {
        const double hz = double(sysconf(_SC_CLK_TCK));
        const double sec = double(now - lastAt_) / 1000.0;
        cpu_ = 100.0 * double(ticks - lastTicks_) / hz / sec;
        const quint64 frames = c.frames - lastFrames_;
        fps_ = double(frames) / sec;
        blendMs_ = frames ? (c.blendMs - lastBlend_) / double(frames) : 0;
        composeMs_ = frames ? (c.composeMs - lastCompose_) / double(frames) : 0;
        const quint64 dn = c.driftN - lastDriftN_;
        if (dn)
            driftMs_ = (c.driftAbsMs - lastDrift_) / double(dn);
        push(cpuHistory_, cpu_);
        push(frameHistory_, blendMs_ + composeMs_);
    }
    lastTicks_ = ticks;
    lastAt_ = now;
    lastFrames_ = c.frames;
    lastBlend_ = c.blendMs;
    lastCompose_ = c.composeMs;
    lastDrift_ = c.driftAbsMs;
    lastDriftN_ = c.driftN;
    threads_ = threads;
    rssMb_ = readRssMb();
    canvasScale_ = c.canvasScale;
    outSize_ =
        c.outPx.isEmpty() ? QStringLiteral("-") : QStringLiteral("%1 × %2").arg(c.outPx.width()).arg(c.outPx.height());
    emit sampled();
}

} // namespace hxdl
