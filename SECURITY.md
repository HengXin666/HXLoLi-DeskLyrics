# 安全策略 / Security Policy

## 支持的版本

只有最新的 [Release](https://github.com/HengXin666/HXLoLi-DeskLyrics/releases/latest) 会收到安全修复

| 版本 | 支持 |
| --- | --- |
| 最新的 1.x | ✅ |
| 更早的版本 | ❌ |

## 报告漏洞

请 **不要** 在公开的 Issue 里报告安全问题; 用 GitHub 的私下报告: [Report a vulnerability](https://github.com/HengXin666/HXLoLi-DeskLyrics/security/advisories/new)

请尽量附上: 受影响的版本, 复现步骤, 影响范围; 我会尽快回复, 修复后在 Release 说明里致谢 (除非你希望匿名)

## 值得关注的面

- 本机 WebSocket 服务 (`ws://127.0.0.1:47821`, 接博客网页用) 只监听回环地址
- 从博客曲库下载的歌词, 字体与贴图会交给 libass 与 FreeType 解析
- AppImage 自带第三方库 (Qt, FFmpeg, FreeType, HarfBuzz 等), 它们的漏洞随新版本更新

Please report vulnerabilities privately via [GitHub security advisories](https://github.com/HengXin666/HXLoLi-DeskLyrics/security/advisories/new), not in public issues
