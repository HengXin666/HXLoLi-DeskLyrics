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
#include <QTimer>

namespace hxdl {

namespace {

constexpr int kImageConcurrency = 6;
constexpr int kTries = 3;

bool acceptable(const QString &rel, const QByteArray &body) {
    if (rel.endsWith(QLatin1String(".json")))
        return QJsonDocument::fromJson(body).isObject();
    return !body.isEmpty();
}

QString describe(const FetchResult &r) {
    return r.error.isEmpty() ? QString::number(r.status) : r.error;
}

// 远端不通时 Fetcher 退到本机仓库; 已有缓存时这不算核对过远端
bool offline(const FetchResult &r) {
    return r.source == QLatin1String("local");
}

bool writeAtomic(const QString &path, const QByteArray &data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(data);
    return f.commit();
}

} // namespace

// 一次加载的进度; 阶段按顺序推进, 每个异步回调结束后回到 step()
struct TrackLoader::Job {
    enum class Stage { Detail, Ass, Fonts, Fallback, Inline, Ready, Local, Done };
    proto::Track track;
    QString tag;          // 空表示没有 CDN, 不向远端核对
    bool recheck = false; // 核对后重载的这一轮不再核对
    Stage stage = Stage::Detail;
    bool cancelled = false;
    QString trackDir; // tracks/<trackId>/<lyricKey>
    std::unique_ptr<Fetcher> fetcher;
    QJsonObject detail;
    QStringList fonts;
    QString fallbackFont;
    TrackAssets assets;
    QStringList pendingImages;
    QStringList stale; // 先用了本地的, ready 后向远端核对
    bool changed = false;
    int checking = 0;
    int imagesInFlight = 0, imagesOk = 0, imagesMissing = 0;
};

TrackLoader::TrackLoader(QString cacheRoot, QStringList localRoots, QObject *parent, int retryDelayMs,
                         qint64 maxCacheBytes)
    : QObject(parent), cacheRoot_(std::move(cacheRoot)), localRoots_(std::move(localRoots)),
      retryDelayMs_(retryDelayMs), cache_(cacheRoot_ + QStringLiteral("/files"), maxCacheBytes),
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
    start(t, false);
}

void TrackLoader::start(const proto::Track &t, bool recheck) {
    cancel();
    auto job = std::make_shared<Job>();
    job->track = t;
    job->tag = t.cdn.origin.isEmpty() ? QString() : t.cdnTag;
    job->recheck = recheck;
    const QString key = t.lyricKey.isEmpty() ? QStringLiteral("default") : t.lyricKey;
    job->trackDir = cacheRoot_ + QStringLiteral("/tracks/") + t.trackId + QLatin1Char('/') + key;
    job->fetcher = std::make_unique<Fetcher>(nam_, t.cdn, localRoots_);
    current_ = job;
    // 本机歌曲: 只要兜底字体, 其余就地用
    if (!t.localAss.isEmpty())
        job->stage = Job::Stage::Fallback;
    qInfo("[loader] %s (%s) %s%s", qPrintable(t.title), qPrintable(t.trackId), qPrintable(t.version()),
          recheck ? " (remote changed)" : "");
    step(job);
}

void TrackLoader::retry(const std::shared_ptr<Job> &job, int tries, const QString &why, std::function<void()> again,
                        Then then) {
    if (tries <= 1) {
        then(Got::Failed, why);
        return;
    }
    int delay = retryDelayMs_;
    for (int n = kTries - tries; n > 0; --n)
        delay *= 3;
    qInfo("[loader] %s, retry in %d ms", qPrintable(why), delay);
    QTimer::singleShot(delay, this, [job, again = std::move(again)] {
        if (!job->cancelled)
            again();
    });
}

void TrackLoader::store(const std::shared_ptr<Job> &job, const QString &rel, const QString &source,
                        const QByteArray &body, const QString &etag, const QString &remote, Then then) {
    // 本机仓库里的副本不算核对过远端
    const bool remoteCopy = source == QLatin1String("cf") || source == QLatin1String("jsdelivr");
    switch (cache_.put(rel, body, remoteCopy ? job->tag : QString(), etag, remote)) {
    case AssetCache::Put::Failed: then(Got::Failed, QStringLiteral("cannot write ") + cache_.path(rel)); return;
    case AssetCache::Put::Unchanged: then(Got::Unchanged, {}); return;
    case AssetCache::Put::Replaced:
        qInfo("[loader] got %s (%lld KB, %s)", qPrintable(rel), qlonglong(body.size() / 1024), qPrintable(source));
        then(Got::Changed, {});
        return;
    }
}

