HXLoLi Studio 1.3.5: AppImage 带上 fcitx5 输入法插件, fcitx5 用户能在输入框里打中文

**下载**: 下面的 `HXLoLi_Studio-1.3.5-x86_64.AppImage`, `chmod +x` 后直接运行, 可用同页的 `SHA256SUMS` 校验. 需要 KDE Plasma 6 (Wayland) 与 glibc ≥ 2.44 (Arch 系滚动发行版), 其它环境见 README 的系统支持

1.3.4 可以在设置里检查更新直接升级

**修复**

- 之前 Release 包里只有 ibus 与 compose 输入法插件, fcitx5 用户在新建标题, 搜索等输入框里打不了中文; 现在打包时装上 fcitx5-qt, 缺任一输入法插件打包直接失败 (#50)

详见 [CHANGELOG](https://github.com/HengXin666/HXLoLi-Studio/blob/main/CHANGELOG.md)
