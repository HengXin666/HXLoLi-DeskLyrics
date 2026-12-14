// Writer 的文件部分: 文件树列目录, 读写文档, 存图片, 图片信息, 右键菜单的新建, 重命名 (按 VSCode 设置改链接) 与删除
#include "write/writer.h"

#include "write/entries.h"
#include "write/git_repo.h"
#include "write/posts.h"
#include "write/relink.h"
#include "write/vscode_settings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QSaveFile>
#include <QUrl>

namespace hxdl::write {

namespace {

bool isDoc(const QFileInfo &f) {
    const QString s = f.suffix().toLower();
    return s == QLatin1String("md") || s == QLatin1String("mdx");
}

// 文件树列出, 点开是图片标签
bool isImage(const QFileInfo &f) {
    static const QStringList kinds{QStringLiteral("png"),  QStringLiteral("jpg"),  QStringLiteral("jpeg"),
                                   QStringLiteral("gif"),  QStringLiteral("webp"), QStringLiteral("svg"),
                                   QStringLiteral("avif"), QStringLiteral("bmp"),  QStringLiteral("ico")};
    return kinds.contains(f.suffix().toLower());
}

double mtimeOf(const QString &abs) {
    return double(QFileInfo(abs).lastModified().toMSecsSinceEpoch());
}

QJsonObject resultOf(const EntryResult &r) {
    if (!r.error.isEmpty())
        return {{QStringLiteral("error"), r.error}};
    return {{QStringLiteral("rel"), r.rel}};
}

} // namespace

QJsonArray Writer::list(const QString &rel) const {
    QJsonArray out;
    if (p_.repo.isEmpty())
        return out;
    if (rel.isEmpty()) {
        for (const QString &t : p_.tree)
            if (QFileInfo(resolveInRepo(p_, t)).isDir())
                out << QJsonObject{
                    {QStringLiteral("name"), t}, {QStringLiteral("rel"), t}, {QStringLiteral("dir"), true}};
        return out;
    }
    const QString abs = resolveInRepo(p_, rel);
    if (abs.isEmpty())
        return out;
    const QFileInfoList entries =
        QDir(abs).entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot, QDir::DirsFirst | QDir::Name);
    for (const QFileInfo &f : entries) {
        if (f.isFile() && !isDoc(f) && !isImage(f))
            continue;
        out << QJsonObject{{QStringLiteral("name"), f.fileName()},
                           {QStringLiteral("rel"), rel + u'/' + f.fileName()},
                           {QStringLiteral("dir"), f.isDir()}};
    }
    return out;
}

QJsonObject Writer::read(const QString &rel) const {
    const QString abs = resolveInRepo(p_, rel);
    const QFileInfo info(abs);
    if (!abs.isEmpty() && isImage(info) && info.isFile())
        return {{QStringLiteral("image"), true},
                {QStringLiteral("url"), QUrl::fromLocalFile(abs).toString()},
                {QStringLiteral("bytes"), double(info.size())},
                {QStringLiteral("mtime"), mtimeOf(abs)}};
    QFile f(abs);
    if (abs.isEmpty() || !f.open(QIODevice::ReadOnly))
        return {{QStringLiteral("error"), QStringLiteral("打不开 ") + rel}};
    return {{QStringLiteral("text"), QString::fromUtf8(f.readAll())},
            {QStringLiteral("mtime"), mtimeOf(abs)},
            {QStringLiteral("dirUrl"), QUrl::fromLocalFile(QFileInfo(abs).absolutePath() + u'/').toString()}};
}

QJsonObject Writer::imageInfo(const QString &rel) const {
    const QString abs = resolveInRepo(p_, rel);
    const QFileInfo info(abs);
    if (abs.isEmpty() || !isImage(info) || !info.isFile())
        return {{QStringLiteral("error"), QStringLiteral("不是图片: ") + rel}};
    const QSize size = QImageReader(abs).size();
    return {{QStringLiteral("url"), QUrl::fromLocalFile(abs).toString()},
            {QStringLiteral("width"), size.isValid() ? size.width() : 0},
            {QStringLiteral("height"), size.isValid() ? size.height() : 0},
            {QStringLiteral("bytes"), double(info.size())},
            {QStringLiteral("mtime"), mtimeOf(abs)}};
}

QJsonObject Writer::gitBase(const QString &rel) const {
    if (resolveInRepo(p_, rel).isEmpty())
        return {};
    const GitRepo::Base b = git_->headText(rel);
    if (!b.ok)
        return {};
    return {{QStringLiteral("text"), QString::fromUtf8(b.text)}};
}

