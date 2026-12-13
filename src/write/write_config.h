// 写作窗口的配置: ~/.config/hxloli-studio/write.json, 一个或多个博客 profile; 只有这里读写该文件
#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

namespace hxdl::write {

// 一种内容 (日报, 文章): 放在哪, 叫什么, 从什么模板建, 图片放哪, 上线后的路由
struct Kind {
    QString id;
    QString label;
    bool askTitle = true;
    bool once = false; // 同一目录已有同类文件就打开它 (每天一篇的日报)
    QString title;     // 不问标题时的标题模板
    QString dir;       // 相对仓库, 可含日期记号
    QString file;      // 文件名模板, {seq} 是目录里下一个空闲的两位序号
    QString tmpl;      // 新文件内容, {cursor} 是光标位置
    QString assetDir;  // 相对文档所在目录, 空为同目录
    QString assetName; // 图片文件名模板, {ext} 是扩展名
    QString link;      // 插入的链接, {path} 相对文档, {name} 文件名
    QString root;      // 路由从这个目录算起
    QString route;     // {relNoExt} 是相对 root 去掉扩展名的路径, {slug} 是前置元数据的 slug
};

struct Publish {
    QString remote = QStringLiteral("origin");
    QString base = QStringLiteral("main");
    QString branch;
    QString commitTitle;
    QString prTitle;
    QString prBody;
    QString check;                          // 发布前检查, 在 worktree 里跑, 空为不检查
    QStringList checkLinks;                 // 从主检出软链进 worktree 的目录 (如 node_modules)
    QString merge = QStringLiteral("auto"); // auto 检查通过后合并 | now 立即合并 | manual 只开 PR
    QString mergeMethod = QStringLiteral("squash");
    QString liveUrl;
    QString deployWorkflow; // 合入后等它跑完再报上线, 空为不等
};

struct ExactConfig {
    QString command;
    int port = 3000;
    QString url;
};

struct ExternalEditor {
    QString command = QStringLiteral("code");
    QStringList args;
    QString workspace; // 空为仓库下第一个 .code-workspace, 没有就用仓库目录
};

// 写作编辑器的 snippets 从哪里来 (VSCode 格式), 见 write/snippets.h
struct SnippetConfig {
    bool builtin = false; // HXLoLi 内置的 mdBlogBegin, mdTime
    QString file;         // 本 profile 的 snippets 文件, 空为 ~/.config/hxloli-studio/snippets/<id>.code-snippets
    bool vscode = false;  // 也读 VSCode 用户目录里的 markdown.json, mdx.json 与 *.code-snippets
    QString vscodeDir = QStringLiteral("~/.config/Code/User/snippets");
};

struct Profile {
    QString id;
    QString name;
    QString repo;
    QString timezone;
    QStringList tree; // 文件树显示的目录, 相对仓库
    QStringList css;  // 快速预览额外加载的样式, 相对仓库
    QList<Kind> kinds;
    Publish publish;
    ExactConfig exact;
    ExternalEditor editor;
    SnippetConfig snippets;

    const Kind *kind(const QString &id) const;
    // 文档所属的内容类型: 先按 dir 模板匹配, 再按 root 前缀
    const Kind *kindOf(const QString &rel) const;
};

QString configPath();
// 开头的 ~ 换成主目录
QString expandHome(const QString &path);
// 没有文件时返回带默认 HXLoLi profile 的配置
QJsonObject loadConfig();
// 校验后写入 (临时文件 + rename), 失败返回原因
QString saveConfig(const QJsonObject &cfg);
QJsonObject defaultConfig();
// 当前 profile; 缺的字段用默认值补
Profile activeProfile(const QJsonObject &cfg);
// 只改当前 profile 的仓库路径
QJsonObject withRepo(QJsonObject cfg, const QString &repo);

} // namespace hxdl::write
