HXLoLi Studio 1.3.4: 写作页的图片用起来同 VSCode: 悬停看图, Ctrl+单击打开, 路径补全, 改名改链接

**下载**: 下面的 `HXLoLi_Studio-1.3.4-x86_64.AppImage`, `chmod +x` 后直接运行, 可用同页的 `SHA256SUMS` 校验. 需要 KDE Plasma 6 (Wayland) 与 glibc ≥ 2.44 (Arch 系滚动发行版), 其它环境见 README 的系统支持

1.3.3 可以在设置里检查更新直接升级

**新功能**

- 文件树鼠标停在图片上: 旁边出缩略图与 `宽 × 高 · 大小`
- 编辑器里鼠标停在 `![](...)` 或 `<img src>` 上: 悬停框显示图片与尺寸
- Ctrl+单击链接: 图片开图片标签, 文档开标签, 网址交给浏览器
- 在 `](` 里输入时补全文章同目录 (及子目录, `../`) 的图片, 文档与文件夹, 图片项带预览
- 文件树改名后按 VSCode 设置 `markdown.updateLinksOnFileMove.enabled` 改其它文档里的链接: `never` (VSCode 默认) 不改, `prompt` 先问, `always` 直接改

详见 [CHANGELOG](https://github.com/HengXin666/HXLoLi-Studio/blob/main/CHANGELOG.md)
