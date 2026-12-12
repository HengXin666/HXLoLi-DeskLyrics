<p align="center">
  <img src="docs/images/banner.svg" alt="HXLoLi Music" width="100%">
</p>

<p align="center">
  <a href="https://github.com/HengXin666/HXLoLi-DeskLyrics/releases/latest"><img src="https://img.shields.io/github/v/release/HengXin666/HXLoLi-DeskLyrics?style=flat-square&color=ff88ff&label=release"></a>
  <img src="https://img.shields.io/badge/C%2B%2B-20-58c4ff?style=flat-square&logo=cplusplus&logoColor=white">
  <img src="https://img.shields.io/badge/Qt-6.10%2B-41cd52?style=flat-square&logo=qt&logoColor=white">
  <img src="https://img.shields.io/badge/KDE%20Plasma-6%20Wayland-1d99f3?style=flat-square&logo=kde&logoColor=white">
  <a href="https://github.com/HengXin666/HXLoLi-DeskLyrics/actions/workflows/release.yml"><img src="https://img.shields.io/github/actions/workflow/status/HengXin666/HXLoLi-DeskLyrics/release.yml?style=flat-square&label=AppImage"></a>
  <a href="./LICENSE"><img src="https://img.shields.io/badge/License-Apache--2.0-bc8cff?style=flat-square"></a>
</p>

<p align="center"><b>Linux 上的桌面歌词播放器, 歌词和 <a href="https://github.com/HengXin666/HXLoLi">HXLoLi 博客</a>逐像素一致.</b><br>透明置顶 · 锁定后点击穿透 · 重启后回到原来那块屏 · 多屏实时拖动 · 低 CPU<br><sub>看板娘: <ruby>最后之作<rt>Last Order</rt></ruby> · 喜欢的话点个 ⭐ 吧</sub></p>

<p align="center"><a href="https://github.com/HengXin666/HXLoLi-DeskLyrics/releases/latest"><b>下载 AppImage</b></a> · <a href="docs/how-it-works.md">技术详解</a> · <a href="https://km.woa.qzz.io">博客</a> · <a href="https://github.com/HengXin666/HXLoLi-DeskLyrics/issues">反馈</a></p>

---

## 这是什么

