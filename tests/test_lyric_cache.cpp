// 歌词缓存: 对着本机假 CDN 走加载, 远端没变不重写, 变了替换, 断网用旧的并重试, 旧布局收拢与淘汰
#include "assets/asset_cache.h"
#include "assets/track_loader.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <sys/stat.h>
#include <zlib.h>

using namespace hxdl;

namespace {

const QString kAss = QStringLiteral("/static/music/a/song.ass");
const QString kYaml = QStringLiteral("/static/cdn/gzip/music/a/song.ass/info-zip.yaml");
const QString kGz = QStringLiteral("/static/cdn/gzip/music/a/song.ass/song.ass.gz");
const QString kDetail = QStringLiteral("/static/info/d1.json");
const QString kFont = QStringLiteral("/static/music/fonts/x.ttf");
const QString kImage = QStringLiteral("/static/music/a/img/p.png");

QByteArray gzip(const QByteArray &in) {
    z_stream zs{};
    deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 16 + MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
    QByteArray out(int(deflateBound(&zs, uLong(in.size()))), Qt::Uninitialized);
    zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(in.constData()));
    zs.avail_in = uInt(in.size());
    zs.next_out = reinterpret_cast<Bytef *>(out.data());
    zs.avail_out = uInt(out.size());
    deflate(&zs, Z_FINISH);
    out.resize(qsizetype(zs.total_out));
    deflateEnd(&zs);
    return out;
}

// 最小的 HTTP/1.1 服务: 按路径回文件与 ETag, 认 If-None-Match; failNext 次请求回 503
class FakeCdn : public QObject {
public:
    struct File {
        QByteArray body;
        QByteArray etag;
    };
    QHash<QString, File> files;
    int failNext = 0;
    int requests = 0, ok200 = 0, notModified = 0, failed = 0;

    FakeCdn() {
        server_.listen(QHostAddress::LocalHost);
        connect(&server_, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = server_.nextPendingConnection())
                connect(s, &QTcpSocket::readyRead, this, [this, s] { serve(s); });
        });
    }
    QString origin() const { return QStringLiteral("http://127.0.0.1:%1").arg(server_.serverPort()); }
    void set(const QString &rel, const QByteArray &body) {
        files[rel] = {body, '"' + QByteArray::number(qHash(body), 16) + '"'};
    }
    void setAss(const QByteArray &text) {
        set(kYaml, "compressedFile: song.ass.gz\n");
        set(kGz, gzip(text));
    }

private:
    void serve(QTcpSocket *s) {
        buf_[s] += s->readAll();
        if (!buf_[s].contains("\r\n\r\n"))
            return;
        const QList<QByteArray> lines = buf_.take(s).split('\n');
        QString path = QUrl::fromPercentEncoding(lines.first().split(' ').value(1));
        path = path.left(path.indexOf(QLatin1Char('?')) < 0 ? path.size() : path.indexOf(QLatin1Char('?')));
        QByteArray inm;
        for (const QByteArray &l : lines)
            if (l.toLower().startsWith("if-none-match:"))
                inm = l.mid(l.indexOf(':') + 1).trimmed();
        ++requests;
        QByteArray head, body;
        if (failNext > 0) {
            --failNext;
            ++failed;
            head = "HTTP/1.1 503 Service Unavailable\r\n";
        } else if (!files.contains(path)) {
            head = "HTTP/1.1 404 Not Found\r\n";
        } else if (!inm.isEmpty() && inm == files[path].etag) {
            ++notModified;
            head = "HTTP/1.1 304 Not Modified\r\nETag: " + files[path].etag + "\r\n";
        } else {
            ++ok200;
            body = files[path].body;
            head = "HTTP/1.1 200 OK\r\nETag: " + files[path].etag + "\r\n";
        }
        s->write(head + "Content-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
        s->disconnectFromHost();
        connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
    }

    QTcpServer server_;
    QHash<QTcpSocket *, QByteArray> buf_;
};

QByteArray readFile(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void writeFile(const QString &path, const QByteArray &data, int ageSec = 0) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
    f.close();
    if (ageSec)
        QVERIFY(f.open(QIODevice::ReadWrite) &&
                f.setFileTime(QDateTime::currentDateTime().addSecs(-ageSec), QFileDevice::FileModificationTime));
}

ino_t inode(const QString &path) {
    struct stat st{};
    return ::stat(QFile::encodeName(path).constData(), &st) == 0 ? st.st_ino : 0;
}

qint64 treeBytes(const QString &dir) {
    qint64 n = 0;
    QDirIterator it(dir, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        n += it.fileInfo().size();
    }
    return n;
}

QString checkedTag(const QString &root, const QString &rel) {
    const QJsonObject idx = QJsonDocument::fromJson(readFile(root + QStringLiteral("/files/index.json"))).object();
    return idx.value(rel).toObject().value(QLatin1String("tag")).toString();
}

} // namespace

class TestLyricCache : public QObject {
    Q_OBJECT