QJsonObject Writer::git() const {
    QJsonObject s = git_->state();
    s[QStringLiteral("colors")] = gitColors(look_.colors, look_.type);
    return s;
}

QJsonObject Writer::stat(const QString &rel) const {
    const QString abs = resolveInRepo(p_, rel);
    return {{QStringLiteral("exists"), !abs.isEmpty() && QFileInfo::exists(abs)},
            {QStringLiteral("mtime"), mtimeOf(abs)}};
}

QJsonObject Writer::write(const QString &rel, const QString &text, double mtime) {
    const QString abs = resolveInRepo(p_, rel);
    if (abs.isEmpty())
        return {{QStringLiteral("error"), QStringLiteral("路径越出了仓库")}};
    // 外部 (VSCode, git) 改过就不覆盖, 交给页面让用户选
    if (mtime > 0 && QFileInfo::exists(abs) && mtimeOf(abs) != mtime)
        return {{QStringLiteral("conflict"), true}, {QStringLiteral("error"), QStringLiteral("文件在外部被修改过")}};
    QSaveFile f(abs);
    const QByteArray data = text.toUtf8();
    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit())
        return {{QStringLiteral("error"), f.errorString()}};
    git_->refresh();
    return {{QStringLiteral("mtime"), mtimeOf(abs)}};
}

QJsonObject Writer::saveAsset(const QString &docRel, const QString &base64, const QString &ext, const QString &name) {
    const SavedAsset r = write::saveAsset(p_, docRel, QByteArray::fromBase64(base64.toLatin1()), ext, name);
    if (!r.error.isEmpty())
        return {{QStringLiteral("error"), r.error}};
    git_->refresh();
    emit treeChanged();
    return {{QStringLiteral("rel"), r.rel}, {QStringLiteral("link"), r.link}, {QStringLiteral("cursor"), r.cursor}};
}

QJsonObject Writer::createEntry(const QString &parentRel, const QString &name, bool dir) {
    const EntryResult r = write::createEntry(p_, parentRel, name, dir);
    if (!r.error.isEmpty())
        emit toast(r.error, true);
    else if (!dir && isDoc(QFileInfo(r.rel)))
        post({{QStringLiteral("type"), QStringLiteral("open")}, {QStringLiteral("rel"), r.rel}});
    else if (!dir && !isImage(QFileInfo(r.rel)))
        emit toast(QStringLiteral("已新建 %1; 文件树只列文档与图片").arg(r.rel), false);
    git_->refresh();
    return resultOf(r);
}

QJsonObject Writer::renameEntry(const QString &rel, const QString &name) {
    const EntryResult r = write::renameEntry(p_, rel, name);
    if (!r.error.isEmpty())
        emit toast(r.error, true);
    else if (r.rel != rel) {
        post({{QStringLiteral("type"), QStringLiteral("moved")},
              {QStringLiteral("from"), rel},
              {QStringLiteral("to"), r.rel}});
        relinkAfterRename(rel, r.rel);
    }
    git_->refresh();
    return resultOf(r);
}

// 同 VSCode 的 markdown.updateLinksOnFileMove.enabled; 没沿用 VSCode 时同它的默认 never
void Writer::relinkAfterRename(const QString &from, const QString &to) {
    QString err;
    const QString mode =
        followVscode() ? linkUpdateMode(readVscodeSettings(vscodeSettings(), &err)) : QStringLiteral("never");
    if (mode == QLatin1String("never"))
        return;
    const Relink found = relinkMoved(p_, from, to, true);
    if (!found.links)
        return;
    if (mode == QLatin1String("prompt"))
        emit askRelink(from, to, found.links, int(found.docs.size()));
    else
        relink(from, to);
}

void Writer::relink(const QString &from, const QString &to) {
    const Relink done = relinkMoved(p_, from, to, false);
    if (!done.links)
        return;
    emit toast(QStringLiteral("已更新 %1 篇文档里的 %2 处链接").arg(done.docs.size()).arg(done.links), false);
    post({{QStringLiteral("type"), QStringLiteral("refresh")}});
    git_->refresh();
}

QJsonObject Writer::removeEntry(const QString &rel) {
    const EntryResult r = write::removeEntry(p_, rel);
    if (!r.error.isEmpty())
        emit toast(r.error, true);
    else {
        post({{QStringLiteral("type"), QStringLiteral("removed")}, {QStringLiteral("rel"), rel}});
        emit toast(QStringLiteral("已移到回收站: ") + rel, false);
        git_->refresh();
    }
    return resultOf(r);
}

} // namespace hxdl::write
