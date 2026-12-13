# AGENTS.md

- 文本规则遵循 HX-Home `.agents/rules.md`: 中文正文用英文标点, 句末不加句号, 单文件 ≤500 行
- 提交格式 `[type(scope)]: 说明`, 正文写为什么; main 公开在 GitHub, 只经由 feat 分支合并; 发版改 CMakeLists 版本号后推 v<版本> 标签, release 工作流打 AppImage 发到 Release
- 提交前 `clang-format -i src/*/*.cpp src/*/*.h` 并 `cmake --build build` 无警告
- 每份状态一个所有者: 配置只有 `src/app/config` 写, 写作配置只有 `src/write/write_config` 写; 窗口不知道歌词来源; 输出匹配不碰窗口
- 空闲时不得有定时器或轮询, 只在内容变化时重绘
- GUI 验证要用用户会话环境 (`WAYLAND_DISPLAY`, `XDG_RUNTIME_DIR`, `DBUS_SESSION_BUS_ADDRESS`), 截图用 `spectacle -b -n -f -o <png>`; 用 `WAYLAND_DEBUG=client` 看 `set_input_region` 确认点击穿透
- `render/` 归渲染工作线, 其他工作线不要改
- 写作窗口 (`src/write/`) 是 `--write` 进程按需加载的插件库, 只有它链接 QtWebEngine; 主程序与播放器路径不得依赖它
- 不在本机启动博客的 dev server 做测试; 精确预览由用户自己点
