#include "update/version.h"

#include <QRegularExpression>

namespace hxdl::update {

std::optional<SemVer> parseVersion(QString text) {
    static const QRegularExpression re(
        QStringLiteral(R"(^v?(\d+)\.(\d+)\.(\d+)(?:-([0-9A-Za-z.-]+))?(?:\+[0-9A-Za-z.-]+)?$)"));
    const auto m = re.match(text.trimmed());
    if (!m.hasMatch())
        return std::nullopt;
    SemVer v{m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt(), {}};
    if (m.hasCaptured(4) && !m.captured(4).isEmpty())
        v.pre = m.captured(4).split(QLatin1Char('.'));
    return v;
}

int compareVersions(const SemVer &a, const SemVer &b) {
    for (auto [x, y] : {std::pair{a.major, b.major}, {a.minor, b.minor}, {a.patch, b.patch}})
        if (x != y)
            return x < y ? -1 : 1;
    if (a.pre.isEmpty() || b.pre.isEmpty())
        return a.pre.isEmpty() == b.pre.isEmpty() ? 0 : a.pre.isEmpty() ? 1 : -1;
    for (qsizetype i = 0; i < std::min(a.pre.size(), b.pre.size()); ++i) {
        bool na = false, nb = false;
        const qlonglong ia = a.pre[i].toLongLong(&na), ib = b.pre[i].toLongLong(&nb);
        if (na && nb) {
            if (ia != ib)
                return ia < ib ? -1 : 1;
        } else if (na != nb) {
            return na ? -1 : 1; // 数字段比字母段低
        } else if (const int c = a.pre[i].compare(b.pre[i]); c != 0) {
            return c < 0 ? -1 : 1;
        }
    }
    return a.pre.size() == b.pre.size() ? 0 : a.pre.size() < b.pre.size() ? -1 : 1;
}

bool isNewer(const QString &latest, const QString &current) {
    const auto l = parseVersion(latest), c = parseVersion(current);
    return l && c && compareVersions(*l, *c) > 0;
}

QHash<QString, QByteArray> parseSha256Sums(const QByteArray &text) {
    static const QRegularExpression re(QStringLiteral(R"(^([0-9A-Fa-f]{64}) [ *](.+)$)"));
    QHash<QString, QByteArray> out;
    for (const QByteArray &raw : text.split('\n')) {
        const auto m = re.match(QString::fromUtf8(raw).trimmed());
        if (m.hasMatch())
            out.insert(m.captured(2).trimmed(), m.captured(1).toLower().toLatin1());
    }
    return out;
}

QString appImageAssetName(const QString &version) {
    return QStringLiteral("HXLoLi_Studio-%1-x86_64.AppImage").arg(version);
}

QString targetFileName(const QString &currentName, const QString &oldVersion, const QString &newVersion) {
    if (oldVersion.isEmpty())
        return currentName;
    for (const QString &sep : {QStringLiteral("-"), QStringLiteral("_"), QString()}) {
        const QString needle = sep + oldVersion + sep;
        const qsizetype at = currentName.lastIndexOf(needle);
        if (at >= 0)
            return QString(currentName).replace(at, needle.size(), sep + newVersion + sep);
    }
    return currentName;
}

} // namespace hxdl::update
