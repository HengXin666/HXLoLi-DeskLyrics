#include "sync/playback_clock.h"

#include <algorithm>
#include <cmath>

namespace hxdl {

namespace {
double msBetween(PlaybackClock::Steady::time_point a, PlaybackClock::Steady::time_point b) {
    return std::chrono::duration<double, std::milli>(b - a).count();
}
} // namespace

double PlaybackClock::positionMs(Steady::time_point now) const {
    if (!valid_)
        return 0;
    const double elapsed = msBetween(anchorAt_, now);
    const double run = playing_ ? elapsed * rate_ : 0;
    return anchorMs_ + run + slewMs_ * std::clamp(elapsed / kSlewMs, 0.0, 1.0);
}

PlaybackClock::Correction PlaybackClock::update(const Sample &s, Steady::time_point now, double nowEpochMs) {
    // 同一台机器, 系统时钟差只用来扣掉传输与排队延迟; 时钟跳变导致的负数或离谱值不用
    const double latency = std::clamp(nowEpochMs - s.sentAtEpochMs, 0.0, 1000.0);
    const double sampleNow = s.positionMs + (s.playing ? latency * s.rate : 0);
    const double predicted = positionMs(now);
    const double drift = sampleNow - predicted;
    const bool hard = !valid_ || s.seek || s.playing != playing_ || s.rate != rate_ || std::abs(drift) >= kHardJumpMs;
    if (hard) {
        anchorMs_ = sampleNow;
        slewMs_ = 0;
    } else {
        anchorMs_ = predicted;
        slewMs_ = drift;
    }
    anchorAt_ = now;
    playing_ = s.playing;
    rate_ = s.rate;
    valid_ = true;
    return {drift, hard};
}

} // namespace hxdl
