# HXLoLi-DeskLyrics

KDE Plasma 6 Wayland 下的桌面歌词浮层 (`hx-desk-lyrics`): 透明, 点击穿透, 常驻最上层, 钉在指定显示器上, 重启后回到同一块屏同一位置, 与鼠标在哪无关

当前进度 M1: 浮层壳 + 一行测试歌词; 歌词渲染 (fork 的 libass) 与博客同步在后续里程碑

## 依赖

Qt 6.6+ (base, wayland), layer-shell-qt 6, KF6 StatusNotifierItem, CMake 3.25+, C++20 编译器

## 构建

```bash
cmake -S . -B build -G Ninja
cmake --build build
```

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

其他参数: `--size w,h` (逻辑像素), `--layer top|overlay` (overlay 会盖住全屏窗口), `--unlocked` (不穿透点击), `--no-tray`, `--pin-only` (只写配置不启动)

锚点: `top-left|top|top-right|left|center|right|bottom-left|bottom|bottom-right`; `--margin x,y` 的 x 作用于锚定的左右边, y 作用于锚定的上下边, 未锚定的方向居中

托盘菜单: 锁定 (点击穿透), 盖住全屏窗口 (Overlay 层), 显示在 → 某块屏, 退出; 改动立即写盘

## 配置

`~/.config/hx-desk-lyrics/config.json`

```json
{
    "version": 1,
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

- `src/app` 入口, 命令行, 配置, 放置状态机, 托盘
- `src/window` layer-shell 浮层窗口
- `src/output` 显示器身份与匹配
- `render/` 渲染 (fork 的 libass 构建与比对), 由另一条工作线维护

设计文档见 HXLoLi 仓库 issue #245 的讨论与 `overlay-design.md`
