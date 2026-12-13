# HXLoLi 桌面歌词浮层 (KDE Wayland) 设计文档

> 状态: 调研 + 设计, 未写任何代码. 2026-12-12 (Asia/Singapore).
> 现名 HXLoLi Studio (命令 `hxloli-studio`, 目录 `~/.config/hxloli-studio`, `~/.cache/hxloli-studio`); 下文是立项时的设计, 保留当时的名字
>
> 拟定项目名 **HXLoLi-DeskLyrics**, 位置 `~/Loli/code/HXLoLis/blog/HXLoLi-DeskLyrics/` (与搬迁后的 `blog/HXLoLi`, `blog/HXLoLi-Music` 同级), 可执行文件 `hx-desk-lyrics`.
> pstack: feature 剧本第 1 步 (trace) + 第 2 步 (architect, 两种形状比较后选一种). 实现交给后续 owner.

---

## 0. 结论 (一句话)

**C++20 + Qt6 (QtGui 原生窗口, 不用 QML) + LayerShellQt 的 overlay 层 + 从 HengXin666/JavascriptSubtitlesOctopus 原样编译的魔改 libass 与 `renderBlend`, 由博客页面通过 `ws://127.0.0.1` 推送 {曲目, 播放时钟}, 守护进程自己下载并缓存 ASS/字体/贴图.** 输出 (显示器) 按 EDID + 连接器名记住, 每次启动用 `LayerShellQt::Window::setScreen()` 直接放回原显示器原坐标, 与鼠标位置无关.

---

## 1. 现场事实 (调研证据)

### 1.1 用户机器

| 项 | 值 | 来源 |
| --- | --- | --- |
| 发行版 | Arch Linux, kernel 7.3.5 | `/etc/os-release` |
| 合成器 | KWin 6.8.3, Plasma 6.8.3 (Wayland, 无 X11 会话) | `pacman -Q` |
| CPU / GPU | i9-13980HX (32 线程) / RTX 4080 Max-Q | `lscpu`, `lspci` |
| 显示器 | `HDMI-A-3` Xiaomi "Mi Monitor", 逻辑几何 1707,0 2259x1271, **缩放 1.7, HDR 开** ; `eDP-1` BOE NE160QDM-NZ5, 0,204 1707x1067, **缩放 1.5** | `kscreen-doctor -o`, `wayland-info` |
| Wayland 全局 | `zwlr_layer_shell_v1` v5, `wp_fractional_scale_manager_v1`, `wp_viewporter`, `xdg_session_manager_v1`, `kde_output_device_registry_v2`, `kde_output_order_v1`, `wl_output` v4 (有 name/description) ; **无 `xx_pip_shell_v1`** | `wayland-info` |
| 已装依赖 | qt6-base/declarative/wayland/websockets 6.12.0, **layer-shell-qt 6.8.3**, libass 0.17.5 (系统版, 不能用, 见 1.3), freetype2 2.15.0, harfbuzz 15.1.0, fribidi 1.0.18, fontconfig 2.18.4, cmake 4.5.1, ninja 1.13.2, gcc 16.2.1, clang 23.1.5, extra-cmake-modules 6.32, kstatusnotifieritem 6.32, knotifications 6.32, kwindowsystem 6.32, mpv/libmpv 0.42, sdl3, glfw, rust 1.100 | `pacman -Q` |
| 未装 | wayland-protocols, plasma-wayland-protocols (只在走 Rust/裸 wayland 方案时才需要) | `pacman -Q` |
| 浏览器 | Chromium 158 与 Firefox 160 都在跑 ; Firefox 有 MPRIS (`org.mpris.MediaPlayer2.firefox.instance_1_95`) 且导出 `xesam:url` 与 `Position` | `busctl --user` |

### 1.2 博客歌词渲染链 (HXLoLi `main`, 97924c9f22)

- `src/components/MusicPlayer/AssLyrics.tsx`:
  - `createJSOInstance` 选项: `renderMode:'wasm-blend'`, `targetFps:24`, `prescaleFactor:0.8`, `prescaleHeightLimit:1080`, `maxRenderHeight:720`, `fonts:[]`, `fallbackFont:'default.woff2'`, `availableFonts:{}`.
  - **预处理模式 (默认开, `hxloli-lyrics-preprocess-ass`) 下渲染画布固定 1920x1080**, 之后 `jso.resize(1920,1080)` 显式给尺寸. 读 `subtitles-octopus.js` 的 `resize()`: 显式宽高时**不经过** `_computeCanvasSize`, 所以 prescale/maxRenderHeight 都不生效, libass `ass_set_frame_size(1920,1080)`. 未调用 `ass_set_storage_size`.
  - 显示画布 = 悬浮窗 CSS 尺寸 (默认 500x350, **没乘 devicePixelRatio**), 每帧 `cropAndDraw`: 按 `assBoundsTimeline` (二分 + 线性插值) 求上下两块的包围盒, 外扩 `BOUNDS_PADDING_X=30`, `BOUNDS_PADDING_Y=10`, `scale = min(dstW/maxContentW, dstH/totalH, 1)` (只缩不放), 两块各自水平居中, 整体垂直居中, `drawImage` 缩放.
  - 时间: rAF 中 `getInterpolatedTime() + globalSubtitleOffset`, 变化 >16ms 或回退 >0.5s 才 `setCurrentTime`. Worker 里 `renderBlend(tm)` 内部 `(int)(tm*1000)` 截断成毫秒.
  - 字体: `detail.assFontMap` + `detail.fonts` 去重, 不带 NotoSansSC 子集时追加 `/static/music/fonts/NotoSansSC-Regular.ttf`. 每个下载完 `writeFile('/fonts/<文件名>')`, 专用字体到齐 `setTrack` 一次, 兜底字体到齐再 `setTrack` 一次. `setTrack` = `createTrack` = `reloadLibrary` 重建 library + renderer.
  - 贴图 `\1img`: `assImageLoader.ts` 把 ASS 里的相对路径原样写进 Worker FS (cwd `/`), 定制 libass 每次合成按路径 `stbi_load`.
