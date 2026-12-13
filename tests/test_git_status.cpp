// 写作页的 Git 状态: porcelain v2 的解析, 折成文件树的字母, 主题配色的回退
#include "write/git_status.h"

#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

using namespace hxdl::write;

namespace {

QByteArray git(const QString &dir, const QStringList &args) {
    QProcess p;
    p.setWorkingDirectory(dir);
    p.start(QStringLiteral("git"), args);
    p.waitForFinished();
    if (p.exitCode() != 0)
        qWarning() << args << p.readAllStandardError();
    return p.readAllStandardOutput();
}

void put(const QString &path, const QByteArray &text) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(text);
}

} // namespace

class TestGitStatus : public QObject {
    Q_OBJECT
private slots:
    void parsesEveryRecordKind() {
        const QByteArray z = QByteArrayLiteral("# branch.oid 0123abcd\0# branch.head main\0"
                                               "1 .M N... 100644 100644 100644 aa bb docs/a b.md\0"
                                               "1 A. N... 000000 100644 100644 00 bb docs/new.md\0"
                                               "1 D. N... 100644 000000 000000 aa 00 docs/gone.md\0"
                                               "2 R. N... 100644 100644 100644 aa aa R100 docs/to.md\0docs/from.md\0"
                                               "u UU N... 100644 100644 100644 100644 aa bb cc docs/clash.md\0"
                                               "? docs/fresh.md\0! node_modules/\0");
        const GitStatus s = parsePorcelainV2(z);
        QCOMPARE(s.head, QStringLiteral("0123abcd"));
        const QList<GitEntry> want{{"docs/a b.md", GitMark::Modified},   {"docs/new.md", GitMark::Added},
                                   {"docs/gone.md", GitMark::Deleted},   {"docs/to.md", GitMark::Renamed},
                                   {"docs/clash.md", GitMark::Conflict}, {"docs/fresh.md", GitMark::Untracked},
                                   {"node_modules/", GitMark::Ignored}};
        QCOMPARE(s.entries, want);
    }

    void initialBranchHasNoHead() {
        QVERIFY(parsePorcelainV2(QByteArrayLiteral("# branch.oid (initial)\0? a.md\0")).head.isEmpty());
    }

    void foldsUnderPrefixAndColorsFolders() {
        GitStatus s;
        s.entries = {{"blog/docs/x/a.md", GitMark::Modified},
                     {"blog/docs/x/b.md", GitMark::Untracked},
                     {"blog/docs/y.md", GitMark::Modified},
                     {"blog/build/", GitMark::Ignored},
                     {"other/z.md", GitMark::Deleted}};
        const QJsonObject f = foldStatus(s, QStringLiteral("blog/"));
        QCOMPARE(f["files"].toObject(), (QJsonObject{{"docs/x/a.md", "M"}, {"docs/x/b.md", "U"}, {"docs/y.md", "M"}}));
        // 文件夹取子项里最优先的; 被忽略的目录不往上染色
        QCOMPARE(f["dirs"].toObject(), (QJsonObject{{"docs/x", "U"}, {"docs", "U"}}));
        QCOMPARE(f["under"].toObject(), (QJsonObject{{"build", "I"}}));
    }

    void colorsFollowThemeThenVscodeDefaults() {
        const QJsonObject c = gitColors({{"gitDecoration.modifiedResourceForeground", "#e5c07b"}}, "dark");
        QCOMPARE(c["M"].toString(), QStringLiteral("#e5c07b"));
        QCOMPARE(c["U"].toString(), QStringLiteral("#73C991"));
        QCOMPARE(gitColors({}, "light")["D"].toString(), QStringLiteral("#AD0707"));
    }

    // 真的 git 仓库: 未跟踪, 修改, 删除, 改名, 忽略, 博客目录是仓库的子目录
    void realRepository() {
        QTemporaryDir tmp;
        const QString top = tmp.path();
        git(top, {"init", "-q", "-b", "main"});
        git(top, {"config", "user.email", "t@t"});
        git(top, {"config", "user.name", "t"});
        put(top + "/blog/docs/keep.md", "a\n");
        put(top + "/blog/docs/edit.md", "a\n");
        put(top + "/blog/docs/drop.md", "a\n");
        put(top + "/blog/docs/old.md", "a\n");
        put(top + "/.gitignore", "blog/build/\n");
        git(top, {"add", "-A"});
        git(top, {"commit", "-q", "-m", "init"});
        put(top + "/blog/docs/edit.md", "b\n");
        QFile::remove(top + "/blog/docs/drop.md");
        git(top, {"mv", "blog/docs/old.md", "blog/docs/new.md"});
        put(top + "/blog/docs/fresh.md", "a\n");
        put(top + "/blog/build/out.html", "x");
        const QByteArray z = git(top + "/blog", {"--no-optional-locks", "status", "--porcelain=v2", "-z", "--branch",
                                                 "--untracked-files=all", "--ignored=matching", "--", "."});
        const GitStatus s = parsePorcelainV2(z);
        QCOMPARE(s.head.size(), 40);
        const QJsonObject f = foldStatus(s, QStringLiteral("blog/"));
        QCOMPARE(
            f["files"].toObject(),
            (QJsonObject{{"docs/edit.md", "M"}, {"docs/drop.md", "D"}, {"docs/new.md", "R"}, {"docs/fresh.md", "U"}}));
        QCOMPARE(f["under"].toObject(), (QJsonObject{{"build", "I"}}));
        QCOMPARE(f["dirs"].toObject()["docs"].toString(), QStringLiteral("D"));
    }

    void notARepositoryGivesNothing() {
        QTemporaryDir tmp;
        QVERIFY(parsePorcelainV2(git(tmp.path(), {"status", "--porcelain=v2", "-z"})).entries.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestGitStatus)
#include "test_git_status.moc"
