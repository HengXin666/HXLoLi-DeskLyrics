# 参与 HXLoLi Music

谢谢你愿意帮忙! 提 Issue, 修 Bug, 改文档, 在别的 layer-shell 合成器上试一试并反馈, 都很欢迎

English is welcome too: issues and PRs can be written in English or Chinese

## 先看哪里

- [README](README.md): 功能与 "它是怎么做到的"
- [docs/how-it-works.md](docs/how-it-works.md): 浮窗, 跨屏, 渲染, CPU 的实现细节
- [docs/design.md](docs/design.md): 设计取舍与当时的调研证据

## 开发环境

需要 KDE Plasma 6 Wayland 会话才能看到浮窗 (播放器本身在任何 Qt 6 环境都能跑); 依赖与编译步骤见 README 的 [从源码编译](README.md#从源码编译), 简单说:

```bash
git clone https://github.com/HengXin666/JavascriptSubtitlesOctopus ../octopus-fork
render/deps/build-fork-deps.sh ../octopus-fork ../hxdl-deps     # 只需一次
cmake -S . -B build -G Ninja -DHXDL_DEPS_PREFIX=$PWD/../hxdl-deps
cmake --build build
./build/hx-desk-lyrics
```

调试浮窗时有用的东西:

- `hx-desk-lyrics --list-outputs`: 每块屏的连接器, 厂商型号, EDID 摘要, 几何与缩放
- 日志里 `[window]`, `[ctl]` 开头的行记录 surface 映射, 主屏切换, 匹配打分
- `WAYLAND_DEBUG=client`: 看 `wl_surface.set_input_region` 确认点击穿透

## 提交前

- 格式化: `clang-format -i src/*/*.cpp src/*/*.h`
- 编译无警告: `cmake --build build`
- 单个文件不超过 500 行, 超了按职责拆
- 空闲时不得有定时器或轮询, 只在内容变化时重绘
- 每份状态一个所有者: 配置只有 `src/app/config` 写, 写作配置只有 `src/write/write_config` 写; 窗口不知道歌词来源; 输出匹配不碰窗口
- `render/` 是与博客逐字节一致的渲染核心, 改它要按 `render/RESULTS.md` 的方法重新比对与博客 wasm 的输出
- 界面或浮窗的改动请在 PR 里附截图或录屏

## 文字风格

- 中文正文与注释用英文标点 (`, ` `; ` `: `), 标点后跟一个空格, 句末不加句号
- 注释只写这段代码做什么或为什么不能换写法, 不写历史

## 提交格式

```
[type(scope)]: 说明
```

- `type`: `feat`, `fix`, `perf`, `refactor`, `docs`, `build`, `ci`, `chore`
- `scope` 可选, 例如 `window`, `output`, `render`, `ui`, `player`, `site`
- 例: `[fix(window)]: 锁定后副屏的输入区域清空`
- 一次提交只做一件事; 正文写 **为什么**

## Pull Request

1. 从 `main` 拉分支 (`feat/...`, `fix/...`, `docs/...`), `main` 只经由 PR 合并
2. PR 正文按模板写 `## Why`, 有对应 Issue 就写 `Closes #N`
3. CI (编译) 通过后合并
4. 发版由维护者改 `CMakeLists.txt` 的版本号, 推 `v<版本>` 标签, release 工作流打 AppImage 发到 Release

## 行为准则

参与即表示同意遵守 [行为准则](CODE_OF_CONDUCT.md); 安全问题请按 [SECURITY.md](SECURITY.md) 私下报告
