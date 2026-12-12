第一个公开版本: 独立的桌面歌词播放器, 歌词与 HXLoLi 博客逐像素一致

**下载**: 下面的 `HXLoLi_Music-*-x86_64.AppImage`, `chmod +x` 后直接运行; 需要 KDE Plasma 6 (Wayland) 与 glibc ≥ 2.44 (Arch 系滚动发行版), 其它环境见 README 的系统支持

**桌面歌词**

- 原生编译博客用的 fork libass, 支持 VSFilterMod 扩展标签, 与博客 wasm 逐字节一致
- layer-shell 透明置顶浮窗, 锁定后点击穿透, 可选盖住全屏窗口
- 按 EDID 记住显示器, 重启后回到原来那块屏原来的位置, 与鼠标在哪无关
- 多屏实时拖动, 缩放不同的屏也不跳; 拖边缩放, 锁定比例, 双击裁到歌词大小
- 歌词随框变大且清晰, 省电/均衡/清晰三档; 加载中提示, 换歌立即清空

**播放器**

- 博客曲库与本地音乐 (TagLib 标签与封面, 同名 ASS), 分组与排序
- 无边框暗色主窗口, 横跨窗口的进度条, 长歌名滚动
- 设置与性能页: CPU, 内存, 每帧渲染耗时, 本地缓存统计与清理
- 托盘, 登录后自启, 单实例, 命令行遥控

技术细节见 [docs/how-it-works.md](https://github.com/HengXin666/HXLoLi-DeskLyrics/blob/main/docs/how-it-works.md)