    FakeCdn *cdn_ = nullptr;
    QTemporaryDir *tmp_ = nullptr;

    QString root() const { return tmp_->filePath(QStringLiteral("cache")); }

    proto::Track track(const QString &tag) const {
        proto::Track t;
        t.trackId = QStringLiteral("t1");
        t.lyricKey = QStringLiteral("default");
        t.detailId = QStringLiteral("d1");
        t.title = QStringLiteral("song");
        t.assPath = kAss;
        t.cdnTag = tag;
        t.cdn.origin = cdn_->origin();
        t.cdn.query = QStringLiteral("?v=") + tag;
        t.fonts = {kFont};
        t.fallbackFontUrl = cdn_->origin() + QStringLiteral("/default.woff2");
        return t;
    }

    // 加载一次, 等到 ready 或 failed; 返回收到 ready 的次数
    int loadAndWait(TrackLoader &loader, const proto::Track &t) {
        QSignalSpy ready(&loader, &TrackLoader::ready);
        QSignalSpy failed(&loader, &TrackLoader::failed);
        loader.load(t);
        [&] { QTRY_VERIFY_WITH_TIMEOUT(ready.count() > 0 || failed.count() > 0, 10000); }();
        return int(ready.count());
    }

private slots:
    void init() {
        cdn_ = new FakeCdn;
        tmp_ = new QTemporaryDir;
        cdn_->set(kDetail, R"({"assImages":["img/p.png"]})");
        cdn_->set(kFont, "font-bytes");
        cdn_->set(kImage, "png-bytes");
        cdn_->set(QStringLiteral("/default.woff2"), "fallback");
        cdn_->setAss("[Script Info]\nv1\n");
    }
    void cleanup() {
        delete tmp_;
        delete cdn_;
    }

    void repeatedPlaysDoNotGrowOrRefetch() {
        TrackLoader loader(root(), {}, nullptr, 10);
        QCOMPARE(loadAndWait(loader, track("T1")), 1);
        QCOMPARE(readFile(root() + "/files" + kAss), QByteArray("[Script Info]\nv1\n"));
        QTRY_COMPARE(cdn_->ok200, 6); // detail, yaml, gz, font, fallback, image
        const qint64 size = treeBytes(root());
        const int requests = cdn_->requests;
        for (int i = 0; i < 5; ++i) {
            TrackLoader again(root(), {}, nullptr, 10);
            QSignalSpy ready(&again, &TrackLoader::ready);
            again.load(track("T1"));
            QCOMPARE(ready.count(), 1); // 全在本地, 同步就绪
        }
        QTest::qWait(100);
        QCOMPARE(cdn_->requests, requests);
        QCOMPARE(treeBytes(root()), size);
    }

    void unchangedRemoteIsNotRewritten() {
        {
            TrackLoader loader(root(), {}, nullptr, 10);
            loadAndWait(loader, track("T1"));
            QTRY_COMPARE(checkedTag(root(), kImage), QStringLiteral("T1"));
        }
        const ino_t before = inode(root() + "/files" + kAss);
        TrackLoader loader(root(), {}, nullptr, 10);
        QSignalSpy ready(&loader, &TrackLoader::ready);
        loader.load(track("T2"));
        QCOMPARE(ready.count(), 1); // 本地的先用
        QTRY_COMPARE(checkedTag(root(), kAss), QStringLiteral("T2"));
        QTRY_COMPARE(checkedTag(root(), kImage), QStringLiteral("T2"));
        QCOMPARE(cdn_->notModified, 4); // detail, gz, font, image 都是 304
        QCOMPARE(inode(root() + "/files" + kAss), before);
        QTest::qWait(50);
        QCOMPARE(ready.count(), 1); // 没变不重发
    }

    void changedRemoteReplacesAndReloads() {
        {
            TrackLoader loader(root(), {}, nullptr, 10);
            loadAndWait(loader, track("T1"));
        }
        cdn_->setAss("[Script Info]\nv2\n");
        TrackLoader loader(root(), {}, nullptr, 10);
        QSignalSpy ready(&loader, &TrackLoader::ready);
        loader.load(track("T2"));
        QCOMPARE(ready.count(), 1);
        QCOMPARE(readFile(root() + "/files" + kAss), QByteArray("[Script Info]\nv1\n"));
        QTRY_COMPARE(ready.count(), 2);
        QCOMPARE(readFile(root() + "/files" + kAss), QByteArray("[Script Info]\nv2\n"));
        QCOMPARE(ready.last().first().value<TrackAssets>().assFile, root() + "/files" + kAss);
        QDirIterator leftovers(root() + "/files", {"*.ass.*"}, QDir::Files | QDir::Hidden,
                               QDirIterator::Subdirectories);
        QVERIFY(!leftovers.hasNext()); // 原子替换, 不留临时文件
    }

