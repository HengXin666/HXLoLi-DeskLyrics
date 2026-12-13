# AGENTS.md

- 文本规则遵循 HX-Home `.agents/rules.md`: 中文正文用英文标点, 句末不加句号, 单文件 ≤500 行
- 提交格式 `[type(scope)]: 说明`, 正文写为什么; main 公开在 GitHub, 只经由 feat 分支合并; 发版改 CMakeLists 版本号后推 v<版本> 标签, release 工作流打 AppImage 发到 Release
- 提交前 `clang-format -i src/*/*.cpp src/*/*.h` 并 `cmake --build build` 无警告
- 每份状态一个所有者: 配置只有 `src/app/config` 写, 写作配置只有 `src/write/write_config` 写; 窗口不知道歌词来源; 输出匹配不碰窗口
- 空闲时不得有定时器或轮询, 只在内容变化时重绘
- GUI 验证要用用户会话环境 (`WAYLAND_DISPLAY`, `XDG_RUNTIME_DIR`, `DBUS_SESSION_BUS_ADDRESS`), 截图用 `spectacle -b -n -f -o <png>`; 用 `WAYLAND_DEBUG=client` 看 `set_input_region` 确认点击穿透
- `render/` 归渲染工作线, 其他工作线不要改
- 写作是主窗口的一页: 本机一侧 (`src/write/`) 编进主程序, 不依赖 QtWebEngine; 只有 `src/ui/WriteView.qml` import QtWebEngine, 由写作页的 Loader 在第一次打开时建, 其它 QML 与 C++ 不得引用 QtWebEngine
- 界面只用现有组件与 `Theme` (颜色, 圆角, `Theme.icon` 的 SVG 路径, 应用字体); 网页里的界面色值同 `Theme.qml`, 不另起一套按钮, 对话框, 图标或字体
- 不在本机启动博客的 dev server 做测试; 精确预览由用户自己点
