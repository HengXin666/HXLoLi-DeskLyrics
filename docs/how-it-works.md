# HXLoLi Studio 是怎么做出来的

这篇讲桌面歌词浮窗背后的几件事: 怎么在 KDE Wayland 上做出透明, 置顶, 点击穿透的窗口; 怎么让它每次都回到同一块屏; 怎么在多块缩放不同的屏之间实时拖动; 以及怎么做到与博客的 ASS 渲染逐像素一致又不吃 CPU

设计过程与当时的调研证据见 [design.md](design.md), 渲染一致性的实测见 [render/RESULTS.md](../render/RESULTS.md)

## 1. 为什么 Wayland 上做浮窗难

X11 时代的做法是 `_NET_WM_STATE_ABOVE` 加绝对坐标: 窗口自己说 "我要在最上面, 放在 (x, y)", 窗口管理器照办; Wayland 把这两件事都收走了:

- 普通窗口 (`xdg_toplevel`) **不能指定自己的位置**, 也不能要求置顶, 合成器决定一切
- 新窗口默认出现在鼠标所在的屏, 所以 "重启后回到原来那块屏" 在普通窗口上做不到
- KWin 窗口规则能强制位置, 但写的是全局绝对坐标, 屏幕排布或缩放一变就错, 而且依赖用户的全局配置
- `xx-pip-v1` (画中画) 的位置同样由合成器决定, 在 Plasma 6.8 上还要环境变量才开