void TrackLoader::fetchFile(const std::shared_ptr<Job> &job, const QString &rel, int tries, Then then) {
    const bool have = cache_.has(rel);
    const QString etag = have ? cache_.entry(rel).etag : QString();
    job->fetcher->get(
        rel, true,
        [this, job, rel, tries, then, have](const FetchResult &r) {
            if (job->cancelled)
                return;
            if (have && offline(r)) {
                retry(
                    job, tries, rel + QStringLiteral(": remote unreachable"),
                    [this, job, rel, tries, then] { fetchFile(job, rel, tries - 1, then); }, then);
            } else if (r.notModified()) {
                cache_.confirm(rel, job->tag, r.etag);
                then(Got::Unchanged, {});
            } else if (r.ok() && acceptable(rel, r.body)) {
                store(job, rel, r.source, r.body, r.etag, rel, then);
            } else if (r.transient()) {
                retry(
                    job, tries, rel + QStringLiteral(": ") + describe(r),
                    [this, job, rel, tries, then] { fetchFile(job, rel, tries - 1, then); }, then);
            } else {
                then(Got::Failed, rel + QStringLiteral(": ") + describe(r));
            }
        },
        etag);
}

void TrackLoader::fetchAss(const std::shared_ptr<Job> &job, int tries, Then then) {
    const QString assPath = job->track.assPath;
    // 大 ASS 只有 static/cdn/gzip/<去掉 static/>/info-zip.yaml + .gz (同 lyricLoader.ts findGzip)
    const QString dir = QStringLiteral("/static/cdn/gzip/") + assPath.mid(int(qstrlen("/static/")));
    std::function<void()> again = [this, job, tries, then] { fetchAss(job, tries - 1, then); };
    job->fetcher->get(dir + QStringLiteral("/info-zip.yaml"), false, [=, this](const FetchResult &y) {
        if (job->cancelled)
            return;
        if (y.status == 404) {
            fetchFile(job, assPath, tries, then);
            return;
        }
        const auto m =
            QRegularExpression(QStringLiteral("(?m)^compressedFile:\\s*(.+?)\\s*$")).match(QString::fromUtf8(y.body));
        if (!y.ok() || !m.hasMatch()) {
            const QString why = QStringLiteral("info-zip.yaml: ") + describe(y);
            if (y.transient())
                retry(job, tries, why, again, then);
            else
                then(Got::Failed, why);
            return;
        }
        QString name = m.captured(1);
        if (name.startsWith(QLatin1Char('"')) && name.endsWith(QLatin1Char('"')))
            name = name.mid(1, name.size() - 2);
        const QString gzRel = dir + QLatin1Char('/') + name;
        const CacheEntry have = cache_.entry(assPath);
        const QString etag = cache_.has(assPath) && have.remote == gzRel ? have.etag : QString();
        job->fetcher->get(
            gzRel, true,
            [=, this](const FetchResult &gz) {
                if (job->cancelled)
                    return;
                if (cache_.has(assPath) && offline(gz)) {
                    retry(job, tries, QStringLiteral("ass .gz: remote unreachable"), again, then);
                    return;
                }
                if (gz.notModified()) {
                    cache_.confirm(assPath, job->tag, gz.etag);
                    then(Got::Unchanged, {});
                    return;
                }
                QString err;
                const QByteArray text = gz.ok() ? gunzip(gz.body, &err) : QByteArray();
                if (!text.isEmpty()) {
                    store(job, assPath, gz.source, text, gz.etag, gzRel, then);
                    return;
                }
                const QString why = QStringLiteral("ass .gz: ") + (err.isEmpty() ? describe(gz) : err);
                if (gz.transient())
                    retry(job, tries, why, again, then);
                else
                    then(Got::Failed, why);
            },
            etag);
    });
}

