// 博客仓库的 Git 状态: 解析 git status --porcelain=v2 -z, 折成文件树要的 {文件: 字母}, 并给出 VSCode 的 gitDecoration
// 配色
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>

namespace hxdl::write {

// 同 VSCode 资源管理器的字母; 越靠后越优先, 文件夹取子项里最优先的
enum class GitMark : quint8 { None, Ignored, Modified, Renamed, Added, Untracked, Deleted, Conflict };

struct GitEntry {
    QString path; // 相对 Git 顶层; 以 / 结尾的是整个目录 (被忽略的目录)
    GitMark mark = GitMark::None;
    bool operator==(const GitEntry &) const = default;
};

struct GitStatus {
    QString head; // HEAD 的提交, 还没有提交时为空
    QList<GitEntry> entries;
};

// 字母: M A R U D !, 忽略的为 I
QString gitLetter(GitMark m);
// porcelain v2 的一条 XY 状态
GitMark markOf(char x, char y);
GitStatus parsePorcelainV2(const QByteArray &z);
// 给 QML 与网页: {head, files: {rel: 字母}, dirs: {rel: 字母}, under: {目录rel: 字母}}; rel 相对博客仓库,
// prefix 是博客仓库在 Git 顶层里的相对目录 (以 / 结尾或为空), 不在其下的条目丢掉
QJsonObject foldStatus(const GitStatus &s, const QString &prefix);
// 字母到颜色: VSCode 主题的 gitDecoration.*, 没有时用 VSCode 自带的; type 为 light 时用浅色主题的默认值
QJsonObject gitColors(const QJsonObject &themeColors, const QString &type);

} // namespace hxdl::write
