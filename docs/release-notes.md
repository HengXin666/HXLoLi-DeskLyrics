HXLoLi Studio 1.1.0: 原 HXLoLi Music (HXLoLi-DeskLyrics) 改名而来, 新增博客写作客户端, 媒体键, 自更新与 snippets

**下载**: 下面的 `HXLoLi_Studio-1.1.0-x86_64.AppImage`, `chmod +x` 后直接运行, 可用同页的 `SHA256SUMS` 校验; 需要 KDE Plasma 6 (Wayland) 与 glibc ≥ 2.44 (Arch 系滚动发行版), 其它环境见 README 的系统支持

**改名为 HXLoLi Studio**

- 命令 `hxloli-studio`, AppImage `HXLoLi_Studio-<版本>-x86_64.AppImage`, 仓库 [HengXin666/HXLoLi-Studio](https://github.com/HengXin666/HXLoLi-Studio) (旧地址自动跳转)
- 首次启动把 `~/.config/hx-desk-lyrics` 与 `~/.cache/hx-desk-lyrics` 复制到 `hxloli-studio` (旧目录保留), 旧自启动项换成新的; 与博客的桥接端口 47821 不变, 所以先退出旧版本 (1.0.x) 再启动

**写作**

- 托盘菜单, 主窗口侧栏 "写作" 或 `--write` 打开; 在独立进程里按需加载 QtWebEngine, 不写作时播放器与桌面歌词不受影响
- 新建日报一键完成, 新建文章只问类型与标题; 粘贴或拖入图片自动保存并插入链接
- Monaco 编辑器 (VSCode 键位), 文件树, 标签页, 自动保存; 专注模式
- Snippets (VSCode 格式): 输入前缀 Tab / Enter 展开; 自带 `mdBlogBegin` 与 `mdTime`, 可读本 profile 的 snippets 文件与 VSCode 的用户 snippets
- 同步滚动的快速预览 (公式, 代码高亮, 提示块, 博客样式), 一键精确预览真实页面
- 一键发布: 独立 worktree 里建分支, 提交, 开 PR, 检查通过后合并, 给出线上地址; 不碰主检出, 不推 main
- "在 VSCode 中打开" 跳到当前行; 全部可配置 (`~/.config/hxloli-studio/write.json`), 首次使用在设置里选择博客仓库目录

**播放器**

- 媒体键 (MPRIS2): 笔记本的播放/暂停, 上一首, 下一首键可用, 也会出现在 Plasma 的媒体小部件与锁屏上

**自更新**

- AppImage 启动时查最新 Release (一天最多一次), 设置页 "更新" 与托盘有 "检查更新"; 默认只提示, 可选自动下载并安装
- 按 `SHA256SUMS` 校验后原子替换, 文件名带版本号的换成新版本号, 旧文件留一份在同目录 `.old/`, 自启动项跟着改; "立即重启" 切到新版本. 从 1.1.0 起生效, 1.0.x 请手动下载这一次

AppImage 因带上 QtWebEngine 变大约 100 MB; 详见 README 与 [CHANGELOG](https://github.com/HengXin666/HXLoLi-Studio/blob/main/CHANGELOG.md)