void TrackLoader::revalidate(const std::shared_ptr<Job> &job) {
    while (!job->cancelled && job->checking < kImageConcurrency && !job->stale.isEmpty()) {
        const QString rel = job->stale.takeFirst();
        ++job->checking;
        Then next = [this, job, rel](Got g, const QString &why) {
            --job->checking;
            if (job->cancelled)
                return;
            if (g == Got::Changed)
                job->changed = true;
            else if (g == Got::Failed)
                qWarning("[loader] keep local %s: %s", qPrintable(rel), qPrintable(why));
            revalidate(job);
        };
        if (rel == job->track.assPath)
            fetchAss(job, kTries, next);
        else
            fetchFile(job, rel, kTries, next);
    }
    if (job->cancelled || !job->stale.isEmpty() || job->checking > 0)
        return;
    cache_.flush();
    // 有文件换了: 用新文件重走一遍, 再发 ready
    if (job->changed && job == current_)
        start(job->track, true);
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
    // 本地有就先用 (tag 变了的记下来 ready 后核对), 没有才取; 取的失败已含重试
    auto local = [this, job](const QString &rel) {
        if (!cache_.has(rel))
            return false;
        cache_.touch(rel);
        if (!job->tag.isEmpty() && !job->recheck && !cache_.fresh(rel, job->tag) && !job->stale.contains(rel))
            job->stale << rel;
        return true;
    };
    auto advance = [this, job, fail](Stage next) -> Then {
        return [this, job, fail, next](Got g, const QString &why) {
            if (g == Got::Failed) {
                fail(why);
                return;
            }
            job->stage = next;
            step(job);
        };
    };

    switch (job->stage) {
    case Stage::Detail: {
        const QString rel = QStringLiteral("/static/info/%1.json").arg(t.detailId);
        if (!local(rel)) {
            fetchFile(job, rel, kTries, advance(Stage::Detail));
            return;
        }
        QFile df(cache_.path(rel));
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
    case Stage::Ass:
        if (local(t.assPath)) {
            job->stage = Stage::Fonts;
            step(job);
        } else {
            fetchAss(job, kTries, advance(Stage::Fonts));
        }
        return;
    case Stage::Fonts:
        for (const QString &rel : job->fonts) {
            if (!local(rel)) {
                fetchFile(job, rel, kTries, advance(Stage::Fonts));
                return;
            }
        }
        job->stage = Stage::Fallback;
        step(job);
        return;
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
            const bool localTrack = !job->track.localAss.isEmpty();
            if (!r.ok() || !writeAtomic(job->fallbackFont, r.body)) {
                const QString why = describe(r);
                if (!localTrack) {
                    fail(QStringLiteral("fallback font: %1").arg(why));
                    return;
                }
                qWarning("[loader] fallback font unavailable (%s), local track continues", qPrintable(why));
                job->fallbackFont.clear();
            }
            job->stage = localTrack ? Stage::Local : Stage::Inline;
            step(job);
        });
        return;
    }
    case Stage::Inline: {
        // 内联贴图 (data URI) 直接解码落盘
        const QJsonObject inl = job->detail.value(QLatin1String("assImageData")).toObject();
        for (auto it = inl.begin(); it != inl.end(); ++it) {
            const QString rel = resolveAssImagePath(t.assPath, it.key());
            if (cache_.has(rel))
                continue;
            const QString uri = it.value().toString();
            cache_.put(rel, QByteArray::fromBase64(uri.mid(uri.indexOf(QLatin1Char(',')) + 1).toLatin1()), job->tag, {},
                       {});
        }
        for (const QJsonValue &v : job->detail.value(QLatin1String("assImages")).toArray()) {
            const QString rel = v.toString();
            if (!inl.contains(rel) && !local(resolveAssImagePath(t.assPath, rel)))
                job->pendingImages << rel;
        }
        job->stage = Stage::Ready;
        step(job);
        return;
    }
    case Stage::Ready: {
        // 字体目录: 按博客写入顺序建符号链接, 同名后写覆盖先写; 再放兜底字体
        const QString fontsDir = job->trackDir + QStringLiteral("/fonts");
        QDir(fontsDir).removeRecursively();
        QDir().mkpath(fontsDir);
        for (const QString &rel : job->fonts) {
            const QString link = fontsDir + QLatin1Char('/') + rel.section(QLatin1Char('/'), -1);
            QFile::remove(link);
            QFile::link(cache_.path(rel), link);
        }
        QFile::link(job->fallbackFont, fontsDir + QStringLiteral("/.fallback-default.woff2"));

        TrackAssets &a = job->assets;
        a.trackId = t.trackId;
        a.version = t.version();
        a.assFile = cache_.path(t.assPath);
        a.assDir = QFileInfo(a.assFile).absolutePath();
        a.fontsDir = fontsDir;
        a.workDir = job->trackDir + QStringLiteral("/work");
        a.crop = CropSource::fromDetail(job->detail);
        a.fontCount = int(job->fonts.size());
        job->stage = Stage::Done;
        qInfo("[loader] ready: %d fonts, %lld images to fetch, %lld to recheck", a.fontCount,
              qlonglong(job->pendingImages.size()), qlonglong(job->stale.size()));
        cache_.flush();
        emit ready(a);
        revalidate(job);
        if (job->pendingImages.isEmpty()) {
            emit imagesDone(t.trackId, 0, 0);
            return;
        }
        // 其余贴图后台取, 每到一张写进 assDir, 渲染器下一帧按路径找到 (找不到的不缓存)
        auto pump = std::make_shared<std::function<void()>>();
        *pump = [this, job, weak = std::weak_ptr(pump)] {
            const auto pump = weak.lock(); // 只由在途请求持有, 全部结束后释放
            while (!job->cancelled && job->imagesInFlight < kImageConcurrency && !job->pendingImages.isEmpty()) {
                const QString repo = resolveAssImagePath(job->track.assPath, job->pendingImages.takeFirst());
                ++job->imagesInFlight;
                fetchFile(job, repo, 1, [this, job, pump](Got g, const QString &) {
                    --job->imagesInFlight;
                    if (job->cancelled)
                        return;
                    ++(g == Got::Failed ? job->imagesMissing : job->imagesOk);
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
        const QString fontsDir = job->trackDir + QStringLiteral("/fonts");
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
        a.workDir = job->trackDir + QStringLiteral("/work");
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