能让客户端自己决定 "哪块屏, 哪一层, 哪个位置" 的只有 **wlr-layer-shell** 协议 (桌面面板, 通知, 锁屏都用它); KDE 的实现是 [layer-shell-qt](https://invent.kde.org/plasma/layer-shell-qt), 它把 Qt 窗口变成 layer surface

## 2. 悬浮与置顶: layer surface

每块屏上一个 layer surface, 全部由 `LayerShellQt::Window` 配置 (`src/window/overlay_window.cpp`):

| 设置 | 值 | 作用 |
| --- | --- | --- |
| `setScreen(output)` | 绑定到具体输出 | 由客户端决定在哪块屏, 与鼠标无关 |
| `setLayer` | `LayerTop` 或 `LayerOverlay` | Top 在普通窗口之上; Overlay 连全屏视频与游戏也盖住 (设置里可切) |
| `setAnchors(上下左右)` + 边距 0 | 铺满整块屏 | 歌词框在这张透明画布里移动, 见第 4 节 |
| `setExclusiveZone(-1)` | 不占位 | 不会把面板挤开, 也不被面板挤动 |
| `setKeyboardInteractivity(None)` | 不抢键盘 | 打字时浮窗不会把焦点拿走 |
| `setActivateOnShow(false)` | 显示时不激活 | 不打断当前窗口 |
| `setCloseOnDismissed(false)` | 屏幕拔掉时不退出 | 由程序自己在别的屏重建 |
| `setScope("hxloli-studio")` | 命名空间 | 方便合成器与脚本识别 |

透明: surface 用 ARGB 缓冲 (8 位 alpha), 每次重画先把脏区清成全透明, 没画东西的地方 alpha 为 0; layer surface 不是 `xdg_toplevel`, 合成器不给它加标题栏和边框

![layer-shell 分层示意](images/layers.svg)

点击穿透靠 **输入区域** (input region); QtWayland 在窗口带 `Qt::WindowTransparentForInput` 时提交空区域, 否则提交 `QWindow::setMask()` 的区域:

- 解锁: 输入区域 = 歌词框与本屏的交集, 其余整屏都点得穿
- 锁定: 主屏的输入区域只剩锁按钮那 30×30 (24 px 图标外扩 3 px), 歌词本身也穿透; 其它屏的区域为空, 整张穿透
- 锁按钮平时不画, 鼠标进到那一小块才出现, 刚锁上和鼠标离开后再留 1.5 s (照 HX-Music 的 LyricsWindow 交互)

![穿透示意](images/click.svg)

可以用 `WAYLAND_DEBUG=client` 看 `wl_surface.set_input_region` 验证

## 3. 跨屏记忆: 认出 "原来那块屏"

只记连接器名 (`HDMI-A-3`) 不够: 换个接口名字就变, 拔插后编号也可能变; 程序记一个 `OutputIdentity` (`src/output/output_identity.cpp`):

- 连接器名, 厂商, 型号, 序列号
- **EDID 摘要**: 读 `/sys/class/drm/card*-<连接器>/edid` (普通用户可读), 取 base block 第 8 到 17 字节 (厂商 ID, 产品码, 32 位序列, 生产周与年) 做 sha256

启动时以及每次 `screenAdded` / `screenRemoved`, 给每块 `QScreen` 打分, 取最高分:

| 情况 | 分数 |
| --- | --- |
| EDID 相同, 连接器相同 | 100 |
| EDID 相同, 换了接口 (HDMI-A-3 → HDMI-A-1) | 90 |
| 读不到 EDID, 厂商型号相同且全场唯一, 连接器相同 | 80 |
| 读不到 EDID, 连接器与型号都相同 (同型号不止一块) | 75 |
| 厂商型号相同且全场唯一 (例如换了一台同款显示器, 或读不到 EDID 且换了接口) | 70 |
| 只有连接器名相同 (换了别的显示器) | 40, 不认 |

门槛是 60 (`kMatchThreshold`), 取最高分的那块屏

![记忆显示器示意](images/edid.svg)

命中就 `setScreen()` 到那块屏, 框的位置存的是 **该屏内的逻辑坐标** (相对左上角), 所以另一块屏的位置, 缩放, 排布怎么变都不影响; 没有命中 (那块屏没插) 就收起浮窗, 不乱跳到别的屏, 也不改写记录; 屏幕插回来时自动回去

配置写在 `~/.config/hxloli-studio/config.json`, 用 `QSaveFile` 写临时文件再替换, 不会写坏

## 4. 拖拽与运动: 整屏透明画布 + 输入掩码

最直观的做法是 "surface 和歌词框一样大, 拖动时改 layer-shell 的 margins"; 实测这样拖会抖: 每次改 margins 都要等合成器 configure 往返一次, 鼠标已经走远了, 框才挪过去; 而且 layer surface **不能换输出**, 跨屏只能销毁重建, 拖到屏幕边界时会闪

现在的做法 (`src/window/overlay_hub.cpp`):

1. 每块屏一张铺满的透明 surface, 歌词框是画在上面的一个矩形, 用 **全局逻辑坐标** 记它的位置
2. 按下时记下指针的全局坐标 (本屏原点 + 窗口内坐标); 按住期间 Wayland 把指针隐式交给这个 surface, 鼠标出了本屏也照样收到移动事件
3. 拖动和拖边缩放只改这个矩形, 重画框所在的那一小块并更新输入掩码, 不涉及任何协议往返, 所以跟手
4. 平时只有主屏的 surface 映射着; 一开始拖动, 所有屏的 surface 都映射出来, 框伸到哪块屏, 那块屏就画出框的那一部分, 框可以跨在两块屏中间
5. 松手时, 框中心所在的屏成为主屏, 框被夹回这块屏内, 写入该屏的身份与屏内坐标, 其余 surface 收起; 整个过程不重建 surface
6. 两块屏缩放不同 (本机 1.5 与 1.7) 时, 歌词帧按主屏的缩放出图, 画到别的屏上由 QPainter 换算

![拖拽示意](images/drag.svg)

拖边缩放的边缘判定宽 13 px; 可以在右键菜单打开 "缩放时锁定比例", 或双击空白处把框裁到歌词实际占的大小 (解锁时粉色虚线标出这块范围)

## 5. 渲染: 与博客逐像素一致

博客的歌词由 [JavascriptSubtitlesOctopus 的 fork](https://github.com/HengXin666/JavascriptSubtitlesOctopus) 渲染: 魔改的 libass 0.17.0 (VSFilterMod 的 `\1img` 贴图, `\fsvp`, `\moves3`/`\moves4` 等扩展标签) 编译成 wasm, 跑在 Web Worker 里; 系统的 libass 不认识这些标签, 排版也有差异, 所以想 "和原版一模一样" 只能 **同一份源码, 同一组依赖版本, 同样的编译开关** 原生编译一遍:

- `render/deps/build-fork-deps.sh` 用 fork `lib/` 下的源码静态编译 fribidi, expat, brotli, freetype, harfbuzz, fontconfig, 开关照抄 fork 的 Makefile, 并且 `-fno-fast-math -ffp-contract=off`
- `render/` 原生编译 fork 的 libass 与 `renderBlend` (浮点 RGBA 混合与贴图采样), 只把计时函数换成 `clock_gettime`
- 字体: 每首歌一个字体目录和一份只含这个目录的 `fonts.conf`, libass 不加载系统字体配置, 和 wasm 里的 `/fonts` 一样
- 裁剪与缩放照搬博客的 `cropAndDraw`: 同样的包围盒插值, 外扩 30/10, 居中

结果: 13 个测试时刻与博客 wasm **逐字节相同** (方法与数据见 `render/RESULTS.md`)

浮窗比博客的歌词区大时, 博客的规则是 "只缩不放", 放大后会糊; 这里改成按框的大小把 libass 的画布放大 (0.25 一档), 再从大图缩小画进框里, 所以框越大字越大, 而且清晰; 画布倍数上限由设置里的 "歌词清晰度" 决定: 省电 ×1 (与博客中间结果一致), 均衡 ≤×1.5 (默认), 清晰 ≤×3

## 6. CPU: 只在需要时干活

- 渲染在单独的线程, 主线程只负责把帧贴上屏
- 帧率上限默认 24 fps, 与博客 Worker 的 `targetFps` 相同
- 两句歌词之间没有内容时不渲染, 定时器直接睡到下一句开始前
- libass 报告这一帧没变化 (`changed == 0`) 时不混合, 不提交
- 暂停, 隐藏, 屏幕不在时零唤醒, 没有轮询
- 只重画歌词框那一块, Wayland 只报这块的 damage
- 主窗口不放常驻动画: 正在播放的律动条 8 Hz 跳格, 而不是每个 vsync 重画整个窗口

实测 (i9-13980HX, 两块屏 1.5 与 1.7 缩放, 均衡档, 主窗口开着):

| 场景 | 单核占用 |
| --- | --- |
| 暂停 / 隐藏 / 无歌词 | ≈ 0% |
| 普通卡拉 OK (`\kf` 扫光, 两行) | 约 10 到 20% |
| 重特效 (大量 `\1img` 粒子, 如 華鳥風月) | 约 25 到 40% |

libass 的耗时和画布像素数成正比, 嫌高就切到省电档, 约能再省一半

## 7. 媒体键: MPRIS2

KDE 不把媒体键直接发给窗口, 而是交给会话总线上的 MPRIS2 播放器; 所以播放器在 `/org/mpris/MediaPlayer2` 上导出 `org.mpris.MediaPlayer2` 与 `org.mpris.MediaPlayer2.Player` (`src/mpris/`), 服务名 `org.mpris.MediaPlayer2.hxloli_studio`, 被占时加 `.instance<pid>`

- 播放/暂停, 上一首, 下一首直接调播放器; 停止 = 暂停并回到开头 (播放器没有单独的停止状态); Raise 打开主窗口, Quit 退出
- 属性变化合成一条 `PropertiesChanged` 只发变了的; `Position` 按规范不发变化, 跳转时发 `Seeked`: 播放器的位置样本偏离按时间外推超过 1 s 就算跳转 (拖进度条, 浮窗的重来, 换歌, 卡顿都能覆盖, 不加定时器)
- 封面: 本地歌曲的内嵌封面曲库扫描时已写进 `~/.cache/hxloli-studio/covers`, 给 `file://`; 博客曲目给本机仓库的文件或 CDN 的 `https://`
- 博客网页驱动歌词 (ws 47821) 时: 桥接协议只有页面发给浮窗的方向, 页面只认 `status`, 没有遥控页面播放的消息, 所以 MPRIS 只代表本机播放器, 不转发也不镜像网页的状态; 网页里的 `<audio>` 由浏览器自己的 MPRIS (Firefox, Chromium) 接媒体键, Plasma 优先把媒体键给正在播放的那个, 两边各管各的; 再导出一份只读的网页状态会在小部件里多出一个按不动的播放器

```bash
qdbus6 org.mpris.MediaPlayer2.hxloli_studio /org/mpris/MediaPlayer2 org.mpris.MediaPlayer2.Player.PlayPause
playerctl -p hxloli_studio metadata
```

## 8. 兼容哪些系统

浮窗依赖 wlr-layer-shell, 播放器本身是普通 Qt 窗口:

| 环境 | 播放器 | 桌面歌词浮窗 |
| --- | --- | --- |
| KDE Plasma 6 (Wayland) | 支持 | **支持, 主要测试环境** (Plasma 6.8, KWin) |
| 其它支持 layer-shell 的合成器 (Sway, Hyprland, niri, Wayfire, labwc) | 支持 | 协议上可用, 未测试 |
| GNOME (Mutter, 没有 layer-shell) | 支持 | 不支持 |
| X11 会话 | 支持 | 不支持 |

托盘用 KDE 的 StatusNotifierItem, 在其它桌面需要对应的托盘扩展

AppImage 在最新的 Arch Linux 上打包, 要求系统的 glibc 不旧于打包机 (2026-12 为 2.44), 适合 Arch, CachyOS, EndeavourOS 这类紧跟 Arch 的滚动发行版; 其它发行版先看 `ldd --version`, 不够新就从源码编译
