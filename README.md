# HXLoLi-DeskLyrics

KDE Plasma 6 Wayland 下的桌面歌词浮层 (`hx-desk-lyrics`): 透明, 点击穿透, 常驻最上层, 钉在指定显示器上, 重启后回到同一块屏同一位置, 与鼠标在哪无关

当前进度 M3: 博客播放器打开「桌面歌词」后, 浮层按博客的播放进度实时渲染同一份 ASS (fork 的 libass, 与博客 Worker 逐字节一致, 见 `render/RESULTS.md`), 按博客的裁剪规则缩放到浮层

## 依赖

Qt 6.6+ (base, wayland, websockets), layer-shell-qt 6, KF6 StatusNotifierItem, zlib, CMake 3.25+, C++20 编译器; 渲染依赖由 `render/deps/build-fork-deps.sh` 从 fork 源码静态编译

## 构建

```bash
render/deps/build-fork-deps.sh ~/hark-proto/octopus-fork ~/hark-proto/hxdl-deps   # 一次, 约 2 分钟
cmake -S . -B build -G Ninja -DHXDL_DEPS_PREFIX=$HOME/hark-proto/hxdl-deps
cmake --build build
```

不给 `HXDL_DEPS_PREFIX` 时用系统 freetype/harfbuzz/fontconfig, 能跑但与博客不逐字节一致

## 使用

```bash
# 列出显示器: 连接器名, 厂商/型号, EDID 摘要, 逻辑几何
./build/hx-desk-lyrics --list-outputs

# 钉到 HDMI-A-3 底部居中, 距底边 80 逻辑像素, 写入配置并启动
./build/hx-desk-lyrics --pin HDMI-A-3 --anchor bottom --margin 0,80

# 之后直接启动即可回到原位
./build/hx-desk-lyrics

# 退出: 托盘菜单 "退出", 或
pkill -x hx-desk-lyrics
```

其他参数: `--port 47821` (WebSocket 端口), `--fps 30` (动画帧上限), `--size w,h` (逻辑像素), `--layer top|overlay` (overlay 会盖住全屏窗口), `--unlocked` (不穿透点击), `--no-tray`, `--pin-only` (只写配置不启动)

锚点: `top-left|top|top-right|left|center|right|bottom-left|bottom|bottom-right`; `--margin x,y` 的 x 作用于锚定的左右边, y 作用于锚定的上下边, 未锚定的方向居中

托盘菜单: 锁定 (点击穿透), 盖住全屏窗口 (Overlay 层), 显示在 → 某块屏, 退出; 改动立即写盘

## 与博客同步

博客播放器面板里打开「桌面歌词」 (只在开关打开时连接), 持有音频的 Leader 标签页连 `ws://127.0.0.1:47821`. 只接受来自 `https://km.woa.qzz.io`, `https://hengxin666.github.io` 与 `http://localhost:*` 的连接

消息 (JSON, `proto: 1`):

| 方向 | type | 字段 | 时机 |
| --- | --- | --- | --- |
| 页面 -> 浮层 | `hello` | proto, client, tabId | 连接后 |
| | `track` | trackId, lyricKey, detailId, assPath, cdnTag, cdn{origin,query,jsdelivr}, fonts[], fallbackFontUrl, offsetMs | 换曲或换歌词版本 |
| | `state` | playing, positionMs, rate, sentAtEpochMs, offsetMs | 播放/暂停时, 播放中每秒 |
| | `seek` | 同 state | 拖动进度 |
| | `stop` | reason | 关掉开关 |
| 浮层 -> 页面 | `status` | state (idle/loading/playing/paused/hidden/error), trackId, detail | 状态变化 |

时钟: 收到样本时扣掉页面采样到现在的延迟, 用单调时钟外推; 与推算差 < 40 ms 时在 500 ms 内线性补上, 否则 (seek, 播放状态变化) 立即对齐

渲染: 只在播放中且有字幕时按帧率上限渲染; 两句之间睡到下一句开始; 暂停, 无曲目, 显示器不在时零唤醒. 每帧 fork libass 按簇合成 1920x1080 (跳过两行间空白), 按 `static/info/<id>.json` 的 `assBoundsTimeline` (或 `assBounds`) 裁剪, 外扩 30/10, 只缩不放, 直接画进浮层的物理像素缓冲

缓存 `~/.cache/hx-desk-lyrics/`: `files/<cdnTag>/<仓库相对路径>` 存 ASS (大文件从 `static/cdn/gzip/` 取 .gz 解压), detail, 字体, 贴图; `<trackId>/<lyricKey>@<cdnTag>/fonts/` 是按博客写入顺序建的字体目录. 取文件顺序: 已缓存 -> CF (`?v=<tag>`) -> jsDelivr -> 本机 HXLoLi-Music 仓库

## 配置

`~/.config/hx-desk-lyrics/config.json`

```json
{
    "version": 1,
    "port": 47821,
    "maxFps": 30,
    "layer": "top",
    "locked": true,
    "pinned": {
        "edidHash": "6015ce3fa0953931",
        "connector": "HDMI-A-3",
        "make": "Xiaomi Corporation",
        "model": "Mi Monitor",
        "serial": "",
        "anchor": "bottom",
        "marginX": 0,
        "marginY": 80,
        "width": 1000,
        "height": 140
    }
}
```

## 显示器识别

- `edidHash`: `/sys/class/drm/card*-<connector>/edid` base block 第 8..17 字节 (厂商, 产品码, 序列, 生产周/年) 的 sha256 前 16 位; Qt 不暴露原始 EDID
- 匹配打分: EDID + 连接器相同 100, 仅 EDID 相同 (换了接口) 90, 厂商型号相同且唯一 70, 仅连接器相同 40; 低于 60 视为不在
- 钉住的显示器不在时浮层隐藏, 插回 (`screenAdded`) 后在原位重建; layer surface 创建后不能换输出, 所以换屏都是销毁重建

## 目录

- `src/app` 入口, 命令行, 配置, 放置状态机, 托盘, 歌词会话 (`lyrics_session`: 消息 -> 加载 -> 调度渲染)
- `src/bridge` WebSocket 服务与协议
- `src/sync` 播放时钟
- `src/assets` 取文件与缓存
- `src/lyrics` 渲染线程与裁剪
- `tools/m3-live.cjs` 实机验证: headless Chrome 驱动博客开发服务器, 截桌面与博客歌词比对
- `src/window` layer-shell 浮层窗口
- `src/output` 显示器身份与匹配
- `render/` 渲染 (fork 的 libass 构建与比对), 由另一条工作线维护

设计文档见 HXLoLi 仓库 issue #245 的讨论与 `overlay-design.md`
