// 改名后的链接改写: Markdown 链接, 图片与 <img src>; 只改相对路径, 保留 ./ 前缀, 尖括号与 #锚点
#include "write/relink.h"

#include "write/posts.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>

namespace hxdl::write {

namespace {

// 第 2 组是链接目标
const QRegularExpression &linkPattern() {
    static const QRegularExpression re(QStringLiteral(R"((!?\[[^\]\n]*\]\()(<[^>\n]+>|[^)\s]+))"
                                                      R"(|(<img\b[^>\n]*?\bsrc=["'])([^"'\n]+))"));
    return re;
}

bool external(const QString &t) {
    return t.isEmpty() || t.startsWith(u'#') || t.startsWith(u'/') || t.contains(QStringLiteral("://")) ||
           t.startsWith(QStringLiteral("mailto:")) || t.startsWith(QStringLiteral("data:"));
}

// 指向 from 或其下面时返回改指 to 的新目标, 否则为空
QString retarget(const QString &target, const QString &docDir, const QString &from, const QString &to) {
    const bool angle = target.startsWith(u'<') && target.endsWith(u'>');
    const QString raw = angle ? target.mid(1, target.size() - 2) : target;
    if (external(raw))
        return {};
    const qsizetype cut = raw.indexOf(QRegularExpression(QStringLiteral("[#?]")));
    const QString path = cut < 0 ? raw : raw.left(cut);
    const QString tail = cut < 0 ? QString() : raw.mid(cut);
    const QString abs = QDir::cleanPath(docDir + u'/' + QUrl::fromPercentEncoding(path.toUtf8()));
    if (abs != from && !abs.startsWith(from + u'/'))
        return {};
    QString next = QDir(docDir).relativeFilePath(to + abs.mid(from.size()));
    if (raw.startsWith(QStringLiteral("./")) && !next.startsWith(QStringLiteral("../")))
        next.prepend(QStringLiteral("./"));
    if (path.contains(QStringLiteral("%20")))
        next.replace(u' ', QStringLiteral("%20"));
    next += tail;
    return angle || (next.contains(u' ') && !tail.contains(u' ')) ? u'<' + next + u'>' : next;
}

// 改好的全文; 没有指向 from 的链接时返回空
QString rewrite(const QString &text, const QString &docDir, const QString &from, const QString &to, int *count) {
    QString out = text;
    QList<QRegularExpressionMatch> hits;
    for (auto it = linkPattern().globalMatch(text); it.hasNext();)
        hits << it.next();
    for (qsizetype i = hits.size() - 1; i >= 0; --i) {
        const QRegularExpressionMatch &m = hits[i];
        const int g = m.capturedStart(2) >= 0 ? 2 : 4;
        const QString next = retarget(m.captured(g), docDir, from, to);
        if (next.isEmpty())
            continue;
        out.replace(m.capturedStart(g), m.capturedLength(g), next);
        ++*count;
    }
    return *count ? out : QString();
}

} // namespace

QString linkUpdateMode(const QJsonObject &vscodeSettings) {
    const QString v = vscodeSettings.value(QStringLiteral("markdown.updateLinksOnFileMove.enabled")).toString();
    return v == QLatin1String("prompt") || v == QLatin1String("always") ? v : QStringLiteral("never");
}

Relink relinkMoved(const Profile &p, const QString &fromRel, const QString &toRel, bool dryRun) {
    Relink out;
    const QString from = resolveInRepo(p, fromRel);
    const QString to = resolveInRepo(p, toRel);
    if (from.isEmpty() || to.isEmpty())
        return out;
    for (const QString &t : p.tree) {
        const QString dir = resolveInRepo(p, t);
        if (dir.isEmpty())
            continue;
        QDirIterator it(dir, {QStringLiteral("*.md"), QStringLiteral("*.mdx")}, QDir::Files,
                        QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString abs = it.next();
            const QString inTree = u'/' + QDir(dir).relativeFilePath(abs);
            if (inTree.contains(QStringLiteral("/node_modules/")) || inTree.contains(QStringLiteral("/.")))
                continue;
            QFile f(abs);
            if (!f.open(QIODevice::ReadOnly))
                continue;
            int n = 0;
            const QString next = rewrite(QString::fromUtf8(f.readAll()), QFileInfo(abs).absolutePath(), from, to, &n);
            f.close();
            if (!n)
                continue;
            if (!dryRun) {
                QSaveFile s(abs);
                const QByteArray data = next.toUtf8();
                if (!s.open(QIODevice::WriteOnly) || s.write(data) != data.size() || !s.commit())
                    continue;
            }
            out.links += n;
            out.docs << QDir(p.repo).relativeFilePath(abs);
        }
    }
    return out;
}

} // namespace hxdl::write
