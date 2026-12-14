// 文档与图片落盘: 模板记号展开, 新建日报/文章, 保存粘贴的图片, 路由, 仓库内路径校验
#pragma once

#include "write/write_config.h"

#include <QDateTime>
#include <QMap>
#include <QString>

namespace hxdl::write {

using Tokens = QMap<QString, QString>;

// 日期记号 {YYYY} {MM} {DD} {HH} {mm} {ss} {date} {time}, 按 profile 时区
Tokens dateTokens(const QDateTime &now);
QString expand(QString text, const Tokens &t);
// 标题转文件名: 去掉文件系统与 URL 里麻烦的字符, 空白变 -
QString slugify(const QString &title);
QDateTime nowIn(const Profile &p);

// rel 是相对仓库的路径; 越出仓库返回空
QString resolveInRepo(const Profile &p, const QString &rel);

struct NewPost {
    QString rel;
    int line = 1;
    int column = 1;
    bool existed = false;
    QString error;
};
NewPost createPost(const Profile &p, const QString &kindId, const QString &title);

struct SavedAsset {
    QString rel;     // 相对仓库
    QString link;    // 插入文档的文本
    int cursor = -1; // 插入后光标在 link 里的位置, -1 为末尾
    QString error;
};
SavedAsset saveAsset(const Profile &p, const QString &docRel, const QByteArray &data, const QString &ext,
                     const QString &name);

// 前置元数据的一个标量字段 (title, slug)
QString frontMatterField(const QString &text, const QString &key);
// 文档上线后的路径, 如 /blog/2026/12/13/01_日报; 不属于任何类型返回空
QString routeOf(const Profile &p, const QString &rel, const QString &text);

} // namespace hxdl::write