- 定制 Worker (`static/music/ass-worker/subtitles-octopus-worker.{js,wasm}`, 2.37 MB wasm): 字符串里 `tarball: 0.17.0`, `FriBidi 1.0.12`, 文件 `ass_rasterizer_c.c` (无 asm). README 第 41 行指向 fork **https://github.com/HengXin666/JavascriptSubtitlesOctopus**.
- 进行中的分支: PR #246 `fix/music-lyrics-refetch` (缩放不重建渲染器, 每首歌词与字体只取一次, 新增 `lyricsPip.ts` 与 `resourceMemo.ts`), PR #247 `feat/music-player-page` (`/music` 页, 特效/朴素两种歌词, `lyricView.ts`, `lyricsDock.ts`). note `2026-12-12-music-lyrics-pip.md` 已写明: Document PiP 不能透明, KDE Wayland 下不置顶 (issue #245, crbug 40688401 / 409717081). 本设计就是 #245 的根治方案.
- 跨标签页: `crossTabSync.ts` Leader 选举 + BroadcastChannel; 只有 Leader 持有 `<audio>`; `getInterpolatedTime` 对 Leader 直接读 `audio.currentTime`.
- Media Session: `musicStore.ts` 设了 `MediaMetadata{title, artist, album=anime.title, artwork}` 与 play/pause/prev/next/seekto, **没有调用 `setPositionState`**, 也没有曲目 id.

### 1.3 关键发现: 必须用 fork 的 libass, 不能用系统 libass

