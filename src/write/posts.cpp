#include "write/posts.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTimeZone>

namespace hxdl::write {

namespace {

const QString kCursor = QStringLiteral("{cursor}");

// {seq}: 目录里已用的最大两位序号 + 1
QString nextSeq(const QDir &dir) {
    static const QRegularExpression lead(QStringLiteral(R"(^(\d+)[_-])"));
    int top = 0;
    for (const QString &name : dir.entryList(QDir::Files))
        if (const auto m = lead.match(name); m.hasMatch())
            top = std::max(top, m.captured(1).toInt());
    return QStringLiteral("%1").arg(top + 1, 2, 10, QLatin1Char('0'));
}

// once 类型: 文件名模板转正则, {seq} 匹配数字
QRegularExpression filePattern(const QString &file, const Tokens &t) {
    QString re = QRegularExpression::escape(expand(file, t));
    re.replace(QRegularExpression::escape(QStringLiteral("{seq}")), QStringLiteral(R"(\d+)"));
    return QRegularExpression(QStringLiteral("^") + re + QStringLiteral("$"));
}

bool writeNew(const QString &path, const QByteArray &data, QString *err) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit()) {
        *err = f.errorString();
        return false;
    }
    return true;
}

} // namespace

Tokens dateTokens(const QDateTime &now) {
    const auto two = [](int v) { return QStringLiteral("%1").arg(v, 2, 10, QLatin1Char('0')); };
    const QDate d = now.date();
    const QTime t = now.time();
    Tokens out{{QStringLiteral("YYYY"), QString::number(d.year())},
               {QStringLiteral("MM"), two(d.month())},
               {QStringLiteral("DD"), two(d.day())},
               {QStringLiteral("HH"), two(t.hour())},
               {QStringLiteral("mm"), two(t.minute())},
               {QStringLiteral("ss"), two(t.second())}};
    out[QStringLiteral("date")] =
        out[QStringLiteral("YYYY")] + u'-' + out[QStringLiteral("MM")] + u'-' + out[QStringLiteral("DD")];
    out[QStringLiteral("time")] =
        out[QStringLiteral("HH")] + u':' + out[QStringLiteral("mm")] + u':' + out[QStringLiteral("ss")];
    return out;
}

QString expand(QString text, const Tokens &t) {
    for (auto it = t.cbegin(); it != t.cend(); ++it)
        text.replace(u'{' + it.key() + u'}', it.value());
    return text;
}

