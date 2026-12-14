#include "assets/track_loader.h"

#include <QJsonArray>
#include <QSet>
#include <QUrl>
#include <algorithm>

namespace hxdl {

namespace {

const QString kCjkFallback = QStringLiteral("/static/music/fonts/NotoSansSC-Regular.ttf");

// 绝对 CDN 地址还原成 /static/... (同 AssLyrics.tsx toRel)
QString toRel(const QString &url) {
    const int i = url.indexOf(QLatin1String("/static/"));
    if (i < 0 || !(url.startsWith(QLatin1String("http://")) || url.startsWith(QLatin1String("https://"))))
        return url;
    QString rel = url.mid(i);
    rel = rel.left(rel.indexOf(QLatin1Char('?')) < 0 ? rel.size() : rel.indexOf(QLatin1Char('?')));
    return QUrl::fromPercentEncoding(rel.toUtf8());
}

QString fileName(const QString &rel) {
    return rel.section(QLatin1Char('/'), -1);
}

} // namespace

QString resolveAssImagePath(const QString &assPath, const QString &rel) {
    QStringList parts = assPath.split(QLatin1Char('/'));
    parts.removeLast();
    for (const QString &seg : QString(rel).replace(QLatin1Char('\\'), QLatin1Char('/')).split(QLatin1Char('/'))) {
        if (seg.isEmpty() || seg == QLatin1String("."))
            continue;
        if (seg == QLatin1String(".."))
            parts.removeLast();
        else
            parts << seg;
    }
    const QString joined = parts.join(QLatin1Char('/'));
    return joined.startsWith(QLatin1Char('/')) ? joined : QLatin1Char('/') + joined;
}

QStringList blogFontList(const QJsonObject &detail) {
    QStringList out;
    QSet<QString> seen;
    auto add = [&](const QString &u) {
        const QString rel = toRel(u);
        if (seen.contains(rel))
            return;
        seen.insert(rel);
        out << rel;
    };
    const QJsonObject map = detail.value(QLatin1String("assFontMap")).toObject();
    for (auto it = map.begin(); it != map.end(); ++it)
        add(it.value().toString());
    for (const QJsonValue &v : detail.value(QLatin1String("fonts")).toArray())
        add(v.toString());
    const QString cjkName = fileName(kCjkFallback);
    if (std::none_of(out.begin(), out.end(), [&](const QString &r) { return fileName(r) == cjkName; }))
        add(kCjkFallback);
    return out;
}

} // namespace hxdl
