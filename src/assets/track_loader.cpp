#include "assets/track_loader.h"

#include "assets/fetcher.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QUrl>
#include <algorithm>

namespace hxdl {

namespace {

constexpr int kImageConcurrency = 6;
const QString kCjkFallback = QStringLiteral("/static/music/fonts/NotoSansSC-Regular.ttf");

bool writeFile(const QString &path, const QByteArray &data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(data);
    return f.commit();
}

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

// 一次加载的进度; 阶段按顺序推进, 每个异步回调结束后回到 step()
struct TrackLoader::Job {
    enum class Stage { Detail, Ass, Fonts, Fallback, Inline, Ready, Local, Done };
    proto::Track track;
    Stage stage = Stage::Detail;
    bool cancelled = false;
    QString store;      // files/<tag>
    QString versionDir; // <trackId>/<version>
    std::unique_ptr<Fetcher> fetcher;
    QJsonObject detail;
    QStringList fonts;
    QString fallbackFont;
    TrackAssets assets;
    QStringList pendingImages;
    int imagesInFlight = 0, imagesOk = 0, imagesMissing = 0;

    QString storePath(const QString &rel) const { return store + rel; }
};

TrackLoader::TrackLoader(QString cacheRoot, QStringList localRoots, QObject *parent)
    : QObject(parent), cacheRoot_(std::move(cacheRoot)), localRoots_(std::move(localRoots)),
      nam_(new QNetworkAccessManager(this)) {}

TrackLoader::~TrackLoader() {
    cancel();
}

void TrackLoader::cancel() {
    if (current_)
        current_->cancelled = true;
    current_.reset();
}

void TrackLoader::load(const proto::Track &t) {
    cancel();
    auto job = std::make_shared<Job>();
    job->track = t;
    const QString tag = t.cdnTag.isEmpty() ? QStringLiteral("untagged") : t.cdnTag;
    job->store = cacheRoot_ + QStringLiteral("/files/") + tag;
    job->versionDir = cacheRoot_ + QLatin1Char('/') + t.trackId + QLatin1Char('/') + t.version();
    job->fetcher = std::make_unique<Fetcher>(nam_, t.cdn, localRoots_);
    current_ = job;
    // 本机歌曲: 只要兜底字体, 其余就地用
    if (!t.localAss.isEmpty())
        job->stage = Job::Stage::Fallback;
    qInfo("[loader] %s (%s) %s", qPrintable(t.title), qPrintable(t.trackId), qPrintable(t.version()));
    step(job);
}

void TrackLoader::step(const std::shared_ptr<Job> &job) {
    if (job->cancelled)
        return;
    using Stage = Job::Stage;
    Fetcher *f = job->fetcher.get();
    const proto::Track &t = job->track;
    auto fail = [this, job](const QString &why) {
        qWarning("[loader] %s failed: %s", qPrintable(job->track.trackId), qPrintable(why));
        job->cancelled = true;
        emit failed(job->track.trackId, why);
    };
    // 本地已有就直接用, 否则取下来写进 store 再继续
    auto ensure = [this, job, f, fail](const QString &rel, Stage next, std::function<bool(const QByteArray &)> accept) {
        const QString path = job->storePath(rel);
        if (QFileInfo::exists(path)) {
            job->stage = next;
            step(job);
            return;
        }
        f->get(rel, true, [this, job, rel, path, next, fail, accept](const FetchResult &r) {
            if (job->cancelled)
                return;
            if (!r.ok() || !accept(r.body) || !writeFile(path, r.body)) {
                fail(QStringLiteral("%1: %2").arg(rel, r.error.isEmpty() ? QString::number(r.status) : r.error));
                return;
            }
            qInfo("[loader] got %s (%lld KB, %s)", qPrintable(rel), qlonglong(r.body.size() / 1024),
                  qPrintable(r.source));
            job->stage = next;
            step(job);
        });
    };

    switch (job->stage) {
    case Stage::Detail: {
        const QString rel = QStringLiteral("/static/info/%1.json").arg(t.detailId);
        auto accept = [](const QByteArray &b) { return QJsonDocument::fromJson(b).isObject(); };
        if (!QFileInfo::exists(job->storePath(rel))) {
            ensure(rel, Stage::Detail, accept);
            return;
        }
        QFile df(job->storePath(rel));
        if (!df.open(QIODevice::ReadOnly)) {
            fail(QStringLiteral("cannot read ") + df.fileName());
            return;
        }
        job->detail = QJsonDocument::fromJson(df.readAll()).object();
        job->fonts = t.fonts.isEmpty() ? blogFontList(job->detail) : t.fonts;
        job->stage = Stage::Ass;
        step(job);
        return;
    }
    case Stage::Ass: {
        const QString path = job->storePath(t.assPath);
        if (QFileInfo::exists(path)) {
            job->stage = Stage::Fonts;
            step(job);
            return;
        }
        // 大 ASS 只有 static/cdn/gzip/<去掉 static/>/info-zip.yaml + .gz (同 lyricLoader.ts findGzip)
        const QString dir = QStringLiteral("/static/cdn/gzip/") + t.assPath.mid(int(qstrlen("/static/")));
        f->get(dir + QStringLiteral("/info-zip.yaml"), false,
               [this, job, f, dir, path, fail, ensure](const FetchResult &y) {
                   if (job->cancelled)
                       return;
                   if (y.status == 404) {
                       ensure(job->track.assPath, Stage::Fonts, [](const QByteArray &) { return true; });
                       return;
                   }
                   const auto m = QRegularExpression(QStringLiteral("(?m)^compressedFile:\\s*(.+?)\\s*$"))
                                      .match(QString::fromUtf8(y.body));
                   if (!y.ok() || !m.hasMatch()) {
                       fail(QStringLiteral("info-zip.yaml: %1")
                                .arg(y.error.isEmpty() ? QString::number(y.status) : y.error));
                       return;
                   }
                   QString name = m.captured(1);
                   if (name.startsWith(QLatin1Char('"')) && name.endsWith(QLatin1Char('"')))
                       name = name.mid(1, name.size() - 2);
                   f->get(dir + QLatin1Char('/') + name, true, [this, job, path, fail](const FetchResult &gz) {
                       if (job->cancelled)
                           return;
                       QString err;
                       const QByteArray text = gz.ok() ? gunzip(gz.body, &err) : QByteArray();
                       if (text.isEmpty() || !writeFile(path, text)) {
                           fail(QStringLiteral("ass .gz: %1").arg(err.isEmpty() ? QString::number(gz.status) : err));
                           return;
                       }
                       qInfo("[loader] got %s (gz %lld KB -> %lld KB, %s)", qPrintable(job->track.assPath),
                             qlonglong(gz.body.size() / 1024), qlonglong(text.size() / 1024), qPrintable(gz.source));
                       job->stage = Stage::Fonts;
                       step(job);
                   });
               });
        return;
    }
    case Stage::Fonts: {
        for (const QString &rel : job->fonts) {
            if (!QFileInfo::exists(job->storePath(rel))) {
                ensure(rel, Stage::Fonts, [](const QByteArray &b) { return !b.isEmpty(); });
                return;
            }
        }
        job->stage = Stage::Fallback;
        step(job);
        return;
    }
    case Stage::Fallback: {
        const QString url = t.fallbackFontUrl;
        const QString hash =
            QString::fromLatin1(QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
        job->fallbackFont = cacheRoot_ + QStringLiteral("/default/") + hash + QStringLiteral(".woff2");
        if (QFileInfo::exists(job->fallbackFont) || url.isEmpty()) {
            if (url.isEmpty() && t.localAss.isEmpty()) {
                fail(QStringLiteral("track has no fallbackFontUrl"));
                return;
            }
            if (url.isEmpty())
                job->fallbackFont.clear();
            job->stage = t.localAss.isEmpty() ? Stage::Inline : Stage::Local;
            step(job);
            return;
        }
        f->getUrl(url, [this, job, fail](const FetchResult &r) {
            if (job->cancelled)
                return;
            const bool local = !job->track.localAss.isEmpty();
            if (!r.ok() || !writeFile(job->fallbackFont, r.body)) {
                const QString why = r.error.isEmpty() ? QString::number(r.status) : r.error;
                if (!local) {
                    fail(QStringLiteral("fallback font: %1").arg(why));
                    return;
                }
                qWarning("[loader] fallback font unavailable (%s), local track continues", qPrintable(why));
                job->fallbackFont.clear();
            }
            job->stage = local ? Stage::Local : Stage::Inline;
            step(job);
        });
        return;
    }
    case Stage::Inline: {
        // 内联贴图 (data URI) 直接解码落盘
        const QJsonObject inl = job->detail.value(QLatin1String("assImageData")).toObject();
        for (auto it = inl.begin(); it != inl.end(); ++it) {
            const QString path = job->storePath(resolveAssImagePath(t.assPath, it.key()));
            if (QFileInfo::exists(path))
                continue;
            const QString uri = it.value().toString();
            writeFile(path, QByteArray::fromBase64(uri.mid(uri.indexOf(QLatin1Char(',')) + 1).toLatin1()));
        }
        for (const QJsonValue &v : job->detail.value(QLatin1String("assImages")).toArray()) {
            const QString rel = v.toString();
            if (!inl.contains(rel) && !QFileInfo::exists(job->storePath(resolveAssImagePath(t.assPath, rel))))
                job->pendingImages << rel;
        }
        job->stage = Stage::Ready;
        step(job);
        return;
    }
    case Stage::Ready: {
        // 字体目录: 按博客写入顺序建符号链接, 同名后写覆盖先写; 再放兜底字体
        const QString fontsDir = job->versionDir + QStringLiteral("/fonts");
        QDir(fontsDir).removeRecursively();
        QDir().mkpath(fontsDir);
        for (const QString &rel : job->fonts) {
            const QString link = fontsDir + QLatin1Char('/') + fileName(rel);
            QFile::remove(link);
            QFile::link(job->storePath(rel), link);
        }
        QFile::link(job->fallbackFont, fontsDir + QStringLiteral("/.fallback-default.woff2"));

        TrackAssets &a = job->assets;
        a.trackId = t.trackId;
        a.version = t.version();
        a.assFile = job->storePath(t.assPath);
        a.assDir = QFileInfo(a.assFile).absolutePath();
        a.fontsDir = fontsDir;
        a.workDir = job->versionDir + QStringLiteral("/work");
        a.crop = CropSource::fromDetail(job->detail);
        a.fontCount = int(job->fonts.size());
        job->stage = Stage::Done;
        qInfo("[loader] ready: %d fonts, %lld images to fetch", a.fontCount, qlonglong(job->pendingImages.size()));
        emit ready(a);
        if (job->pendingImages.isEmpty()) {
            emit imagesDone(t.trackId, 0, 0);
            return;
        }
        // 其余贴图后台取, 每到一张写进 assDir, 渲染器下一帧按路径找到 (找不到的不缓存)
        auto pump = std::make_shared<std::function<void()>>();
        *pump = [this, job, f, weak = std::weak_ptr(pump)] {
            const auto pump = weak.lock(); // 只由在途请求持有, 全部结束后释放
            while (!job->cancelled && job->imagesInFlight < kImageConcurrency && !job->pendingImages.isEmpty()) {
                const QString rel = job->pendingImages.takeFirst();
                const QString repo = resolveAssImagePath(job->track.assPath, rel);
                ++job->imagesInFlight;
                f->get(repo, true, [this, job, repo, pump](const FetchResult &r) {
                    --job->imagesInFlight;
                    if (job->cancelled)
                        return;
                    if (r.ok() && writeFile(job->storePath(repo), r.body))
                        ++job->imagesOk;
                    else
                        ++job->imagesMissing;
                    if (job->pendingImages.isEmpty() && job->imagesInFlight == 0) {
                        qInfo("[loader] images: %d ok, %d missing", job->imagesOk, job->imagesMissing);
                        emit imagesDone(job->track.trackId, job->imagesOk, job->imagesMissing);
                        return;
                    }
                    (*pump)();
                });
            }
        };
        (*pump)();
        return;
    }
    case Stage::Local: {
        const QFileInfo ass(t.localAss);
        if (!ass.isFile()) {
            fail(QStringLiteral("local ass missing: ") + t.localAss);
            return;
        }
        // 字体目录: ASS 同目录与其 fonts/ 子目录里的字体文件, 再放兜底字体
        const QString fontsDir = job->versionDir + QStringLiteral("/fonts");
        QDir(fontsDir).removeRecursively();
        QDir().mkpath(fontsDir);
        const QStringList pats{QStringLiteral("*.ttf"), QStringLiteral("*.otf"), QStringLiteral("*.ttc"),
                               QStringLiteral("*.woff2"), QStringLiteral("*.woff")};
        int count = 0;
        for (const QString &dir : {ass.absolutePath(), ass.absolutePath() + QStringLiteral("/fonts")}) {
            for (const QFileInfo &fi : QDir(dir).entryInfoList(pats, QDir::Files)) {
                QFile::link(fi.absoluteFilePath(), fontsDir + QLatin1Char('/') + fi.fileName());
                ++count;
            }
        }
        if (!job->fallbackFont.isEmpty())
            QFile::link(job->fallbackFont, fontsDir + QStringLiteral("/.fallback-default.woff2"));
        TrackAssets &a = job->assets;
        a.trackId = t.trackId;
        a.version = t.version();
        a.assFile = ass.absoluteFilePath();
        a.assDir = ass.absolutePath();
        a.fontsDir = fontsDir;
        a.workDir = job->versionDir + QStringLiteral("/work");
        a.fontCount = count;
        job->stage = Stage::Done;
        qInfo("[loader] local ready: %s, %d fonts", qPrintable(a.assFile), count);
        emit ready(a);
        emit imagesDone(t.trackId, 0, 0);
        return;
    }
    case Stage::Done: return;
    }
}

} // namespace hxdl