fork 的 `src/SubtitleOctopus.cpp` (https://raw.githubusercontent.com/HengXin666/JavascriptSubtitlesOctopus/master/src/SubtitleOctopus.cpp) 与 `lib/libass` (仓库内**直接收录的目录, 不是 submodule**, `AC_INIT(libass, 0.17.0)`, `LIBASS_VERSION 0x01700000`) 有 VSFilterMod 改动:

- `ASS_Image` 新增 `channel_images[4]`, `inv_transform[2][3]`, `has_inv_transform` (`lib/libass/libass/ass.h` 第 86-94 行);
- 新标签 `\1img..\4img`, `\fsc`, `\fsvp` (2026-03-14 提交 21839a5641 改为垂直偏移), `\moves3`/`\moves4` 贝塞尔移动;
- 合成在 `renderBlend` 里做: float RGBA 缓冲, 逐图层 over 混合, 带贴图的图层按逆变换平铺采样, 最后反预乘输出 **非预乘 RGBA8**, 结果只覆盖所有图层的包围盒 (`dest_x/y/width/height`).
- 构建: `Makefile` 对 libass `--disable-asm --enable-fontconfig`, 所有依赖 (freetype+brotli, harfbuzz `-DHB_NO_MT`, fribidi, fontconfig `--with-default-fonts=/fonts`, expat) 都从 `lib/` 静态编译, `-O3 -flto`.
- 字体: `reloadFonts()` = `ass_set_fonts(renderer, "/fonts/.fallback-default.woff2", NULL, ASS_FONTPROVIDER_FONTCONFIG, "/assets/fonts.conf", 1)`, `fonts.conf` 只有 `<dir>/fonts</dir>` 和三条 sans/mono 别名 (https://raw.githubusercontent.com/HengXin666/JavascriptSubtitlesOctopus/master/assets/fonts.conf). libass 拿到 config 路径时用 `FcConfigCreate()+FcConfigParseAndLoad`, **不加载系统配置** (https://github.com/libass/libass/blob/master/libass/ass_fontconfig.c `ass_fontconfig_add_provider`), 解析失败才回落系统配置. `ass_set_extract_fonts(lib, 1)` 开着 (内嵌字体生效).

系统 libass 0.17.5 不认识上述标签, 排版也已有 0.17.0 之后的改动, 所以 "与博客一样的精度" 只能靠**同一份源码 + 同一组依赖版本 + 同样的编译开关**.

### 1.4 HXLoLi-Music 数据

- `playlist.json` (仓库根): `MusicTrack[]`, 字段 `id, title, artist, audioUrl, assUrl, assFonts[], coverUrl, anime, lyrics[{key,label,assUrl,detailId?,desc?}], audioWebUrl?`, 路径都是 `/static/...` 相对路径.
- `static/info/<id>.json` (24 个): `MusicTrackDetail{fonts?, assFontMap?, assImages?, assImageData?, assImageUses?, assBounds?, assBoundsTimeline?[{t, topYMin.., leftT..}]}`.
- 大 ASS 只有 gzip 版: `static/cdn/gzip/<去掉 static/ 的路径>/info-zip.yaml` + `.gz` (`lyricLoader.ts`).
- 主源 CF: `https://hxloli-music.woa.qzz.io/<rel>?v=<MUSIC_CDN_TAG>`, 备源 jsDelivr `https://cdn.jsdelivr.net/gh/HengXin666/HXLoLi-Music@<tag>/<rel>` (只托管部分文件), 本地开发 `serve.py` 在 `http://localhost:9527`. 当前 tag `HX-20261203174044-MQT4cp` (`data/musicCdnVersion.ts`).
- 本地仓库 `~/Loli/code/HXLoLis/HXLoLi-Music` (或搬迁后 `blog/HXLoLi-Music`) 有原始 `.ass` 和字体, static/music 954 MB, static/cdn 362 MB.
- 示例: `Lia - Bravely You.ass` 是 `PlayResX 1280 / PlayResY 720, ScaledBorderAndShadow yes, YCbCr TV.601`; `華鳥風月` 有 7086 行 `\1img`, ASS 81 MB.

### 1.5 先例: HX-Music (用户自己的 Qt 客户端)

`~/Loli/code/HX-Music/HX-Music-Client`: Qt6/QML, 系统 libass (`ASS_FONTPROVIDER_AUTODETECT`), 悬浮窗是普通 xdg_toplevel + `QWindow::setMask` (`include/utils/WindowMaskUtil.h`), 位置存 `LyricConfig{windowX, windowY, ...}`. 在 Wayland 下 xdg_toplevel 的位置不归客户端管, 这正是 "重启回不到原显示器" 的根因. 可复用: `AssParse.hpp` 的 RAII 封装思路; 不复用: 窗口方案与字体方案.

---

## 2. 选型

### 2.1 浮层机制

| 方案 | 置顶 | 透明 | 点击穿透 | 指定显示器 + 坐标 | 显示器缺席 | 结论 |
| --- | --- | --- | --- | --- | --- | --- |
| **wlr-layer-shell (LayerShellQt)** | `LayerOverlay` 在全屏窗口之上, `LayerTop` 在普通窗口之上 | ARGB 缓冲直接透明 | `Qt::WindowTransparentForInput` → 空 input region | `Window::setScreen(QScreen*)` 绑定输出, `anchors=Top\|Left` + `margins` = 输出内逻辑坐标, 客户端完全决定 | 输出拔掉时合成器 `closed` 层面, LayerShellQt `setCloseOnDismissed(false)` 后自己在别的屏重建 | **选用** |
| xdg_toplevel + KWin 窗口规则 (保持在上, 强制位置/屏幕, 无边框, 不进任务栏) | 规则可强制 | 可 | 可 (同上 input region) | 规则里写全局绝对坐标; 屏幕布局一变坐标就错, 规则要靠 `kwriteconfig6` + `qdbus org.kde.KWin /KWin reconfigure` 写入 | 规则无 "该屏不在就隐藏" 语义 | 备选, 依赖用户全局配置, 脆 |
| KWin 脚本 (`workspace.windowAdded` 后 `frameGeometry=`) | 可 | 可 | 可 | 可, 但要装脚本并按标题匹配 | 自己写 | 只在 layer-shell 不可用时考虑 |
| xx-pip-v1 | overlay 层 | 可 | 可 | **合成器决定位置**, 客户端不能指定 | — | 不适用; 且 6.8 需 `KWIN_WAYLAND_SUPPORT_XX_PIP_V1=1`, 6.9 (2027-02) 才默认开 (https://linuxiac.com/kde-plasma-6-9-to-improve-wayland-pip-and-multi-monitor-support/, https://blog.broulik.de/2025/06/pimp-your-clock) |
| X11/XWayland (`_NET_WM_STATE_ABOVE` + 坐标) | 可 | 可 | XShape | XWayland 坐标在多缩放 (1.7/1.5) 下会被缩放, 且 Plasma 6.8 已无 X11 会话 | — | 只作最后兜底, 不实现 |

依据:
- 协议: https://wayland.app/protocols/wlr-layer-shell-unstable-v1 (layer, anchor, margin, exclusive_zone, keyboard_interactivity, `closed` 事件).
- LayerShellQt 6.8.3 头文件 `/usr/include/LayerShellQt/window.h`: `setScreen(QScreen*)` (第 132 行, 会把 `wantsToBeOnActiveScreen` 置 false), `setWantsToBeOnActiveScreen`, `setLayer`, `setKeyboardInteractivity(KeyboardInteractivityNone)`, `setAnchors`, `setMargins`, `setExclusiveZone`, `setScope`, `setCloseOnDismissed`, `setActivateOnShow`. 源码 https://invent.kde.org/plasma/layer-shell-qt.
- QtWayland 输入区: `QWaylandWindow::updateInputRegion()` 在有 `Qt::WindowTransparentForInput` 时提交空 region, 否则用 `QWindow::setMask` 的区域 (https://github.com/qt/qtwayland/blob/6.8/src/client/qwaylandwindow.cpp#L468-L492). 解锁编辑时用 mask 只开一条拖拽把手.

### 2.2 渲染

| 形状 | 精度 | 成本 |
| --- | --- | --- |
| A. **原生编译 fork 的 libass + 依赖 + `renderBlend`** (同源码, `--disable-asm`, `-ffp-contract=off`, 不开 `-ffast-math`) | 与 wasm 同算法同依赖版本; 整数光栅一致, float 混合在 IEEE single 下逐元素一致 (自动向量化不改变逐像素运算顺序) | 一次性 CMake 超级构建 |
| B. 系统 libass 0.17.5 | 不支持 `\1img/\fsvp/\moves3`, 排版差异 | 无 |
| C. 守护进程内嵌 wasm 运行时 (wasmtime) 直接跑 `subtitles-octopus-worker.wasm` | 比特级一致 | wasm 依赖 emscripten JS 胶水 (FS, Browser), 改造量大, CPU 比原生慢 1.5-3 倍 |

选 **A**; C 留作 "A 的比对结果有不可解释的差异" 时的退路.

### 2.3 同步

| 方案 | 延迟/漂移 | 稳健性 | CPU | 结论 |
| --- | --- | --- | --- | --- |
| **(a) 博客页面 → 本机守护进程 WebSocket** | 回环 <1 ms; 页面带 `Date.now()` 采样时刻, 守护进程按同一时钟换算, 抖动只剩页面主线程延迟 (通常 <5 ms); 每秒心跳纠漂 | 掌握曲目 id / 歌词 key / 偏移量全部真值 | 心跳 1 Hz, 可忽略 | **主路径** |
| (b) MPRIS (Chromium `SystemMediaControlsLinux`, Firefox) | Position 不发 PropertiesChanged (规范: https://specifications.freedesktop.org/mpris/latest/Player_Interface.html#Property:Position), 只能轮询或靠 Seeked; 博客没调 `setPositionState`, Chromium 的 Position 来自媒体元素; Firefox 本机读到 `x 48000000` (整秒, 精度存疑) | 无曲目 id, 只能靠标题匹配或把 key 塞进 album; 不知道歌词版本与用户偏移 | 轮询 10-20 Hz 才够卡拉 OK, 浪费 | 只做 "页面没连上时的暂停/继续兜底" (可选) |
| (c) 守护进程自己放音 (libmpv 0.42 已装, 数据从 HXLoLi-Music) | 0 漂移 (mpv `time-pos`) | 不依赖浏览器 | mpv 音频 ~0.5% | M5 可选 "独立模式", 与 (a) 共用 `PlaybackSource` 接口 |

Chrome 147+ 对公网 https 页面连 `ws://127.0.0.1` 会弹一次 "loopback-network" 权限 (https://chromestatus.com/feature/5197681148428288, https://developer.chrome.com/docs/modern-web-guidance/guides/security/local-network-access), 允许后对该站点长期有效; 回环地址免 mixed-content 拦截. Firefox 无此限制.

### 2.4 语言与栈

| | C++20 + Qt6 + LayerShellQt + fork libass | Rust + smithay-client-toolkit + libass FFI |
| --- | --- | --- |
| 依赖现状 | 全部已装 (qt6 6.12, layer-shell-qt 6.8.3, cmake/ninja/gcc 16) | rust 1.100 已装; 需 wayland-protocols, 自写 fractional-scale/viewporter/shm 双缓冲 |
| fork 的 `renderBlend` | **原样编译** (C++), 与 wasm 同源 | 要么 FFI 调 C++ 要么移植 (移植即失去同源保证) |
| 托盘/通知 | KStatusNotifierItem 6.32 | ksni crate |
| 用户熟悉度 | 主力语言; HX-Music 已是 Qt C++; HXLibs 有协程 WebSocket 服务端 + 反射 JSON | 次要 |
| 多显示器/缩放 | QScreen + Qt 的 wp_fractional_scale 支持现成 | 手写 |

选 **C++20 + Qt6**. 网络与 JSON 两种做法 (开放问题 Q3): Qt 自带 `QWebSocketServer` + `QNetworkAccessManager` (单事件循环, 最省事), 或 HXLibs (io_uring 协程 WS + 反射 JSON, 独立线程, 吃自家狗粮). 默认 Qt, 用 `Bridge` 接口隔开, 换实现不动其余模块.

---

## 3. 架构

```
┌──────────────── 浏览器 (Chromium / Firefox) ────────────────┐
│ HXLoLi 博客 (任意标签页, 仅 Leader 发送)                      │
│  musicStore ──► desktopLyricsBridge.ts (新增, 用户开关控制)    │
│        hello / track / clock / bye  ▲ command / status       │
└──────────────────────────┬──────────┴─────────────────────────┘
                           │ ws://127.0.0.1:47391/v1  (JSON)
┌──────────────────────────▼─────────────────────────────────────┐
│ hx-desk-lyrics (常驻, systemd --user 或 XDG autostart)          │
│                                                                 │
│  Bridge(WS server) ─► SessionStore ─► PlaybackClock             │
│        │                 │ track 变化                            │
│        │                 ▼                                       │
│        │           AssetResolver ── 本地仓库 / serve.py / CF / jsDelivr
│        │                 │  ▼ 写                                  │
│        │           Cache (~/.cache/hx-desk-lyrics)               │
│        │                 ▼                                       │
│        │           TrackRuntime (工作线程: 解析 ASS, 建字体集)     │
│        │                 ▼                                       │
│        │           FrameScheduler ──► AssEngine(fork libass +    │
│        │             (事件边界/动画帧)      renderBlend, 1920x1080)│
│        │                                   ▼ RGBA 包围盒         │
│        │                             Compositor(crop+scale,     │
│        │                               与 cropAndDraw 同算法)    │
│        │                                   ▼ ARGB32 预乘, 脏区    │
│        │                             OverlayWindow (QWindow +    │
│        │                               QBackingStore + LayerShellQt)
│        │                                   ▲                      │
│  Tray(KStatusNotifierItem) ─► Controller ─┤ PlacementStore       │
│                                            │ (输出身份 + 坐标)     │
└────────────────────────────────────────────┴─────────────────────┘
```

模块与归属 (每份状态一个所有者):

| 模块 | 拥有的状态 | 不知道的事 |
| --- | --- | --- |
| `Bridge` | WS 连接, 协议版本, 哪个连接是当前 Leader | 渲染, 窗口 |
| `SessionStore` | 当前 `TrackRef`, `ClockSample`, 连接状态 | 下载细节 |
| `PlaybackClock` | `now()` 推算, 纠漂 | 曲目 |
| `AssetResolver` + `Cache` | 源优先级, 文件落盘, LRU | ASS 语义 |
| `TrackRuntime` | 已解析的 `ASS_Track`, 字体集目录, 贴图根目录, `EventIndex`, `BoundsTimeline` | 屏幕 |
| `AssEngine` | `ASS_Library/ASS_Renderer` (fork), blend 缓冲 | 时间来源 |
| `FrameScheduler` | 下一次唤醒时间 | 像素 |
| `Compositor` | 显示缓冲, 上一帧脏区 | libass |
| `OverlayWindow` | layer surface, 输入区, 缩放 | 歌词 |
| `PlacementStore` | 配置文件里的输出身份与坐标 | 播放 |
| `Controller` | 状态机 (第 5 节) | 协议细节 |

---

## 4. 数据形状 (C++ 类型草图)

```cpp
// ---- 协议 (与 TS 侧一一对应, JSON 字段名同名) ----
namespace hxdl::proto {
inline constexpr int kVersion = 1;

struct Hello {                 // page -> daemon
    int proto;                 // = 1
    std::string client;        // "hxloli-web"
    std::string tabId;
    bool isLeader;
    std::string origin;        // location.origin, 仅日志
    std::string musicCdnTag;   // MUSIC_CDN_TAG
};
struct TrackMsg {              // page -> daemon, 曲目或歌词版本变化时
    std::string trackId;       // MusicTrack.id
    std::string lyricKey;      // MusicLyric.key
    std::string detailId;      // lyric.detailId ?? trackId
    std::string assPath;       // lyric.assRelativePath, "/static/music/..."
    std::string title, artist;
    double durationS;
    bool preprocessAss;        // 页面当前裁剪开关, 默认 true
};
struct ClockMsg {              // page -> daemon, 播放/暂停/seek/换曲立即发, 播放中 1 Hz
    uint64_t seq;
    double posS;               // Leader: audio.currentTime
    bool playing;
    double rate;               // audio.playbackRate
    double offsetS;            // globalSubtitleOffset
    double sampledAtEpochMs;   // Date.now() 采样时刻
};
struct Bye { std::string reason; };

struct Command {               // daemon -> page (托盘控制, M4)
    enum class Action { Play, Pause, Toggle, Next, Prev, Seek } action;
    std::optional<double> timeS;
};
struct Status {                // daemon -> page
    std::string state;         // 状态机名, 见第 5 节
    std::string output;        // 当前输出连接器名
    bool locked;
};
} // namespace hxdl::proto

// ---- 运行时 ----
struct TrackRef {              // 一份歌词的身份
    std::string trackId, lyricKey, detailId, assPath, cdnTag;
    friend bool operator==(const TrackRef&, const TrackRef&) = default;
};

struct ClockAnchor {
    double posS;                       // 已含 offsetS
    std::chrono::steady_clock::time_point at;
    bool playing;
    double rate;
};

struct BoundsPoint { double t; int topYMin, topYMax, btmYMin, btmYMax, left, right;
                     std::optional<int> leftT, rightT, leftB, rightB; };
using BoundsTimeline = std::vector<BoundsPoint>;   // 与 MusicTrackDetail.assBoundsTimeline 同形

struct EventSpan { int64_t startMs, endMs; bool animated; }; // animated 用 fork 的 _is_event_animated 判定
struct EventIndex { std::vector<EventSpan> byStart; /* + 区间树或按 end 排序副本 */ };

struct BlendFrame {            // renderBlend 输出, 非预乘 RGBA8, 坐标在 1920x1080 帧内
    int x, y, w, h;
    std::span<const uint8_t> rgba;
    int changed;               // 0/1/2, 同 ass_render_frame detect_change
};

// ---- 放置 ----
struct OutputIdentity {
    std::string connector;     // "HDMI-A-3" (QScreen::name())
    std::string edidHash;      // sha256(/sys/class/drm/card*-<connector>/edid 的 8..17 字节: 厂商/产品/序列/日期)
    std::string make, model;   // wl_output make/model, model 去掉 KWin 加的 "<connector>-" 前缀
};
enum class Anchor9 { TL, T, TR, L, C, R, BL, B, BR };   // 用户拖到哪个角就记哪个角
struct Placement {
    OutputIdentity output;
    Anchor9 anchor;            // 决定 layer-shell anchors 与边距方向
    QPoint marginLogical;      // 输出逻辑坐标下距锚边的距离
    QSizeF relMargin;          // margin / 输出逻辑尺寸, 输出分辨率变化时用
    QSize sizeLogical;         // 浮层逻辑尺寸, 默认 500x350 (同博客 DEFAULT_SIZE)
    enum class Layer { Top, Overlay } layer = Layer::Overlay;
    enum class Absent { Hide, Primary, ActiveScreen } whenAbsent = Absent::Hide;
};
struct OverlayConfig {         // ~/.config/hx-desk-lyrics/config.json
    int version = 1;
    std::optional<Placement> pinned;
    bool locked = true;        // true = 点击穿透
    double extraOffsetS = 0;   // 本地再加的偏移
    int maxFps = 30;           // 动画帧上限
    enum class Quality { Reference, Sharp } quality = Quality::Reference;
    std::vector<std::string> localMusicRoots = {
        "~/Loli/code/HXLoLis/blog/HXLoLi-Music", "~/Loli/code/HXLoLis/HXLoLi-Music" };
    uint16_t port = 47391;
};
```

---

## 5. 状态机

两个正交区域, 加一个放置子状态; 用 `std::variant` 表达, 不用散落的 bool.

**播放区 `Playback`**

| 状态 | 进入条件 | 退出 |
| --- | --- | --- |
| `Idle` | 启动; 无连接或 `Bye`; Leader 断开 10 s | 收到 `TrackMsg` → `Loading` |
| `Loading{TrackRef, progress}` | 新 `TrackRef` | 资源齐 + 解析完 → `Ready`; 失败 → `Error`; 又来新 `TrackRef` → 取消并重新 `Loading` |
| `Playing` | `Ready` 且 `clock.playing` | `ClockMsg.playing=false` → `Paused`; 新曲 → `Loading` |
| `Paused` | `Ready` 且 `!playing` | 反之 → `Playing` |
| `Error{why, retryAt}` | 下载/解析失败 | 指数退避重试 → `Loading`; 新曲 → `Loading` |

字体渐进: `Loading` 不等兜底字体, 与博客一样先用 `default.woff2` 进入 `Ready`, 专用字体到齐重建一次 track, 兜底字体到齐再一次 (稳态与博客相同).

**呈现区 `Presentation`**

| 状态 | 含义 | 输入区 | 进入 |
| --- | --- | --- | --- |
| `Hidden` | 不映射 surface, 0 唤醒 | — | 托盘 "隐藏"; `Idle` 超过 N 秒 (可配, 默认 3 s); 放置子状态 `Parked` |
| `Shown.Editing` | 解锁: 显示细边框与把手, 可拖动/缩放/换屏 | mask = 整窗 | 托盘 "解锁" 或快捷键 |
| `Shown.Pinned` | 锁定: 纯歌词, **点击穿透** | 空 (`WindowTransparentForInput`) | "锁定" (同时把 `Placement` 写盘) |

`Shown` 时若 `Playback` 是 `Idle`/`Error`, 画面清空但 surface 保留 (避免反复建层面).

**放置子状态 `Placement`**: `OnPreferred` (首选输出在) / `OnFallback` (首选缺席且 `whenAbsent=Primary|ActiveScreen`) / `Parked` (首选缺席且 `whenAbsent=Hide`). `QGuiApplication::screenAdded/screenRemoved` 与 layer surface 的 `closed` 驱动.

---

## 6. 输出持久化算法

目标: 钉住一次后, 无论鼠标在哪, 每次启动都回到同一块屏同一位置.

1. **记录** (进入 `Pinned` 时): 取当前 `QScreen* s`, 写 `OutputIdentity{s->name(), edidHash(s->name()), s->manufacturer(), stripConnector(s->model())}`; 按浮层中心落在哪个九宫格选 `Anchor9`, 存到锚边的逻辑距离与相对比例, 存逻辑尺寸.
   `edidHash`: 读 `/sys/class/drm/card*-<connector>/edid` (只读, 普通用户可读), 取 base block 8..17 字节 (厂商 ID, 产品码, 32 位序列, 周/年) 做 sha256. 同型号两块屏靠序列区分; 序列为 0 的面板再拼 connector 做区分.
2. **匹配** (启动, 以及每次 `screenAdded/Removed`): 对每个 `QScreen` 打分, 取最高且 ≥ 阈值者:
   - edidHash 相同且 connector 相同: 100
   - edidHash 相同 (换了接口, 如 HDMI-A-3 → HDMI-A-1): 90
   - make+model 相同且该型号只有一块: 70
   - connector 相同但 EDID 不同 (换了显示器): 40 (低于阈值 60, 不认)
3. **放置**: 命中 → `LayerShellQt::Window::get(w)->setScreen(s)`, `setAnchors(由 Anchor9 推出)`, `setMargins(...)`, `setExclusiveZone(-1)` (不被面板挤动, 边距从输出边缘算), `setLayer(Overlay|Top)`, `setKeyboardInteractivity(None)`, `setActivateOnShow(false)`, `setScope("hx-desk-lyrics")`, `setCloseOnDismissed(false)`, 然后 `show()`. 层面绑定输出是**客户端在创建时指定**的, 合成器不参考指针位置.
   边距换算: 新输出逻辑尺寸与记录时不同 → 用 `relMargin` 乘新尺寸, 再夹到 `[0, outW - w]`.
4. **缺席**: 无命中 → 按 `whenAbsent`: `Hide` 进 `Parked` (默认, 不乱跳); `Primary` 用 `kde_output_order_v1` 的第一块 (Qt 里即 `QGuiApplication::primaryScreen()`) 并标 `OnFallback`; `ActiveScreen` 用 `setWantsToBeOnActiveScreen(true)`. 期间**不改写**已存的 `Placement`.
5. **回归**: `screenAdded` 后重新匹配, 首选回来就销毁当前层面在首选上重建 (layer-shell 不能换输出, 必须重建 surface), 回到 `OnPreferred`.
6. **拖动** (`Editing`): 指针事件里改 margins 实时提交; 跨屏: 指针离开当前输出且进入另一块时 (或托盘 "移到 → <屏名>") 在目标屏重建层面. 结束拖动只在 "锁定" 时落盘.
7. **原子写**: 配置写 `config.json.tmp` + `rename`.

---

## 7. 渲染与 "与博客一致" 的定义

管线 (Reference 质量, 默认):

1. `AssEngine` 帧尺寸固定 1920x1080 (与博客预处理模式一致), `ass_render_frame(now_ms=(int64)(t*1000))`, `changed==0` 直接返回, 不混合不提交.
2. `renderBlend` **原样编译** (仅把 `emscripten_get_now` 换成 `clock_gettime`, 把 `vsfmod_image_load` 的相对路径拼到本曲贴图根目录), 输出非预乘 RGBA 包围盒. ← **M2 比对点, 目标逐字节相等.**
3. `Compositor` 复刻 `cropAndDraw`: 同一 `interpolateBoundsAtTime`, 同样外扩 30/10, `scale=min(dstW/maxW, dstH/totalH, 1)`, 两块水平居中整体垂直居中. 目标尺寸用**物理像素** (逻辑尺寸 × 输出缩放 1.7/1.5), 比博客清楚 (博客显示画布没乘 DPR, 由浏览器再放大). 缩放用 Qt `SmoothTransformation` 只处理脏区. 这一步与 Chrome `drawImage` 的滤波不保证逐字节相同, 比对用 SSIM/最大误差报告.
4. 转预乘 ARGB32 写 `QBackingStore`, `flush(脏区 = 上一帧包围盒 ∪ 本帧包围盒)` → `wl_surface.damage_buffer` 只报这块.

Sharp 质量 (可选, 开放问题 Q1): 让 libass 直接按目标物理尺寸出图 (frame size 按 scale 量化到 1/32 档并加滞回, 避免缩放每帧变动导致 libass 缓存失效), 免掉缩放步骤, 更锐利更省 CPU, 但不再与博客 1920x1080 中间结果逐字节可比.

字体与贴图一致性:
- 每首歌生成一个字体集目录 `fontsets/<trackId>.<lyricKey>/`, 里面是指向缓存文件的符号链接: 本曲 `assFontMap` 值 + `fonts` 去重 + (无子集时) NotoSansSC + `.fallback-default.woff2` (取自博客 `static/music/ass-worker/default.woff2`). 再生成只含 `<dir>该目录</dir>` 与 fork 那三条别名的 `fonts.conf`, `ass_set_fonts(r, <fallback 路径>, NULL, ASS_FONTPROVIDER_FONTCONFIG, <fonts.conf>, 1)`. **启动自检**: 用 `FcConfigParseAndLoad` 先解析一遍, 失败直接报错, 防止 libass 静默回落到系统字体.
- fontconfig/freetype/harfbuzz/fribidi/brotli/expat 全部用 fork `lib/` 下的同一提交静态编译, 不链接系统库; libass `--disable-asm`. 编译 `-O2 -fno-fast-math -ffp-contract=off`.
- `ass_set_extract_fonts(lib, 1)`.

---

## 8. 同步协议

- 端点 `ws://127.0.0.1:47391/v1` (只监听回环; 检查 `Origin` 头白名单: `https://km.woa.qzz.io`, `https://hengxin666.github.io`, `http://localhost:*`; 不认识的 Origin 拒绝).
- 页面侧新增 `src/utils/music/desktopLyricsBridge.ts` (提案, 本次不写): 只有用户在播放器里打开 "桌面歌词" 才连接 (避免 Chrome 权限弹窗打扰不用的人); 只有 Leader 标签页发 `clock`; 断线指数退避 (1, 2, 4 ... 30 s); 订阅 `musicStore` 的 trackIndex/lyricChoice/isPlaying/seek 与 `globalSubtitleOffset`.
- 消息时序: 连接 → `hello` → `track` → `clock`; 之后 `clock` 在 play/pause/seek/ratechange/换曲时立即发, 播放中每 1 s 一次.
- 守护进程推算: `now = anchor.posS + (playing ? (steady_now - anchor.at) * rate : 0)`, 其中 `anchor.at = steady_now_at_receive - (system_now_at_receive - sampledAtEpochMs)` (同一台机器, 两种时钟差只用来扣掉传输与排队延迟).
- 纠漂: 新样本与推算差 |Δ| < 40 ms 时在 500 ms 内线性收敛 (不跳帧); |Δ| ≥ 40 ms 或 `seq` 标志 seek → 立即跳.
- 页面没连上时: `Idle` → `Hidden`. 可选: 读 MPRIS `PlaybackStatus` 只做暂停/继续兜底.
- 守护进程 → 页面 `command` 走博客现有 `executeCommand`/COMMAND 路径 (页面收到后 `useMusicStore.getState().toggle()` 等), 与 Media Session 的处理器同一入口.

---

## 9. 缓存布局

```
~/.config/hx-desk-lyrics/config.json          OverlayConfig (原子写)
~/.cache/hx-desk-lyrics/
  files/<relPath>                              按 HXLoLi-Music 相对路径镜像: static/music/..ass, static/info/<id>.json,
                                               static/music/fonts/*, static/cdn/subset/*, 贴图, playlist.json
  files.index.json                             {relPath: {size, etag, lastModified, cdnTagSeen, lastUsedAt, source}}
  gz/<relPath>.gz -> 解压后写 files/<relPath>   大 ASS 的 gzip 中转, 解压完删除
  fontsets/<trackId>.<lyricKey>/               符号链接 + fonts.conf (可随时重建)
  parsed/<sha256(ass)>.events.bin              EventIndex 预计算 (可选, 華鳥風月这类大 ASS 才有意义)
```

- 源优先级: (1) 本地仓库 `localMusicRoots` 中存在该文件 → 直接读, 不复制 (只记 index); (2) `serve.py` `http://localhost:9527` (HEAD 500 ms 探测); (3) CF `https://hxloli-music.woa.qzz.io/<rel>?v=<tag>`, 大 ASS 先查 `static/cdn/gzip/.../info-zip.yaml`; (4) CF 5xx/超时 10 s → jsDelivr `@<tag>`.
- tag 变化不清缓存: 对 `files/` 里已有文件发条件请求 (`If-None-Match`), 304 就沿用. LRU 上限 2 GB.
- 博客的 Cache Storage 无法共享 (浏览器私有), 所以守护进程有自己一份; 首次每首歌多下一次, 之后零网络.

---

## 10. 计时与 CPU 预算

调度 (`FrameScheduler`):
- `EventIndex`: 解析后扫一遍事件, 用 fork 的 `_is_event_animated` 规则标记 (`\k*`, `\t(`, `\move(`, `\fad(`, Effect 字段), 再加 fork 扩展 `\moves3/\moves4`.
- 时刻 t: 活动事件中有 `animated` → 下一次唤醒 `t + 1/maxFps` (默认 30, 可设 24 与博客 worker 的 `targetFps` 一致, 或 60); 否则唤醒在 `min(下一个事件开始, 活动事件最早结束)`. 用 `QTimer` `Qt::PreciseTimer` 单次定时器, 不用固定 tick.
- 每次唤醒先 `ass_render_frame` 拿 `changed`, 为 0 就不混合不提交.
- `Paused`/`Hidden`/`Idle`: 零唤醒 (只剩 WS 心跳 1 Hz 的 socket 可读事件).
- 输出缩放变化 (`devicePixelRatio` 变化) 才重建显示缓冲.

估算 (i9-13980HX 单核, 未实测, M2 测量后改写本表):

| 场景 | 每帧 | 帧率 | 单核占用 | 整机 32 线程占比 |
| --- | --- | --- | --- | --- |
| 暂停 / 隐藏 / 无曲 | 0 | 0 | ~0% | ~0% |
| 静态行 (只在边界换行) | 2-5 ms | 每行 1-2 次 | <0.1% | ~0% |
| 普通卡拉 OK (`\kf`, 2 行, 包围盒约 1400x220) | render 0.5-2 ms + blend 1-2 ms + 缩放/转换 0.3-0.8 ms | 30 | 6-15% | 0.2-0.5% |
| 重特效 (華鳥風月, 大量 `\1img` 粒子) | 5-20 ms | 30 | 15-60% | 0.5-2% |

降压手段 (按代价排序): `maxFps` 24; Sharp 质量 (libass 直接出小图, 像素数约降到 1/4-1/9); 只在 `\kf` 扫光的音节区间开动画帧 (解析 karaoke 时间细化 `animated`); blend 循环开 `-O3` 自动向量化 (不改语义); 换 QRhi/OpenGL 上传纹理由 GPU 缩放 (最后手段).
验收门槛 (M2/M3): 普通卡拉 OK 曲目 60 s 平均单核 ≤10%, 暂停 ≤0.1%, 用 `/proc/<pid>/stat` 的 utime+stime 差值计算.

---

## 11. 风险

| 风险 | 影响 | 对策 |
| --- | --- | --- |
| fork 的 libass 与 emscripten 构建存在平台差异 (`size_t`/`long` 宽度, `FT_Fixed`, float 收缩) | M2 不能逐字节一致 | `-ffp-contract=off`, 无 fast-math; 若仍不一致, 二分到具体图层 (`ass_render_frame` 的单图层 bitmap 先比, 再比 blend); 最后退路是方案 C (wasmtime 跑 wasm) |
| deployed wasm 不是 fork master 的产物 (fork 最后提交 2026-03-14, 博客 worker 文件日期 6 月 13 日) | 编错了源码 | M2 第一步: 在 fork 里用 Docker 重新 `make` 得到 wasm, 与博客 `subtitles-octopus-worker.wasm` 比 sha256; 不同就找对应提交, 请用户确认 |
| fontconfig 配置解析失败静默回落系统字体 | 字形不同 | 启动自检 (第 7 节) |
| 大 ASS (81 MB) 解析耗时与内存 | 换曲卡顿, 数百 MB 常驻 | 工作线程解析; 换曲时旧 track 延后释放; `ass_set_cache_limits` |
| Chrome 本机回环权限弹窗被点了 "阻止" | 永远连不上 | 页面开关旁显示权限状态 (`navigator.permissions.query({name:'loopback-network'})`), 指引重置 |
| layer-shell 在 overlay 层会盖住全屏游戏/视频 | 打扰 | 托盘切换 `Top`/`Overlay`, 默认 `Overlay` 还是 `Top` 待定 (Q4) |
| HDMI-A-3 开着 HDR | 透明区域与颜色在 HDR 下由 KWin 映射 sRGB → 650 nit SDR, 与 Chrome 一样走 sRGB, 观感应一致 | M1 目测; 必要时用 `wp_color_manager_v1` 显式声明 sRGB (Qt 默认即 sRGB) |
| 拖动时频繁改 margins | 闪动 | 拖动中只改 margins 不重绘内容; 合成器按帧应用 |
| 博客侧改动需走 HXLoLi 的 Agent Notes 双链与 PR 流程, 且 AGENTS.md 禁止代理启动博客 | M3 验证需要用户启动博客或用线上站 | M3 用生产站 + 本地守护进程验证; 页面改动单独 PR, 配 note |
| 两个仓库目录正在被搬到 `HXLoLis/blog/` | 路径失效 | `localMusicRoots` 同时列新旧两个路径; 实现时再核对 |
| 许可证 | fork 与各依赖的许可证本次未逐一核对 (上游 libass 为 ISC); HX-Music 是 GPL | M2 前核对 fork 的 LICENSE 与 `Makefile_licence` 产物; 本项目不拷 HX-Music 代码, 只借思路 |

---

## 12. 分阶段计划 (每步可验证)

前置 (blocking): 在 fork 里复现 wasm 构建并与博客的 wasm 比 sha256 (见风险 2). 这一步决定编哪份源码.

**M1 浮层壳: 透明, 点击穿透, 钉在指定输出, 重启后回原位**
- 内容: CMake 工程, `OverlayWindow` (QWindow + QBackingStore + LayerShellQt), `PlacementStore`, 托盘最小版 (锁定/解锁/移到屏/退出), 画一个测试图案 (半透明色块 + 文字 "HXLoLi").
- 验证:
  1. `hx-desk-lyrics --demo` 后, 在 HDMI-A-3 上把浮层拖到右下, 锁定, 退出;
  2. 把鼠标移到 eDP-1, 再启动 → 浮层出现在 HDMI-A-3 右下原坐标 (截图 `spectacle -b -n -f` 比对坐标, 误差 0 逻辑像素);
  3. 锁定态下点击浮层覆盖区域, 下层窗口收到点击 (用 `kdotool`/手点 + 下层编辑器输入验证);
  4. 关掉 HDMI-A-3 (`kscreen-doctor output.HDMI-A-3.disable`) → 浮层隐藏 (`whenAbsent=Hide`), 重新启用 → 自动回到原位;
  5. 空闲 CPU: 60 s 内 utime+stime 增量 ≈ 0.
- 证据: 前后截图, `config.json` 内容, `/proc` CPU 数.

**M2 渲染一致性: 单曲固定时刻与博客逐字节比对**
- 内容: 超级构建 fork 的依赖与 libass, `AssEngine` + `renderBlend` 原样移植, `TrackRuntime` (本地仓库源), CLI `hx-desk-lyrics render --track <id> --lyric <key> --time <s> --out frame.png --raw blend.rgba`.
- 对照: headless Chromium 打开一个最小测试页 (静态服务器提供博客 `static/music/ass-worker/*` 与 HXLoLi-Music 文件; 不是博客程序本身), 用与 `AssLyrics.tsx` 相同的选项与字体写入顺序, 等到兜底字体 `setTrack` 完成后 `setCurrentTime(T)`, 截获 worker `renderCanvas` 消息里的原始 RGBA (在进 canvas 之前, 避免 canvas 预乘往返丢精度).
- 验证: 3 首歌 (Bravely You, ろりこんでよかった~, 華鳥風月) × 5 个时刻: 包围盒 x/y/w/h 相同, RGBA **逐字节相同**; 不同则输出差异图与统计. 另报 crop+scale 后与 canvas 截图的 SSIM (≥0.99) 作参考.
- 同时测: 单帧 render/blend 耗时分布, 写回第 10 节表格.

**M3 实时同步**
- 内容: `Bridge` (WS), `PlaybackClock`, `FrameScheduler`, 状态机; HXLoLi 侧 `desktopLyricsBridge.ts` + 开关 + note (单独 PR).
- 验证: 线上站播放 → 浮层跟随; seek/暂停/换曲/切歌词版本/调偏移都在 100 ms 内反映; 录屏同时拍浏览器内歌词与浮层, 逐帧对比同一时刻偏差 ≤1 帧 (33 ms); 10 分钟漂移 ≤20 ms; 浏览器标签页关闭 → 10 s 后 `Idle`→隐藏; CPU 达第 10 节门槛.

**M4 托盘与控制**
- 内容: KStatusNotifierItem 菜单 (显示/隐藏, 锁定/解锁, 移到屏 →, 层级 Top/Overlay, 质量, 偏移 ±0.5 s, 上一首/播放暂停/下一首经 `command` 回页面), 全局快捷键 (KGlobalAccel, 可选), XDG autostart 或 `systemd --user` 单元, 单实例 (`QLocalServer`).
- 验证: 每个菜单项真实点击并截图; 重启机器后自启并回到钉住位置.

**M5 (可选) 独立模式**: `PlaybackSource` 第二实现, libmpv 播放 HXLoLi-Music 的音频, 不需要浏览器.

throughput checkpoint (feature 剧本第 3 步):
- Blocking first steps: wasm 来源确认 (sha256) → 依赖超级构建能编出 libass.a.
- Independent workstreams: M1 (窗口/放置) 与 M2 (渲染/比对) 文件不相交, 可并行; M3 的页面侧 TS 与守护进程侧 Bridge 可并行 (协议第 4 节先定).
- Shared mutable state: `config.json` 只有 `PlacementStore` 写; 协议类型 TS/C++ 各一份, 以本文第 4 节为准.
- Smallest safe decomposition: 3 个 owner: (窗口+放置+托盘), (渲染+比对), (同步: 守护进程 Bridge + 博客 PR).

---

## 13. 目录与项目

```
HXLoLis/blog/HXLoLi-DeskLyrics/
  CMakeLists.txt
  cmake/deps.cmake            ExternalProject: fork 的 lib/* 按 Makefile 同开关静态编译
  third_party/octopus/        fork 的 SubtitleOctopus.cpp 渲染部分 + stb_image.h (git subtree, 标注来源提交)
  src/app/                    main.cpp, Controller (状态机)
  src/overlay/                OverlayWindow, PlacementStore, OutputIdentity
  src/render/                 AssEngine, Compositor, FrameScheduler, EventIndex
  src/assets/                 AssetResolver, Cache, TrackRuntime
  src/bridge/                 Bridge (WS), protocol.hpp
  src/tray/                   Tray
  tools/compare/              M2 对照页与比对脚本
  docs/                       本设计 (中文)
```

---

## 14. 开放问题 (需要用户拍板)

- Q1 "精度一致" 的口径: 以 1920x1080 libass+blend 中间结果逐字节一致为准 (Reference, 再缩放到浮层), 还是接受 Sharp 模式 (同一渲染器直接按屏幕物理像素出图, 更清楚更省 CPU, 但不能逐字节比)?
- Q2 同步主路径用 (a) 页面推送 WebSocket 是否同意? 需要在博客播放器里加一个 "桌面歌词" 开关, Chrome 首次会弹本机网络权限.
- Q3 网络与 JSON 用 Qt 自带 (QWebSocketServer) 还是 HXLibs (协程 WS + 反射 JSON)?
- Q4 默认层级: Overlay (盖住全屏视频/游戏) 还是 Top (全屏时让位)?
- Q5 钉住的显示器不在时: 隐藏 (默认) 还是挪到主屏?
- Q6 项目名 `HXLoLi-DeskLyrics` / 可执行 `hx-desk-lyrics` 与位置 `HXLoLis/blog/` 是否可以?
