// 改名后改链接: 同 VSCode 的 markdown.updateLinksOnFileMove; 只改指向改名对象的相对链接
#include "write/relink.h"
#include "write/vscode_settings.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace hxdl::write;

namespace {

void put(const QString &path, const QByteArray &text) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(text);
}

QString readAll(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

Profile profileAt(const QString &repo) {
    Profile p;
    p.repo = repo;
    p.tree = {QStringLiteral("blog")};
    return p;
}

} // namespace

class TestWriteRelink : public QObject {
    Q_OBJECT
private slots:
    void modeFollowsVscodeDefault() {
        QCOMPARE(linkUpdateMode({}), QStringLiteral("never"));
        QString err;
        const QJsonObject s = parseJsonc("{ \"markdown.updateLinksOnFileMove.enabled\": \"prompt\", // 注释\n }", &err);
        QCOMPARE(linkUpdateMode(s), QStringLiteral("prompt"));
        QCOMPARE(linkUpdateMode({{QStringLiteral("markdown.updateLinksOnFileMove.enabled"), "always"}}),
                 QStringLiteral("always"));
        QCOMPARE(linkUpdateMode({{QStringLiteral("markdown.updateLinksOnFileMove.enabled"), "bogus"}}),
                 QStringLiteral("never"));
    }

    void renamedImageLinksAreRewritten() {
        QTemporaryDir tmp;
        const QString repo = tmp.path();
        put(repo + "/blog/a/HX_new.png", "png");
        put(repo + "/blog/a/index.md", "![图 ##w700##](HX_old.png)\n"
                                       "|![x ##w800##](./HX_old.png)|\n"
                                       "<img src=\"HX_old.png\" width=\"300\">\n"
                                       "[锚](HX_old.png#top) [别的](HX_older.png) [外链](https://e.com/HX_old.png)\n");
        put(repo + "/blog/b/other.md", "![](../a/HX_old.png)\n");
        put(repo + "/blog/node_modules/x/readme.md", "![](../../a/HX_old.png)\n");

        const Profile p = profileAt(repo);
        const Relink dry = relinkMoved(p, "blog/a/HX_old.png", "blog/a/HX_new.png", true);
        QCOMPARE(dry.links, 5);
        QCOMPARE(dry.docs.size(), 2);
        QVERIFY(readAll(repo + "/blog/a/index.md").contains("](HX_old.png)"));

        const Relink done = relinkMoved(p, "blog/a/HX_old.png", "blog/a/HX_new.png", false);
        QCOMPARE(done.links, 5);
        QCOMPARE(readAll(repo + "/blog/a/index.md"),
                 QStringLiteral("![图 ##w700##](HX_new.png)\n"
                                "|![x ##w800##](./HX_new.png)|\n"
                                "<img src=\"HX_new.png\" width=\"300\">\n"
                                "[锚](HX_new.png#top) [别的](HX_older.png) [外链](https://e.com/HX_old.png)\n"));
        QCOMPARE(readAll(repo + "/blog/b/other.md"), QStringLiteral("![](../a/HX_new.png)\n"));
        QCOMPARE(readAll(repo + "/blog/node_modules/x/readme.md"), QStringLiteral("![](../../a/HX_old.png)\n"));
    }

    void renamedFolderMovesLinksUnderIt() {
        QTemporaryDir tmp;
        const QString repo = tmp.path();
        put(repo + "/blog/post/index.md", "![](img/a.png) ![](<img/b c.png>) ![](imgs/a.png)\n");
        const Relink done = relinkMoved(profileAt(repo), "blog/post/img", "blog/post/pics", false);
        QCOMPARE(done.links, 2);
        QCOMPARE(readAll(repo + "/blog/post/index.md"),
                 QStringLiteral("![](pics/a.png) ![](<pics/b c.png>) ![](imgs/a.png)\n"));
    }
};

QTEST_GUILESS_MAIN(TestWriteRelink)
#include "test_write_relink.moc"
