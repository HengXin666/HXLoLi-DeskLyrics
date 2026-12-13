#include "write/entries.h"

#include "write/posts.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace hxdl::write {

namespace {

// 单个文件名: 非空, 不含路径分隔符, 不是 . 或 ..
QString checkName(const QString &name) {
    if (name.isEmpty())
        return QStringLiteral("名称不能为空");
    if (name.contains(u'/') || name.contains(u'\\') || name.contains(QChar(0)))
        return QStringLiteral("名称里不能有 / 或 \\");
    if (name == QLatin1String(".") || name == QLatin1String(".."))
        return QStringLiteral("名称不能是 . 或 ..");
    return {};
}

QString parentOf(const QString &rel) {
    const qsizetype at = rel.lastIndexOf(u'/');
    return at < 0 ? QString() : rel.left(at);
}

} // namespace

EntryResult createEntry(const Profile &p, const QString &parentRel, const QString &rawName, bool dir) {
    QString name = rawName.trimmed();
    if (const QString err = checkName(name); !err.isEmpty())
        return {{}, err};
    if (!dir && QFileInfo(name).suffix().isEmpty())
        name += QStringLiteral(".md");
    const QString parent = resolveInRepo(p, parentRel);
    if (parent.isEmpty() || !QFileInfo(parent).isDir())
        return {{}, QStringLiteral("目录不存在: ") + parentRel};
    const QString rel = parentRel + u'/' + name;
    const QString abs = resolveInRepo(p, rel);
    if (abs.isEmpty())
        return {{}, QStringLiteral("路径越出了仓库")};
    if (QFileInfo::exists(abs))
        return {{}, QStringLiteral("已经有 ") + name};
    if (dir) {
        if (!QDir().mkdir(abs))
            return {{}, QStringLiteral("建不了文件夹 ") + name};
        return {rel, {}};
    }
    QFile f(abs);
    if (!f.open(QIODevice::NewOnly | QIODevice::WriteOnly))
        return {{}, f.errorString()};
    return {rel, {}};
}

EntryResult renameEntry(const Profile &p, const QString &rel, const QString &rawName) {
    const QString name = rawName.trimmed();
    if (const QString err = checkName(name); !err.isEmpty())
        return {{}, err};
    const QString from = resolveInRepo(p, rel);
    if (from.isEmpty() || !QFileInfo::exists(from))
        return {{}, QStringLiteral("找不到 ") + rel};
    const QString parent = parentOf(rel);
    if (parent.isEmpty())
        return {{}, QStringLiteral("文件树的顶层目录在写作设置里改")};
    const QString to = parent + u'/' + name;
    if (to == rel)
        return {rel, {}};
    const QString toAbs = resolveInRepo(p, to);
    if (toAbs.isEmpty())
        return {{}, QStringLiteral("路径越出了仓库")};
    // 只改大小写时目标在大小写不敏感的盘上也 "存在", 那就是它自己
    if (QFileInfo::exists(toAbs) && QFileInfo(toAbs).canonicalFilePath() != QFileInfo(from).canonicalFilePath())
        return {{}, QStringLiteral("已经有 ") + name};
    if (!QDir().rename(from, toAbs))
        return {{}, QStringLiteral("重命名失败")};
    return {to, {}};
}

EntryResult removeEntry(const Profile &p, const QString &rel) {
    const QString abs = resolveInRepo(p, rel);
    if (abs.isEmpty() || !QFileInfo::exists(abs))
        return {{}, QStringLiteral("找不到 ") + rel};
    if (parentOf(rel).isEmpty())
        return {{}, QStringLiteral("文件树的顶层目录在写作设置里改")};
    // 只进回收站, 不做不可恢复的删除
    if (!QFile::moveToTrash(abs))
        return {{}, QStringLiteral("移到回收站失败, 文件还在")};
    return {rel, {}};
}

} // namespace hxdl::write
