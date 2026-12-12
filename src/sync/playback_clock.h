// 由页面的时间样本推算当前播放位置: 单调时钟外推, 小偏差平滑收敛, 大偏差或 seek 立即对齐
#pragma once

#include <chrono>
#include <optional>

namespace hxdl {

class PlaybackClock {
public:
    using Steady = std::chrono::steady_clock;

    struct Sample {
        double positionMs = 0;
        bool playing = false;
        double rate = 1;
        double sentAtEpochMs = 0;
        bool seek = false;
    };

    struct Correction {
        double driftMs; // 样本减去推算值; 正数表示浮层慢了
        bool hard;      // 立即对齐 (首个样本, seek, 播放状态变化, 偏差过大)
    };

    // nowEpochMs: 收到样本时的系统时钟, 用来扣掉页面采样到这里的延迟
    Correction update(const Sample &s, Steady::time_point now, double nowEpochMs);
    double positionMs(Steady::time_point now) const;
    bool playing() const { return playing_; }
    double rate() const { return rate_; }
    bool valid() const { return valid_; }
    void reset() {
        valid_ = false;
        playing_ = false;
    }

    static constexpr double kHardJumpMs = 40;
    static constexpr double kSlewMs = 500;

private:
    bool valid_ = false;
    bool playing_ = false;
    double rate_ = 1;
    double anchorMs_ = 0;
    Steady::time_point anchorAt_{};
    double slewMs_ = 0; // 在 kSlewMs 内线性补上的偏差
};

} // namespace hxdl
