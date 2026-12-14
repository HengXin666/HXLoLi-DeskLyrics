HXLoLi Studio 1.3.3: 写作页能粘贴图片, 文件树列出图片并能打开预览

**下载**: 下面的 `HXLoLi_Studio-1.3.3-x86_64.AppImage`, `chmod +x` 后直接运行, 可用同页的 `SHA256SUMS` 校验. 需要 KDE Plasma 6 (Wayland) 与 glibc ≥ 2.44 (Arch 系滚动发行版), 其它环境见 README 的系统支持

1.3.2 可以在设置里检查更新直接升级

**新功能**

- 写作页粘贴或拖进图片: 存成 `HX_<日期>_<时间>.png` 放在文章旁边, 和博客现有的图片一样; 光标处插入 `![ ##w700##](HX_...png)`, 光标停在描述处, 快速预览立刻显示
- 文件树列出文章旁边的图片, 图标与 Git 状态同文档
- 点图片打开图片标签: 默认适应窗口, 单击切换原始大小, Ctrl+滚轮缩放, 状态栏显示尺寸与文件大小

**修复**

- 写作页粘贴截图没有反应

详见 [CHANGELOG](https://github.com/HengXin666/HXLoLi-Studio/blob/main/CHANGELOG.md)