    void networkFailureServesLocalAndRetries() {
        {
            TrackLoader loader(root(), {}, nullptr, 10);
            loadAndWait(loader, track("T1"));
        }
        // 第一次核对失败, 重试成功
        cdn_->failNext = 1;
        {
            TrackLoader loader(root(), {}, nullptr, 10);
            QSignalSpy ready(&loader, &TrackLoader::ready);
            QSignalSpy failed(&loader, &TrackLoader::failed);
            loader.load(track("T2"));
            QCOMPARE(ready.count(), 1);
            QTRY_COMPARE(checkedTag(root(), kImage), QStringLiteral("T2"));
            QCOMPARE(cdn_->failed, 1);
            QCOMPARE(failed.count(), 0);
        }
        // 远端一直不通: 旧的照用, 不报错, 下次再核对; 本机仓库里不同的副本不算远端
        cdn_->failNext = 1000;
        const QByteArray detail = readFile(root() + "/files" + kDetail);
        writeFile(tmp_->filePath("repo") + kDetail, R"({"assImages":[],"repo":1})");
        TrackLoader loader(root(), {tmp_->filePath("repo")}, nullptr, 10);
        QSignalSpy ready(&loader, &TrackLoader::ready);
        QSignalSpy failed(&loader, &TrackLoader::failed);
        loader.load(track("T3"));
        QCOMPARE(ready.count(), 1);
        QTRY_COMPARE(cdn_->failed, 1 + 4 * 3); // 4 份各试 3 次
        QTest::qWait(50);
        QCOMPARE(failed.count(), 0);
        QCOMPARE(readFile(root() + "/files" + kAss), QByteArray("[Script Info]\nv1\n"));
        QCOMPARE(readFile(root() + "/files" + kDetail), detail);
        QCOMPARE(ready.count(), 1);
        QCOMPARE(checkedTag(root(), kAss), QStringLiteral("T2"));
    }

    void failureWithoutLocalThenRetrySucceeds() {
        TrackLoader loader(root(), {}, nullptr, 10);
        cdn_->failNext = 1000;
        QSignalSpy failed(&loader, &TrackLoader::failed);
        QCOMPARE(loadAndWait(loader, track("T1")), 0);
        QCOMPARE(failed.count(), 1);
        QCOMPARE(cdn_->failed, 3); // 有限次重试
        cdn_->failNext = 2;        // 下一次加载: 前两次失败, 第三次成功
        QCOMPARE(loadAndWait(loader, track("T1")), 1);
        QCOMPARE(readFile(root() + "/files" + kAss), QByteArray("[Script Info]\nv1\n"));
    }

    void collapseKeepsNewestAndPrunes() {
        const QString files = root() + "/files";
        const QString legacy = tmp_->filePath("legacy/files");
        writeFile(legacy + "/HX-1/static/a.ass", "old", 3000);
        writeFile(legacy + "/HX-1/playlist.json", "[1]", 3000);
        writeFile(files + "/HX-2/static/a.ass", "new", 100);
        writeFile(files + "/HX-2/static/b.ttf", "font", 100);
        writeFile(files + "/HX-2/playlist.json", "[2]", 100);
        writeFile(legacy + "/../covers/c.png", "cover");
        writeFile(root() + "/t1/default@HX-1/fonts/x", "link");
        writeFile(root() + "/write-worktrees/main/f", "keep");

        QVERIFY(collapseTagDirs(files, {files, legacy}, root() + "/playlist") > 0);
        removeTaggedTrackDirs(root());
        QCOMPARE(readFile(files + "/static/a.ass"), QByteArray("new"));
        QCOMPARE(readFile(files + "/static/b.ttf"), QByteArray("font"));
        QCOMPARE(readFile(root() + "/playlist/HX-2.json"), QByteArray("[2]"));
        QVERIFY(!QFileInfo::exists(files + "/HX-2"));
        QVERIFY(!QFileInfo::exists(legacy));
        QVERIFY(QFileInfo::exists(tmp_->filePath("legacy/covers/c.png")));
        QVERIFY(!QFileInfo::exists(root() + "/t1"));
        QVERIFY(QFileInfo::exists(root() + "/write-worktrees/main/f"));
        // 再跑一次什么也不做
        QCOMPARE(collapseTagDirs(files, {files, legacy}, root() + "/playlist"), 0);

        // 认领旧文件, 超上限从最久没用的删起
        writeFile(files + "/static/old.png", QByteArray(45, 'x'), 5000);
        AssetCache cache(files, 50);
        QVERIFY(!QFileInfo::exists(files + "/static/old.png"));
        QVERIFY(cache.has("/static/a.ass"));
        QCOMPARE(cache.put("/static/a.ass", "new", "T", "\"e\"", "/static/a.ass"), AssetCache::Put::Unchanged);
        QCOMPARE(cache.put("/static/c.bin", QByteArray(45, 'y'), "T", {}, {}), AssetCache::Put::Replaced);
        QVERIFY(cache.totalBytes() <= 50);
        QVERIFY(cache.has("/static/c.bin"));
        QVERIFY(!QFileInfo::exists(files + "/static/b.ttf"));
    }
};

QTEST_GUILESS_MAIN(TestLyricCache)
#include "test_lyric_cache.moc"
