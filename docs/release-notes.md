HXLoLi Studio 1.3.2: 歌词缓存不再越涨越大, 加载失败时先用本地旧版

**下载**: 下面的 `HXLoLi_Studio-1.3.2-x86_64.AppImage`, `chmod +x` 后直接运行, 可用同页的 `SHA256SUMS` 校验. 需要 KDE Plasma 6 (Wayland) 与 glibc ≥ 2.44 (Arch 系滚动发行版), 其它环境见 README 的系统支持

1.3.1 可以在设置里检查更新直接升级

**修复**

- 歌词缓存每个文件只存一份, 不再随曲库每次部署整份重下; 旧版留下的多份副本在第一次启动时自动收拢, 缓存上限 512 MB, 超出后从最久没用的删起
- 本地有歌词就直接用, 曲库更新后在后台核对远端, 真的变了才下载并换上新歌词; 重复播放不碰网络
- 网络不通时先用本地旧版, 不再直接报加载失败; 本地没有时自动重试 3 次

详见 [CHANGELOG](https://github.com/HengXin666/HXLoLi-Studio/blob/main/CHANGELOG.md)