我 (Heng_Xin) 的博客 HXLoLi 有一个全局音乐播放器, 歌词是 ASS 特效字幕, 用自己 fork 的 [SubtitlesOctopus](https://github.com/HengXin666/JavascriptSubtitlesOctopus) 在浏览器里渲染。我一直想要它的 **桌面版**: 不开浏览器也能听, 歌词浮在所有窗口上面, 钉在我选的那块显示器上, 并且和网页上看到的一模一样

在 KDE Wayland 上这件事卡了我很久: 窗口不能指定自己的位置, 新窗口总是跟着鼠标跑到别的屏, 多屏缩放不同时坐标还会乱。HXLoLi Music 把这些都解决了, 做法写在 [技术详解](docs/how-it-works.md) 里

<p align="center"><img src="docs/images/player.webp" alt="播放器主窗口" width="88%"></p>
<p align="center"><sub>主窗口: 博客曲库与本地歌曲, 设置与性能页 (打开时才采样)</sub></p>

<p align="center"><img src="docs/images/overlay.webp" alt="桌面歌词" width="70%"></p>
<p align="center"><sub>桌面歌词: 浮在其它窗口之上, 锁定后鼠标直接点到下面的窗口</sub></p>

## 功能

**桌面歌词**

- 与博客 **逐像素一致** 的 ASS 渲染: 原生编译 fork 的 libass 与全部依赖, 支持 `\1img` 贴图, `\fsvp`, `\moves3`/`\moves4` 等 VSFilterMod 扩展, 13 个测试时刻与博客 wasm 逐字节相同
- 透明, 置顶 (可选盖住全屏视频与游戏), 锁定后点击穿透, 只有锁按钮能点
- **记住显示器**: 按 EDID 认屏, 换接口, 重启, 鼠标在哪都回到原来那块屏原来的位置; 那块屏没插就先收起, 插回来自动出现
- **多屏实时拖动**: 框可以跨在两块屏中间, 松手落在哪块就钉在哪块, 缩放不同的屏也不跳
- 歌词随框变大且清晰 (画布按需放大), 三档清晰度; 解锁时标出歌词实际范围, 双击裁掉多余空白, 可锁定比例缩放
- 控制条照 [HX-Music](https://github.com/HengXin666/HX-Music) 的浮窗: 上一首, 播放, 下一首, 重播, 偏移 ±0.5 s, 锁定, 居中, 铺满, 关闭
- 歌词加载中有提示, 换歌立即清空上一首

**播放器**

- 博客曲库 ([HXLoLi-Music](https://github.com/HengXin666/HXLoLi-Music)): 音频, 多版本歌词, 字体按需下载并缓存
- 本地音乐: 自绘的文件夹选择器, TagLib 读标签与内嵌封面, 同名 `.ass` 自动当歌词; 按文件夹, 专辑, 歌手分组, 五种排序
- 无边框暗色主窗口 (博客的暗色配色), 悬停反馈与提示, 长歌名滚动, 横跨窗口的进度条
- 设置与性能页: 实时与近 30 秒的 CPU, 内存, 每帧渲染耗时; 本地缓存大小与分类清理
- 托盘, 登录后自启, 单实例, 命令行遥控 (`--toggle` `--next` `--prev` `--play N` `--seek MS`), 可绑到快捷键
- 也能接博客网页: 在博客播放器里打开 "桌面歌词", 网页把曲目与进度推给本机浮窗

## 系统支持

| 环境 | 播放器 | 桌面歌词浮窗 |
| :-: | :-: | :-: |
| KDE Plasma 6 (Wayland) | ✅ | ✅ 主要测试环境 |
| Sway, Hyprland, niri 等 layer-shell 合成器 | ✅ | 理论可用, 未测试 |
| GNOME (Wayland) | ✅ | ❌ 没有 layer-shell |
| X11 会话 | ✅ | ❌ |

| 依赖 | 版本 |
| :-: | :-: |
| Qt (Base, Declarative, Wayland, WebSockets, Multimedia, Svg) | 6.10+ |
| layer-shell-qt | 6 |
| KF6 StatusNotifierItem | 6 |
| TagLib | 2 |
| CMake / 编译器 | 3.25+ / GCC 13+ 或 Clang 17+ (C++20) |

AppImage 在最新的 Arch Linux 上打包, 需要 glibc ≥ 2.44 (Arch, CachyOS, EndeavourOS 直接可用); 其它发行版先看 `ldd --version`, 不够新请从源码编译

## 安装

**AppImage**

```bash
chmod +x HXLoLi_Music-1.0.0-x86_64.AppImage
./HXLoLi_Music-1.0.0-x86_64.AppImage
```

第一次打开后, 把歌词框拖到想要的屏和位置, 点锁定即可; 之后每次启动都会回到那里。托盘菜单或设置页里可以开 "登录后自动启动"

**从源码编译** (Arch)

```bash
sudo pacman -S --needed base-devel cmake ninja git gperf \
    qt6-base qt6-declarative qt6-wayland qt6-websockets qt6-multimedia qt6-multimedia-ffmpeg qt6-svg \
    layer-shell-qt kstatusnotifieritem extra-cmake-modules taglib

git clone https://github.com/HengXin666/HXLoLi-DeskLyrics && cd HXLoLi-DeskLyrics
git clone https://github.com/HengXin666/JavascriptSubtitlesOctopus ../octopus-fork
render/deps/build-fork-deps.sh ../octopus-fork ../hxdl-deps     # 一次, 约 2 分钟
cmake -S . -B build -G Ninja -DHXDL_DEPS_PREFIX=$PWD/../hxdl-deps
cmake --build build
./build/hx-desk-lyrics
```

不给 `HXDL_DEPS_PREFIX` 时用系统的 freetype/harfbuzz/fontconfig, 能跑, 但不保证与博客逐字节一致。打 AppImage: `tools/package-appimage.sh`

## 命令行

```bash
hx-desk-lyrics                     # 启动 (已在运行则叫出主窗口)
hx-desk-lyrics --hidden            # 只开托盘与浮窗
hx-desk-lyrics --toggle            # 播放/暂停, 也有 --next --prev --play <序号> --seek <毫秒>
hx-desk-lyrics --list-outputs      # 列出显示器: 连接器, 厂商型号, EDID 摘要, 几何
hx-desk-lyrics --pin HDMI-A-3 --anchor bottom --margin 0,80   # 用命令行钉到某块屏
```

遥控命令不需要图形会话, 在 tty, ssh, 快捷键脚本里都能用

## 它是怎么做到的

简单说三件事, 细节见 [技术详解](docs/how-it-works.md):

1. **悬浮置顶**: 用 wlr-layer-shell (KDE 的 layer-shell-qt) 而不是普通窗口, 由程序自己指定 "哪块屏, 哪一层"; 点击穿透靠 Wayland 的输入区域, 锁定时为空
2. **跨屏记忆与拖动**: 用 EDID 摘要认屏并打分匹配, 位置存成屏内坐标; 每块屏铺一张透明 surface, 歌词框只是上面的一个矩形, 拖动不需要和合成器往返, 所以跟手, 跨屏也不重建窗口
3. **一致又省电**: 原样编译博客用的那份 libass 与依赖, 输出与 wasm 逐字节相同; 渲染在独立线程, 24 fps 上限, 两句之间与暂停时零唤醒, 只重画歌词那一块

## 目录

```
src/app/        程序入口, 配置, 浮窗控制, 歌词会话 (时钟, 调度), 托盘
src/window/     layer surface 浮窗: 每屏一张透明画布, 输入掩码, 控制条
src/output/     显示器身份 (EDID) 与匹配
src/lyrics/     渲染线程: 调 render/ 出帧, 裁剪缩放, 事件索引
src/assets/     歌词资源下载与缓存 (ASS, 字体, 贴图)
src/bridge/     与博客网页通信的 WebSocket 服务与协议
src/sync/       播放时钟 (外推与平滑)
src/player/     播放器 (QMediaPlayer, FFmpeg 后端)
src/library/    博客曲库与本地曲库
src/ui/         QML 主窗口与性能, 缓存统计
render/         fork 的 libass + renderBlend 原生构建与一致性测试
tools/          AppImage 打包, 图标生成
docs/           设计文档与技术详解
```

## 关于作者

我是 Heng_Xin, 写 C++, 喜欢动画, 音乐和 ASS 特效字幕。[HXLoLi](https://github.com/HengXin666/HXLoLi) 是我的博客 (C++ 与计算机基础笔记, 追番记录, 带特效歌词的播放器), [HXLoLi-Music](https://github.com/HengXin666/HXLoLi-Music) 是它的曲库, [HX-Music](https://github.com/HengXin666/HX-Music) 是更早的 Qt 音乐客户端, 这个项目的浮窗交互就来自那里

有问题或想法, 欢迎在 [Issues](https://github.com/HengXin666/HXLoLi-DeskLyrics/issues) 说

## 致谢与许可

- [libass](https://github.com/libass/libass) (ISC) 与 [JavascriptSubtitlesOctopus](https://github.com/libass/JavascriptSubtitlesOctopus) (MIT), 本项目使用 [HengXin666 的 fork](https://github.com/HengXin666/JavascriptSubtitlesOctopus)
- [layer-shell-qt](https://invent.kde.org/plasma/layer-shell-qt), [Qt](https://www.qt.io/) (LGPL), [TagLib](https://taglib.org/), FFmpeg
- 浮窗控制条图标与交互取自 [HX-Music](https://github.com/HengXin666/HX-Music)

本项目以 [Apache-2.0](./LICENSE) 发布; AppImage 内附带的第三方库遵循各自的许可证
