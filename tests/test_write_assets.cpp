// 粘贴图片落盘: 文件名同博客 (HX_时间戳, 与文章同目录), 插入的链接与光标位置, 旧默认链接的换新
#include "write/posts.h"
#include "write/write_config.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>

using namespace hxdl::write;

namespace {

const QString kDoc = QStringLiteral("blog/2026/12/14/01_日报.md");

QByteArray readAll(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// 默认配置里每个类型的 link 换成 link
QJsonObject withLink(QJsonObject cfg, const QString &link) {
    QJsonArray profiles = cfg.value(QStringLiteral("profiles")).toArray();
    QJsonObject p = profiles.at(0).toObject();
    QJsonArray kinds = p.value(QStringLiteral("kinds")).toArray();
    for (qsizetype i = 0; i < kinds.size(); ++i) {
        QJsonObject k = kinds.at(i).toObject();
        k[QStringLiteral("link")] = link;
        kinds[i] = k;
    }
    p[QStringLiteral("kinds")] = kinds;
    profiles[0] = p;
    cfg[QStringLiteral("profiles")] = profiles;
    return cfg;
}

} // namespace

class TestWriteAssets : public QObject {
    Q_OBJECT
private slots:
    void savesNextToDocWithBlogName() {
        QTemporaryDir tmp;
        const Profile p = activeProfile(withRepo(defaultConfig(), tmp.path()));
        const SavedAsset a =
            saveAsset(p, kDoc, QByteArrayLiteral("png-bytes"), QStringLiteral("png"), QStringLiteral("image.png"));
        QVERIFY2(a.error.isEmpty(), qPrintable(a.error));
        static const QRegularExpression name(QStringLiteral(R"(^HX_\d{4}-\d{2}-\d{2}_\d{2}-\d{2}-\d{2}\.png$)"));
        const QString file = QFileInfo(a.rel).fileName();
        QVERIFY2(name.match(file).hasMatch(), qPrintable(file));
        QCOMPARE(QFileInfo(a.rel).path(), QStringLiteral("blog/2026/12/14"));
        QCOMPARE(readAll(tmp.filePath(a.rel)), QByteArrayLiteral("png-bytes"));
        QCOMPARE(a.link, QStringLiteral("![ ##w700##](%1)").arg(file));
        QCOMPARE(a.cursor, 2);
    }

    void sameSecondGetsSuffix() {
        QTemporaryDir tmp;
        const Profile p = activeProfile(withRepo(defaultConfig(), tmp.path()));
        const SavedAsset a = saveAsset(p, kDoc, QByteArrayLiteral("a"), QStringLiteral("jpg"), QStringLiteral("a.jpg"));
        const SavedAsset b = saveAsset(p, kDoc, QByteArrayLiteral("b"), QStringLiteral("jpg"), QStringLiteral("b.jpg"));
        QVERIFY(a.rel != b.rel);
        QCOMPARE(readAll(tmp.filePath(a.rel)), QByteArrayLiteral("a"));
        QCOMPARE(readAll(tmp.filePath(b.rel)), QByteArrayLiteral("b"));
        QVERIFY(b.link.contains(QFileInfo(b.rel).fileName()));
    }

    void oldDefaultLinkUsesCurrentDefault() {
        QTemporaryDir tmp;
        const QJsonObject cfg = withRepo(defaultConfig(), tmp.path());
        const Profile old = activeProfile(withLink(cfg, QStringLiteral("![{name}]({path})")));
        QCOMPARE(old.kinds.at(0).link, QStringLiteral("![{cursor} ##w700##]({path})"));
        const Profile own = activeProfile(withLink(cfg, QStringLiteral("<img src=\"{path}\">")));
        const SavedAsset a =
            saveAsset(own, kDoc, QByteArrayLiteral("x"), QStringLiteral("png"), QStringLiteral("x.png"));
        QCOMPARE(a.link, QStringLiteral("<img src=\"%1\">").arg(QFileInfo(a.rel).fileName()));
        QCOMPARE(a.cursor, -1);
    }
};

QTEST_GUILESS_MAIN(TestWriteAssets)
#include "test_write_assets.moc"
