HXLoLi Studio 1.3.1: 写作页显示 Git 状态, 编辑框能拖窄了

**下载**: 下面的 `HXLoLi_Studio-1.3.1-x86_64.AppImage`, `chmod +x` 后直接运行, 可用同页的 `SHA256SUMS` 校验. 需要 KDE Plasma 6 (Wayland) 与 glibc ≥ 2.44 (Arch 系滚动发行版), 其它环境见 README 的系统支持

1.3.0 可以在设置里检查更新直接升级

**写作页显示 Git 状态, 和 VSCode 一样**

- 文件树里改过的文件变色并标字母: U 未跟踪, A 新增, M 修改, R 改名, D 删除, `!` 冲突; 有改动的文件夹带圆点, 被忽略的变暗; 标签名也跟着变色
- 编辑器左侧行槽标出相对上次提交的改动: 新增绿条, 修改竖条, 删除小三角, 边打字边更新
- 颜色跟随你 VSCode 当前的配色主题, 没有时用 VSCode 的默认颜色
- 博客目录不是 Git 仓库时什么都不显示, 也不报错

**修复**

- 写作页拖分隔条时编辑框只会变宽不会变窄, 会盖住预览

详见 [CHANGELOG](https://github.com/HengXin666/HXLoLi-Studio/blob/main/CHANGELOG.md)
