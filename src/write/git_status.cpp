#include "write/git_status.h"

#include <QJsonArray>

namespace hxdl::write {

QString gitLetter(GitMark m) {
    switch (m) {
    case GitMark::Ignored: return QStringLiteral("I");
    case GitMark::Modified: return QStringLiteral("M");
    case GitMark::Renamed: return QStringLiteral("R");
    case GitMark::Added: return QStringLiteral("A");
    case GitMark::Untracked: return QStringLiteral("U");
    case GitMark::Deleted: return QStringLiteral("D");
    case GitMark::Conflict: return QStringLiteral("!");
    case GitMark::None: break;
    }
    return {};
}

GitMark markOf(char x, char y) {
    // 合并冲突: DD AU UD UA DU AA UU
    if (x == 'U' || y == 'U' || (x == 'A' && y == 'A') || (x == 'D' && y == 'D'))
        return GitMark::Conflict;
    if (x == 'D' || y == 'D')
        return GitMark::Deleted;
    if (x == 'A')
        return GitMark::Added;
    if (x == 'R' || x == 'C')
        return GitMark::Renamed;
    if (x != '.' || y != '.')
        return GitMark::Modified;
    return GitMark::None;
}

GitStatus parsePorcelainV2(const QByteArray &z) {
    GitStatus out;
    const QList<QByteArray> recs = z.split('\0');
    for (qsizetype i = 0; i < recs.size(); ++i) {
        const QByteArray &r = recs[i];
        if (r.size() < 3)
            continue;
        const char kind = r[0];
        if (kind == '#') {
            if (r.startsWith("# branch.oid ") && !r.endsWith("(initial)"))
                out.head = QString::fromLatin1(r.mid(13));
            continue;
        }
        if (kind == '?' || kind == '!') {
            out.entries << GitEntry{QString::fromUtf8(r.mid(2)), kind == '?' ? GitMark::Untracked : GitMark::Ignored};
            continue;
        }
        // 1 XY sub mH mI mW hH hI path; 2 多一个 Xscore, 后面跟原路径; u XY sub m1 m2 m3 mW h1 h2 h3 path
        const int fields = kind == '1' ? 8 : kind == '2' ? 9 : kind == 'u' ? 10 : -1;
        if (fields < 0)
            continue;
        qsizetype at = 0;
        for (int f = 0; f < fields && at >= 0; ++f)
            at = r.indexOf(' ', at + 1);
        if (at < 0)
            continue;
        const GitMark m = kind == 'u' ? GitMark::Conflict : markOf(r[2], r[3]);
        out.entries << GitEntry{QString::fromUtf8(r.mid(at + 1)), m};
        if (kind == '2')
            ++i; // 原路径
    }
    return out;
}

namespace {

void raise(QJsonObject &map, const QString &key, GitMark m) {
    const QString have = map.value(key).toString();
    for (int k = int(m) + 1; k <= int(GitMark::Conflict); ++k)
        if (have == gitLetter(GitMark(k)))
            return;
    map[key] = gitLetter(m);
}

} // namespace

QJsonObject foldStatus(const GitStatus &s, const QString &prefix) {
    QJsonObject files, dirs, under;
    for (const GitEntry &e : s.entries) {
        if (!e.path.startsWith(prefix) || e.mark == GitMark::None)
            continue;
        QString rel = e.path.mid(prefix.size());
        const bool whole = rel.endsWith(u'/');
        if (whole)
            rel.chop(1);
        if (rel.isEmpty())
            continue;
        if (whole)
            under[rel] = gitLetter(e.mark);
        else
            files[rel] = gitLetter(e.mark);
        // 被忽略的不往上染色, 同 VSCode
        if (e.mark == GitMark::Ignored)
            continue;
        for (qsizetype at = whole ? rel.size() : rel.lastIndexOf(u'/'); at > 0; at = rel.lastIndexOf(u'/', at - 1))
            raise(dirs, rel.left(at), e.mark);
    }
    return {{QStringLiteral("head"), s.head},
            {QStringLiteral("files"), files},
            {QStringLiteral("dirs"), dirs},
            {QStringLiteral("under"), under}};
}

QJsonObject gitColors(const QJsonObject &theme, const QString &type) {
    const bool light = type == QLatin1String("light");
    // VSCode git 扩展的默认值 (dark, light)
    struct Row {
        const char *letter, *key, *dark, *light;
    };
    static const Row rows[] = {
        {"M", "gitDecoration.modifiedResourceForeground", "#E2C08D", "#895503"},
        {"A", "gitDecoration.addedResourceForeground", "#81B88B", "#587C0C"},
        {"R", "gitDecoration.renamedResourceForeground", "#73C991", "#007100"},
        {"U", "gitDecoration.untrackedResourceForeground", "#73C991", "#007100"},
        {"D", "gitDecoration.deletedResourceForeground", "#C74E39", "#AD0707"},
        {"!", "gitDecoration.conflictingResourceForeground", "#E4676B", "#AD0707"},
        {"I", "gitDecoration.ignoredResourceForeground", "#8C8C8C", "#8E8E90"},
    };
    QJsonObject out;
    for (const Row &r : rows) {
        const QString v = theme.value(QLatin1String(r.key)).toString();
        out[QLatin1String(r.letter)] = v.startsWith(u'#') ? v : QLatin1String(light ? r.light : r.dark);
    }
    return out;
}

} // namespace hxdl::write