QString slugify(const QString &title) {
    static const QRegularExpression bad(QStringLiteral(R"([\\/:*?"<>|#%&{}$!'`@^+=\[\]]+)"));
    static const QRegularExpression space(QStringLiteral(R"(\s+)"));
    QString s = title.trimmed();
    s.replace(bad, QString());
    s.replace(space, QStringLiteral("-"));
    return s.isEmpty() ? QStringLiteral("untitled") : s.left(80);
}

QDateTime nowIn(const Profile &p) {
    const QTimeZone tz(p.timezone.toUtf8());
    return tz.isValid() ? QDateTime::currentDateTime(tz) : QDateTime::currentDateTime();
}

QString resolveInRepo(const Profile &p, const QString &rel) {
    if (p.repo.isEmpty() || rel.isEmpty() || QDir::isAbsolutePath(rel))
        return {};
    const QString abs = QDir::cleanPath(p.repo + u'/' + rel);
    return abs.startsWith(p.repo + u'/') ? abs : QString();
}

NewPost createPost(const Profile &p, const QString &kindId, const QString &title) {
    NewPost out;
    const Kind *k = p.kind(kindId);
    if (!k) {
        out.error = QStringLiteral("没有这种内容类型: ") + kindId;
        return out;
    }
    if (p.repo.isEmpty() || !QFileInfo(p.repo).isDir()) {
        out.error = QStringLiteral("先在设置里选择博客仓库目录");
        return out;
    }
    Tokens t = dateTokens(nowIn(p));
    t[QStringLiteral("kind")] = k->label;
    t[QStringLiteral("title")] = expand(k->askTitle ? title.trimmed() : k->title, t);
    if (t[QStringLiteral("title")].isEmpty()) {
        out.error = QStringLiteral("标题不能为空");
        return out;
    }
    t[QStringLiteral("slug")] = slugify(t[QStringLiteral("title")]);
    const QString dirRel = expand(k->dir, t);
    const QString dirAbs = dirRel.isEmpty() ? p.repo : resolveInRepo(p, dirRel);
    const QDir dir(dirAbs);
    if (dirAbs.isEmpty()) {
        out.error = QStringLiteral("目录越出了仓库: ") + dirRel;
        return out;
    }
    if (k->once) {
        const QRegularExpression same = filePattern(k->file, t);
        for (const QString &name : dir.entryList(QDir::Files, QDir::Name))
            if (same.match(name).hasMatch()) {
                out.rel = QDir(p.repo).relativeFilePath(dir.filePath(name));
                out.existed = true;
                return out;
            }
    }
    t[QStringLiteral("seq")] = nextSeq(dir);
    const QString path = dir.filePath(expand(k->file, t));
    if (QFileInfo::exists(path)) {
        out.rel = QDir(p.repo).relativeFilePath(path);
        out.existed = true;
        return out;
    }
    QString body = expand(k->tmpl, t);
    const qsizetype at = body.indexOf(kCursor);
    if (at >= 0) {
        const QString before = body.left(at);
        out.line = int(before.count(u'\n')) + 1;
        out.column = int(at - before.lastIndexOf(u'\n'));
        body.remove(at, kCursor.size());
    }
    if (!writeNew(path, body.toUtf8(), &out.error))
        return out;
    out.rel = QDir(p.repo).relativeFilePath(path);
    return out;
}

SavedAsset saveAsset(const Profile &p, const QString &docRel, const QByteArray &data, const QString &ext,
                     const QString &name) {
    SavedAsset out;
    const QString doc = resolveInRepo(p, docRel);
    const Kind *k = p.kindOf(docRel);
    if (doc.isEmpty() || !k) {
        out.error = QStringLiteral("这个文件不属于任何内容类型, 不知道图片该放哪");
        return out;
    }
    static const QRegularExpression safeExt(QStringLiteral("^[A-Za-z0-9]{1,8}$"));
    const QString e = safeExt.match(ext).hasMatch() ? ext.toLower() : QStringLiteral("png");
    Tokens t = dateTokens(nowIn(p));
    t[QStringLiteral("ext")] = e;
    t[QStringLiteral("name")] = slugify(QFileInfo(name).completeBaseName());
    const QDir docDir = QFileInfo(doc).absoluteDir();
    const QString dirAbs = QDir::cleanPath(docDir.filePath(expand(k->assetDir, t)));
    if (!dirAbs.startsWith(p.repo + u'/')) {
        out.error = QStringLiteral("图片目录越出了仓库");
        return out;
    }
    QString file = QDir(dirAbs).filePath(expand(k->assetName, t));
    // 同一秒粘贴多张
    for (int i = 2; QFileInfo::exists(file); ++i)
        file = QDir(dirAbs).filePath(QFileInfo(expand(k->assetName, t)).completeBaseName() +
                                     QStringLiteral("_%1.").arg(i) + e);
    if (!writeNew(file, data, &out.error))
        return out;
    out.rel = QDir(p.repo).relativeFilePath(file);
    const QString relToDoc = docDir.relativeFilePath(file);
    out.link =
        expand(k->link, {{QStringLiteral("path"), relToDoc}, {QStringLiteral("name"), QFileInfo(file).fileName()}});
    if (const qsizetype at = out.link.indexOf(kCursor); at >= 0) {
        out.cursor = int(at);
        out.link.remove(at, kCursor.size());
    }
    return out;
}

QString frontMatterField(const QString &text, const QString &key) {
    if (!text.startsWith(QLatin1String("---")))
        return {};
    const qsizetype end = text.indexOf(QLatin1String("\n---"), 3);
    if (end < 0)
        return {};
    const QRegularExpression re(QStringLiteral(R"(^%1:\s*(.*?)\s*$)").arg(QRegularExpression::escape(key)),
                                QRegularExpression::MultilineOption);
    QString v = re.match(text.left(end)).captured(1);
    if (v.size() >= 2 && (v.front() == u'"' || v.front() == u'\'') && v.back() == v.front())
        v = v.mid(1, v.size() - 2);
    return v;
}

QString routeOf(const Profile &p, const QString &rel, const QString &text) {
    const Kind *k = p.kindOf(rel);
    if (!k || k->route.isEmpty())
        return {};
    const QString prefix = k->root.isEmpty() ? QString() : k->root + u'/';
    const QString underRoot = rel.startsWith(prefix) ? rel.mid(prefix.size()) : rel;
    const QString noExt = underRoot.left(underRoot.size() - QFileInfo(underRoot).suffix().size() - 1);
    QString slug = frontMatterField(text, QStringLiteral("slug"));
    QString route = k->route;
    if (!slug.isEmpty())
        route = route.contains(QLatin1String("{slug}")) ? route
                                                        : route.left(route.indexOf(u'{')) + QStringLiteral("{slug}");
    if (slug.startsWith(u'/'))
        slug.remove(0, 1);
    return expand(route, {{QStringLiteral("relNoExt"), noExt}, {QStringLiteral("slug"), slug}});
}

} // namespace hxdl::write
