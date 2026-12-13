# 更新日志 / Changelog

格式参考 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/), 版本号遵循 [语义化版本](https://semver.org/lang/zh-CN/)

## [Unreleased]

### 新增

- 媒体键: 实现 MPRIS2 (`org.mpris.MediaPlayer2.hxloli_music`), 笔记本的播放/暂停, 停止, 上一首, 下一首键可以控制播放器, 也会出现在 Plasma 的媒体小部件与锁屏上 (#11)

## [1.0.1] - 2026-12-13

### 修复

- 解锁后拖动或隐藏过浮窗, 再锁定时解锁按钮一直显示不消失 (#8)

### 文档

- README 重写: 讲清 KDE Wayland 上拖拽, 点击穿透, 透明置顶与记忆显示器的实现, 附动态图解
- 项目主页 (GitHub Pages), 贡献指南, 行为准则, 安全策略, Issue 与 PR 模板
- CI: 推送与 PR 时编译, Pages 自动部署

## [1.0.0] - 2026-12-12

第一个公开版本: 独立的桌面歌词播放器, 歌词与 HXLoLi 博客逐像素一致

### 桌面歌词

- 原生编译博客用的 fork libass 与依赖, 支持 VSFilterMod 扩展标签, 13 个测试时刻与博客 wasm 逐字节一致
- layer-shell 透明置顶浮窗, 锁定后点击穿透, 可选 Overlay 层盖住全屏窗口
- 按 EDID 摘要与连接器名识别显示器, 重启后回到原来那块屏原来的位置, 与鼠标在哪无关
- 每块屏一层透明 surface, 歌词框用全局坐标, 多屏实时拖动全程跟手, 缩放不同的屏也不跳
- 拖边缩放, 可锁定歌词区比例; 解锁时标出歌词实际范围, 双击裁到歌词大小
- 歌词随框放大且清晰, 省电 / 均衡 / 清晰三档; 加载中提示, 换歌立即清空
- 博客网页通过本机 WebSocket 推送曲目与进度

### 播放器

- 博客曲库与本地音乐: TagLib 标签与内嵌封面, 同名 ASS 当歌词, 按文件夹, 专辑, 歌手分组与排序
- 无边框暗色主窗口, 自绘文件夹选择器, 横跨窗口的进度条, 长歌名滚动
- 设置与性能页: CPU, 内存, 每帧渲染耗时, 本地缓存统计与清理
- 托盘, 登录后自启, 单实例, 命令行遥控 (`--toggle` `--next` `--prev` `--play` `--seek`)

### 构建与发布

- 推 `v*` 标签时在 Arch 容器里打 AppImage 并发布到 Release, 附 `SHA256SUMS`

[Unreleased]: https://github.com/HengXin666/HXLoLi-DeskLyrics/compare/v1.0.1...HEAD
[1.0.1]: https://github.com/HengXin666/HXLoLi-DeskLyrics/compare/v1.0.0...v1.0.1
[1.0.0]: https://github.com/HengXin666/HXLoLi-DeskLyrics/releases/tag/v1.0.0
