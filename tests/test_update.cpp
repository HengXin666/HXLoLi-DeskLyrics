// 自更新: 版本比较, SHA256SUMS 解析, 原地替换, 以及对着本地假 Release (file:// 地址) 走完整流程
#include "update/installer.h"
#include "update/updater.h"
#include "update/version.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

using namespace hxdl;
using namespace hxdl::update;

namespace {

void writeFile(const QString &path, const QByteArray &data) {
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

QByteArray readFile(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// 在 dir 里放一个假 Release: release.json, AppImage 与 SHA256SUMS; badSum 时校验文件写错
QUrl fakeRelease(const QString &dir, const QString &version, const QByteArray &payload, bool badSum = false) {
    const QString asset = appImageAssetName(version);
    writeFile(dir + QLatin1Char('/') + asset, payload);
    const QByteArray sha =
        badSum ? QByteArray(64, 'a') : QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex();
    writeFile(dir + QStringLiteral("/SHA256SUMS"), sha + "  " + asset.toUtf8() + "\n");
    auto entry = [&](const QString &name, qint64 size) {
        return QJsonObject{
            {QStringLiteral("name"), name},
            {QStringLiteral("size"), size},
            {QStringLiteral("browser_download_url"), QUrl::fromLocalFile(dir + QLatin1Char('/') + name).toString()}};
    };
    const QJsonObject rel{
        {QStringLiteral("tag_name"), QStringLiteral("v") + version},
        {QStringLiteral("html_url"), QStringLiteral("https://example.invalid/release")},
        {QStringLiteral("assets"), QJsonArray{entry(asset, payload.size()), entry("SHA256SUMS", 100)}}};
    writeFile(dir + QStringLiteral("/release.json"), QJsonDocument(rel).toJson());
    return QUrl::fromLocalFile(dir + QStringLiteral("/release.json"));
}

} // namespace

class TestUpdate : public QObject {
    Q_OBJECT
private slots:
    void compareVersions_data() {
        QTest::addColumn<QString>("a");
        QTest::addColumn<QString>("b");
        QTest::addColumn<int>("want");
        QTest::newRow("patch") << QString("1.0.1") << QString("1.0.0") << 1;
        QTest::newRow("minor beats patch") << QString("1.1.0") << QString("1.0.9") << 1;
        QTest::newRow("numeric not lexical") << QString("1.10.0") << QString("1.9.0") << 1;
        QTest::newRow("v prefix") << QString("v1.1.0") << QString("1.1.0") << 0;
        QTest::newRow("build ignored") << QString("1.1.0+abc") << QString("1.1.0") << 0;
        QTest::newRow("release beats rc") << QString("1.1.0") << QString("1.1.0-rc.1") << 1;
        QTest::newRow("rc.2 beats rc.1") << QString("1.1.0-rc.2") << QString("1.1.0-rc.1") << 1;
        QTest::newRow("rc.10 beats rc.9") << QString("1.1.0-rc.10") << QString("1.1.0-rc.9") << 1;
        QTest::newRow("alpha before beta") << QString("1.1.0-alpha") << QString("1.1.0-beta") << -1;
        QTest::newRow("longer pre wins") << QString("1.1.0-rc.1.1") << QString("1.1.0-rc.1") << 1;
        QTest::newRow("older") << QString("1.0.1") << QString("1.1.0") << -1;
    }
    void compareVersions() {
        QFETCH(QString, a);
        QFETCH(QString, b);
        QFETCH(int, want);
        const auto va = parseVersion(a), vb = parseVersion(b);
        QVERIFY(va && vb);
        QCOMPARE(update::compareVersions(*va, *vb), want);
        QCOMPARE(update::compareVersions(*vb, *va), -want);
    }
    void rejectsGarbage() {
        for (const char *s : {"", "1.0", "1.0.0.0", "latest", "v", "1.0.x"})
            QVERIFY2(!parseVersion(QString::fromLatin1(s)), s);
        QVERIFY(!isNewer(QStringLiteral("nightly"), QStringLiteral("1.0.0")));
        QVERIFY(isNewer(QStringLiteral("v1.1.0"), QStringLiteral("1.0.1")));
        QVERIFY(!isNewer(QStringLiteral("v1.1.0"), QStringLiteral("1.1.0")));
    }
    void parsesSums() {
        const QByteArray a(64, 'A'), b(64, 'b');
        const auto m = parseSha256Sums(a + "  HXLoLi_Studio-1.1.0-x86_64.AppImage\n" + b + " *SHA256SUMS\r\n" +
                                       "garbage line\n" + QByteArray(63, 'c') + "  short\n\n");
        QCOMPARE(m.size(), 2);
        QCOMPARE(m.value(QStringLiteral("HXLoLi_Studio-1.1.0-x86_64.AppImage")), QByteArray(64, 'a'));
        QCOMPARE(m.value(QStringLiteral("SHA256SUMS")), b);
    }
    void targetNames() {
        QCOMPARE(targetFileName("HXLoLi_Studio-1.1.0-x86_64.AppImage", "1.1.0", "1.2.0"),
                 QStringLiteral("HXLoLi_Studio-1.2.0-x86_64.AppImage"));
        QCOMPARE(targetFileName("studio.AppImage", "1.1.0", "1.2.0"), QStringLiteral("studio.AppImage"));
        QCOMPARE(targetFileName("studio_1.1.0.AppImage", "1.1.0", "1.2.0"), QStringLiteral("studio_1.2.0.AppImage"));
    }

    void installVersionedName() {
        QTemporaryDir tmp;
        const QString cur = tmp.filePath("HXLoLi_Studio-1.1.0-x86_64.AppImage");
        writeFile(cur, "old");
        QDir(tmp.path()).mkpath(".old");
        writeFile(tmp.filePath(".old/HXLoLi_Studio-1.0.9-x86_64.AppImage"), "older");
        writeFile(tmp.filePath(".old/HXLoLi_Music-1.0.1-x86_64.AppImage"), "other app");
        const QString part = tmp.filePath(".new.part");
        writeFile(part, "new");
        const auto r = installAppImage(part, cur, "1.1.0", "1.2.0");
        QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
        QCOMPARE(r.newPath, tmp.filePath("HXLoLi_Studio-1.2.0-x86_64.AppImage"));
        QCOMPARE(readFile(r.newPath), QByteArray("new"));
        QVERIFY(QFileInfo(r.newPath).isExecutable());
        QVERIFY(!QFileInfo::exists(cur));
        QVERIFY(!QFileInfo::exists(part));
        QCOMPARE(readFile(tmp.filePath(".old/HXLoLi_Studio-1.1.0-x86_64.AppImage")), QByteArray("old"));
        QVERIFY(!QFileInfo::exists(tmp.filePath(".old/HXLoLi_Studio-1.0.9-x86_64.AppImage"))); // 只留一份
        QVERIFY(QFileInfo::exists(tmp.filePath(".old/HXLoLi_Music-1.0.1-x86_64.AppImage")));
    }
    void installSameName() {
        QTemporaryDir tmp;
        const QString cur = tmp.filePath("studio.AppImage");
        writeFile(cur, "old");
        const QString part = tmp.filePath(".part");
        writeFile(part, "new");
        const auto r = installAppImage(part, cur, "1.1.0", "1.2.0");
        QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
        QCOMPARE(r.newPath, cur);
        QCOMPARE(readFile(cur), QByteArray("new"));
        QCOMPARE(readFile(tmp.filePath(".old/studio.AppImage")), QByteArray("old"));
    }
    void repointsDesktop() {
        QTemporaryDir tmp;
        const QString d = tmp.filePath("a.desktop"), other = tmp.filePath("b.desktop");
        writeFile(d, "[Desktop Entry]\nExec=\"/apps/S-1.1.0.AppImage\" --hidden\n");
        writeFile(other, "[Desktop Entry]\nExec=firefox\n");
        QCOMPARE(repointDesktopFiles({d, other, tmp.filePath("missing")}, "/apps/S-1.1.0.AppImage",
                                     "/apps/S-1.2.0.AppImage"),
                 1);
        QCOMPARE(readFile(d), QByteArray("[Desktop Entry]\nExec=\"/apps/S-1.2.0.AppImage\" --hidden\n"));
        QCOMPARE(readFile(other), QByteArray("[Desktop Entry]\nExec=firefox\n"));
    }

    void releaseUrlOverride() {
        qputenv("HXLOLI_STUDIO_UPDATE_URL", "file:///tmp/x.json");
        QCOMPARE(Updater::defaultReleaseUrl(), QUrl("file:///tmp/x.json"));
        qunsetenv("HXLOLI_STUDIO_UPDATE_URL");
        QCOMPARE(Updater::defaultReleaseUrl().host(), QStringLiteral("api.github.com"));
    }
    void notAppImage() {
        Updater u({"1.1.0", {}, QUrl("file:///nonexistent"), {}}, {});
        QVERIFY(!u.supported());
        QCOMPARE(u.state(), QStringLiteral("unsupported"));
        QVERIFY(u.message().contains("git"));
        u.check();
        QCOMPARE(u.state(), QStringLiteral("unsupported"));
    }

    void fullFlow() {
        QTemporaryDir rel, apps;
        const QByteArray payload = QByteArray("\x7f"
                                              "ELF fake appimage ") +
                                   QByteArray(300000, 'x');
        const QUrl url = fakeRelease(rel.path(), "1.2.0", payload);
        const QString cur = apps.filePath("HXLoLi_Studio-1.1.0-x86_64.AppImage");
        writeFile(cur, "old build");
        const QString autostart = apps.filePath("autostart.desktop");
        writeFile(autostart, ("Exec=\"" + cur + "\" --hidden\n").toUtf8());

        Updater u({"1.1.0", cur, url, {autostart}}, {});
        int prefSaves = 0;
        connect(&u, &Updater::prefsChanged, this, [&] { ++prefSaves; });
        u.check();
        QTRY_COMPARE(u.state(), QStringLiteral("available"));
        QCOMPARE(u.latest(), QStringLiteral("1.2.0"));
        QVERIFY(u.prefs().lastCheck > 0);
        QVERIFY(prefSaves > 0);
        u.install();
        QTRY_COMPARE_WITH_TIMEOUT(u.state(), QStringLiteral("ready"), 10000);
        const QString next = apps.filePath("HXLoLi_Studio-1.2.0-x86_64.AppImage");
        QCOMPARE(u.installedPath(), next);
        QCOMPARE(readFile(next), payload);
        QVERIFY(QFileInfo(next).isExecutable());
        QCOMPARE(readFile(apps.filePath(".old/HXLoLi_Studio-1.1.0-x86_64.AppImage")), QByteArray("old build"));
        QCOMPARE(readFile(autostart), ("Exec=\"" + next + "\" --hidden\n").toUtf8());
        QCOMPARE(u.progress(), 1.0);
        QVERIFY(QDir(apps.path()).entryList({"*.part"}, QDir::Files | QDir::Hidden).isEmpty());

        QString restartPath;
        connect(&u, &Updater::restartRequested, this, [&](const QString &p) { restartPath = p; });
        u.restart();
        QCOMPARE(restartPath, next);
    }
    void autoInstall() {
        QTemporaryDir rel, apps;
        const QUrl url = fakeRelease(rel.path(), "1.2.0", "payload");
        const QString cur = apps.filePath("studio.AppImage");
        writeFile(cur, "old");
        UpdatePrefs prefs;
        prefs.autoInstall = true;
        Updater u({"1.1.0", cur, url, {}}, prefs);
        u.check();
        QTRY_COMPARE(u.state(), QStringLiteral("ready"));
        QCOMPARE(readFile(cur), QByteArray("payload"));
    }
    void checksumMismatchKeepsOldFile() {
        QTemporaryDir rel, apps;
        const QUrl url = fakeRelease(rel.path(), "1.2.0", "tampered", true);
        const QString cur = apps.filePath("HXLoLi_Studio-1.1.0-x86_64.AppImage");
        writeFile(cur, "old build");
        Updater u({"1.1.0", cur, url, {}}, {});
        u.check();
        QTRY_COMPARE(u.state(), QStringLiteral("available"));
        u.install();
        QTRY_COMPARE(u.state(), QStringLiteral("error"));
        QVERIFY(u.message().contains("校验不符"));
        QCOMPARE(readFile(cur), QByteArray("old build"));
        QCOMPARE(QDir(apps.path()).entryList(QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot),
                 QStringList{"HXLoLi_Studio-1.1.0-x86_64.AppImage"});
    }
    void alreadyLatest() {
        QTemporaryDir rel, apps;
        const QUrl url = fakeRelease(rel.path(), "1.1.0", "same");
        const QString cur = apps.filePath("studio.AppImage");
        writeFile(cur, "old");
        Updater u({"1.1.0", cur, url, {}}, {});
        u.check();
        QTRY_COMPARE(u.state(), QStringLiteral("latest"));
    }
};

QTEST_GUILESS_MAIN(TestUpdate)
#include "test_update.moc"
