// 自更新在 GitHub API 限流时改走网页地址: 对着本机假 GitHub (HTTP) 走完整流程
#include "update/github.h"
#include "update/updater.h"
#include "update/version.h"

#include <QCryptographicHash>
#include <QFile>
#include <QHash>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

using namespace hxdl;
using namespace hxdl::update;

namespace {

const QString kAsset = appImageAssetName(QStringLiteral("1.2.0"));

struct Response {
    QByteArray status = "200 OK";
    QByteArray headers;
    QByteArray body;
};

// 只懂一次一个请求的 HTTP/1.1, 每个请求后断开; 记下请求过的 "方法 路径" 与 Authorization
class FakeGitHub : public QObject {
public:
    QHash<QByteArray, Response> routes; // "GET /path" -> 响应
    QStringList seen;
    QByteArray apiAuth;

    FakeGitHub() {
        server_.listen(QHostAddress::LocalHost);
        connect(&server_, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = server_.nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [this, s] { serve(s); });
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
        });
    }
    QUrl url(const QString &path) const {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(server_.serverPort()).arg(path));
    }

private:
    void serve(QTcpSocket *s) {
        QByteArray &buf = pending_[s];
        buf += s->readAll();
        if (!buf.contains("\r\n\r\n"))
            return;
        const QList<QByteArray> lines = buf.left(buf.indexOf("\r\n\r\n")).split('\n');
        pending_.remove(s);
        const QList<QByteArray> first = lines.value(0).trimmed().split(' ');
        const QByteArray key = first.value(0) + ' ' + first.value(1);
        seen << QString::fromUtf8(key);
        for (const QByteArray &l : lines)
            if (l.toLower().startsWith("authorization:") && first.value(1).startsWith("/repos/"))
                apiAuth = l.mid(14).trimmed();
        const Response r = routes.value(key, Response{"404 Not Found", {}, {}});
        QByteArray out = "HTTP/1.1 " + r.status +
                         "\r\nConnection: close\r\nContent-Length: " + QByteArray::number(r.body.size()) + "\r\n" +
                         r.headers + "\r\n";
        if (first.value(0) != "HEAD")
            out += r.body;
        s->write(out);
        s->disconnectFromHost();
    }

    QTcpServer server_;
    QHash<QTcpSocket *, QByteArray> pending_;
};

void writeFile(const QString &path, const QByteArray &data) {
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

QByteArray readFile(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// API 回 403 限流; 网页 latest 跳到 v1.2.0, 下载地址放 AppImage 与 SHA256SUMS
void rateLimitedRelease(FakeGitHub &gh, const QByteArray &payload) {
    gh.routes["GET /repos/o/r/releases/latest"] = {"403 Forbidden", "X-RateLimit-Remaining: 0\r\n", "{}"};
    gh.routes["HEAD /o/r/releases/latest"] = {"302 Found", "Location: /o/r/releases/tag/v1.2.0\r\n", {}};
    gh.routes["HEAD /o/r/releases/tag/v1.2.0"] = {};
    gh.routes["GET /o/r/releases/download/v1.2.0/" + kAsset.toUtf8()] = {"200 OK", {}, payload};
    const QByteArray sha = QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex();
    gh.routes["GET /o/r/releases/download/v1.2.0/SHA256SUMS"] = {"200 OK", {}, sha + "  " + kAsset.toUtf8() + "\n"};
}

} // namespace

class TestUpdateGitHub : public QObject {
    Q_OBJECT
private slots:
    void cleanup() {
        qunsetenv("GITHUB_TOKEN");
        qunsetenv("GH_TOKEN");
    }

    void webUrls() {
        const QUrl api("https://api.github.com/repos/HengXin666/HXLoLi-Studio/releases/latest");
        const QUrl web = webReleaseUrl(api);
        QCOMPARE(web, QUrl("https://github.com/HengXin666/HXLoLi-Studio/releases/latest"));
        QCOMPARE(assetDownloadUrl(web, "v1.2.0", kAsset),
                 QUrl("https://github.com/HengXin666/HXLoLi-Studio/releases/download/v1.2.0/" + kAsset));
        QCOMPARE(tagFromReleaseUrl(QUrl("https://github.com/HengXin666/HXLoLi-Studio/releases/tag/v1.2.0")),
                 QStringLiteral("v1.2.0"));
        QVERIFY(tagFromReleaseUrl(QUrl("https://github.com/HengXin666/HXLoLi-Studio/releases")).isEmpty());
        QVERIFY(webReleaseUrl(QUrl("file:///tmp/release.json")).isEmpty());
        QVERIFY(isRateLimited(403) && isRateLimited(429) && !isRateLimited(404) && !isRateLimited(200));
    }
    void tokenFromEnv() {
        qputenv("GH_TOKEN", "gh");
        QCOMPARE(githubToken(), QByteArray("gh"));
        qputenv("GITHUB_TOKEN", "github");
        QCOMPARE(githubToken(), QByteArray("github"));
    }

    void rateLimitedFallsBackToWeb() {
        qputenv("GITHUB_TOKEN", "secret");
        FakeGitHub gh;
        const QByteArray payload = QByteArray("\x7f"
                                              "ELF fake ") +
                                   QByteArray(200000, 'x');
        rateLimitedRelease(gh, payload);
        QTemporaryDir apps;
        const QString cur = apps.filePath("HXLoLi_Studio-1.1.0-x86_64.AppImage");
        writeFile(cur, "old build");
        Updater u({"1.1.0", cur, gh.url("/repos/o/r/releases/latest"), {}}, {});
        u.check();
        QTRY_COMPARE(u.state(), QStringLiteral("available"));
        QCOMPARE(u.latest(), QStringLiteral("1.2.0"));
        QCOMPARE(gh.apiAuth, QByteArray("Bearer secret"));
        QVERIFY(u.prefs().lastCheck > 0);
        u.install();
        QTRY_COMPARE_WITH_TIMEOUT(u.state(), QStringLiteral("ready"), 10000);
        QCOMPARE(readFile(apps.filePath("HXLoLi_Studio-1.2.0-x86_64.AppImage")), payload);
    }
    void webFallbackFailsWithClearMessage() {
        FakeGitHub gh;
        gh.routes["GET /repos/o/r/releases/latest"] = {"429 Too Many Requests", "Retry-After: 60\r\n", "{}"};
        QTemporaryDir apps;
        const QString cur = apps.filePath("studio.AppImage");
        writeFile(cur, "old");
        Updater u({"1.1.0", cur, gh.url("/repos/o/r/releases/latest"), {}}, {});
        u.check();
        QTRY_COMPARE(u.state(), QStringLiteral("error"));
        QVERIFY2(u.message().contains("访问次数上限") && u.message().contains("GITHUB_TOKEN"), qPrintable(u.message()));
        QVERIFY(gh.seen.contains("HEAD /o/r/releases/latest"));
        QVERIFY(gh.apiAuth.isEmpty());
        QCOMPARE(readFile(cur), QByteArray("old"));
    }
};

QTEST_GUILESS_MAIN(TestUpdateGitHub)
#include "test_update_github.moc"
