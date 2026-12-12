// ~/.config/hx-desk-lyrics/config.json 的读写
#pragma once

#include "output/output_identity.h"
#include "window/overlay_window.h"

#include <optional>

namespace hxdl {

struct PinnedPlacement {
    OutputIdentity output;
    Anchor9 anchor = Anchor9::Bottom;
    int marginX = 0;
    int marginY = 80;
    int width = 1000;
    int height = 140;
};

struct OverlayConfig {
    int version = 1;
    std::optional<PinnedPlacement> pinned;
    bool overlayLayer = false; // 默认 Top 层
    bool locked = true;        // 锁定即点击穿透
    quint16 port = 47821;      // 博客连接的 ws://127.0.0.1:<port>
    int maxFps = 30;           // 动画帧上限
};

QString configPath();
OverlayConfig loadConfig();
// 先写临时文件再 rename
bool saveConfig(const OverlayConfig &cfg);

} // namespace hxdl
