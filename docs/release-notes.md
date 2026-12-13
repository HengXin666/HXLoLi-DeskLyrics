新增博客写作客户端: 在 HXLoLi Music 里写日报和文章, 实时预览, 一键发布

**下载**: 下面的 `HXLoLi_Music-*-x86_64.AppImage`, `chmod +x` 后直接运行; 需要 KDE Plasma 6 (Wayland) 与 glibc ≥ 2.44 (Arch 系滚动发行版), 其它环境见 README 的系统支持

**写作**

- 托盘菜单, 主窗口侧栏 "写作" 或 `--write` 打开; 在独立进程里按需加载 QtWebEngine, 不写作时播放器与桌面歌词不受影响
- 新建日报一键完成, 新建文章只问类型与标题; 粘贴或拖入图片自动保存并插入链接
- Monaco 编辑器 (VSCode 键位), 文件树, 标签页, 自动保存; 专注模式
- 同步滚动的快速预览 (公式, 代码高亮, 提示块, 博客样式), 一键精确预览真实页面
- 一键发布: 独立 worktree 里建分支, 提交, 开 PR, 检查通过后合并, 给出线上地址; 不碰主检出, 不推 main
- "在 VSCode 中打开" 跳到当前行
- 全部可配置 (`~/.config/hx-desk-lyrics/write.json`), 自带 HXLoLi profile, 首次使用在设置里选择博客仓库目录

**播放器**

- 媒体键 (MPRIS2): 笔记本的播放/暂停, 上一首, 下一首键可用, 也会出现在 Plasma 的媒体小部件与锁屏上

AppImage 因带上 QtWebEngine 变大约 100 MB; 详见 README 的 "博客写作客户端" 与 [CHANGELOG](https://github.com/HengXin666/HXLoLi-DeskLyrics/blob/main/CHANGELOG.md)
