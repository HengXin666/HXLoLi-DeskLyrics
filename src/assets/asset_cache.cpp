#include "assets/asset_cache.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <algorithm>

namespace hxdl {

namespace {

const QString kIndex = QStringLiteral("/index.json");

qint64 now() {
    return QDateTime::currentMSecsSinceEpoch();
}

QString sha1Of(const QByteArray &data) {
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha1).toHex());
}

QString sha1OfFile(const QString &path) {
    QFile f(path);
    QCryptographicHash h(QCryptographicHash::Sha1);
    if (!f.open(QIODevice::ReadOnly) || !h.addData(&f))
        return {};
    return QString::fromLatin1(h.result().toHex());
}

bool writeAtomic(const QString &path, const QByteArray &data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(data);
    return f.commit();
}

// 删掉文件后把空出来的上级目录也删掉, 不越过 root
void removeFile(const QString &root, const QString &rel) {
    QFile::remove(root + rel);
    const QString dir = QFileInfo(rel).path();
    if (dir != QLatin1String("/"))
        QDir(root).rmpath(dir.mid(1));
}

QJsonObject toJson(const CacheEntry &e) {
    return {{QStringLiteral("etag"), e.etag},         {QStringLiteral("remote"), e.remote},
            {QStringLiteral("tag"), e.checkedTag},    {QStringLiteral("sha1"), e.sha1},
            {QStringLiteral("size"), double(e.size)}, {QStringLiteral("used"), double(e.usedAt)}};
}

CacheEntry fromJson(const QJsonObject &o) {
    CacheEntry e;
    e.etag = o.value(QLatin1String("etag")).toString();
    e.remote = o.value(QLatin1String("remote")).toString();
    e.checkedTag = o.value(QLatin1String("tag")).toString();
    e.sha1 = o.value(QLatin1String("sha1")).toString();
    e.size = qint64(o.value(QLatin1String("size")).toDouble());
    e.usedAt = qint64(o.value(QLatin1String("used")).toDouble());
    return e;
}

} // namespace

AssetCache::AssetCache(QString dir, qint64 maxBytes) : dir_(std::move(dir)), max_(maxBytes) {
    QFile f(dir_ + kIndex);
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject all = QJsonDocument::fromJson(f.readAll()).object();
        for (auto it = all.begin(); it != all.end(); ++it)
            entries_.insert(it.key(), fromJson(it.value().toObject()));
    }
    reconcile();
}

QString AssetCache::path(const QString &rel) const {
    return dir_ + rel;
}

bool AssetCache::has(const QString &rel) const {
    return entries_.contains(rel) && QFileInfo::exists(path(rel));
}

bool AssetCache::fresh(const QString &rel, const QString &tag) const {
    return has(rel) && !tag.isEmpty() && entries_.value(rel).checkedTag == tag;
}

CacheEntry AssetCache::entry(const QString &rel) const {
    return entries_.value(rel);
}

qint64 AssetCache::totalBytes() const {
    qint64 n = 0;
    for (const CacheEntry &e : entries_)
        n += e.size;
    return n;
}

void AssetCache::touch(const QString &rel) {
    auto it = entries_.find(rel);
    if (it == entries_.end())
        return;
    it->usedAt = now();
    dirty_ = true;
}

void AssetCache::confirm(const QString &rel, const QString &tag, const QString &etag) {
    auto it = entries_.find(rel);
    if (it == entries_.end())
        return;
    it->checkedTag = tag;
    if (!etag.isEmpty())
        it->etag = etag;
    it->usedAt = now();
    save();
}

AssetCache::Put AssetCache::put(const QString &rel, const QByteArray &body, const QString &tag, const QString &etag,
                                const QString &remote) {
    const QString sha = sha1Of(body);
    auto it = entries_.find(rel);
    if (it != entries_.end() && QFileInfo::exists(path(rel))) {
        if (it->sha1.isEmpty())
            it->sha1 = sha1OfFile(path(rel));
        if (it->sha1 == sha) {
            it->checkedTag = tag;
            it->etag = etag;
            it->remote = remote;
            it->usedAt = now();
            save();
            return Put::Unchanged;
        }
    }
    if (!writeAtomic(path(rel), body))
        return Put::Failed;
    entries_.insert(rel, CacheEntry{etag, remote, tag, sha, body.size(), now()});
    prune();
    save();
    return Put::Replaced;
}

void AssetCache::flush() {
    if (dirty_)
        save();
}

void AssetCache::reconcile() {
    QSet<QString> onDisk;
    QDirIterator it(dir_, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const QString rel = it.filePath().mid(dir_.size());
        if (rel == kIndex)
            continue;
        onDisk.insert(rel);
        auto e = entries_.find(rel);
        if (e == entries_.end()) {
            CacheEntry adopted;
            adopted.size = it.fileInfo().size();
            adopted.usedAt = it.fileInfo().lastModified().toMSecsSinceEpoch();
            entries_.insert(rel, adopted);
        } else if (e->size != it.fileInfo().size()) {
            e->size = it.fileInfo().size();
            e->sha1.clear();
        }
    }
    for (auto e = entries_.begin(); e != entries_.end();)
        e = onDisk.contains(e.key()) ? std::next(e) : entries_.erase(e);
    prune();
    save();
}

void AssetCache::prune() {
    qint64 total = totalBytes();
    if (total <= max_)
        return;
    QList<QString> order = entries_.keys();
    std::sort(order.begin(), order.end(),
              [this](const QString &a, const QString &b) { return entries_[a].usedAt < entries_[b].usedAt; });
    // 最新用过的那份即使单个超上限也留着
    for (int i = 0; i + 1 < order.size() && total > max_; ++i) {
        total -= entries_.value(order[i]).size;
        removeFile(dir_, order[i]);
        entries_.remove(order[i]);
    }
}

void AssetCache::save() {
    QJsonObject all;
    for (auto it = entries_.begin(); it != entries_.end(); ++it)
        all.insert(it.key(), toJson(it.value()));
    if (!entries_.isEmpty() || QFileInfo::exists(dir_))
        writeAtomic(dir_ + kIndex, QJsonDocument(all).toJson(QJsonDocument::Compact));
    dirty_ = false;
}

qint64 collapseTagDirs(const QString &filesDir, const QStringList &roots, const QString &playlistDir) {
    static const QRegularExpression tagName(QStringLiteral("^(HX-.+|untagged)$"));
    struct Pick {
        QString path;
        QDateTime mtime;
        QString tag;
    };
    QHash<QString, Pick> newest;
    QStringList tagDirs;
    qint64 dropped = 0;
    for (const QString &root : roots) {
        for (const QFileInfo &d : QDir(root).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
            if (!tagName.match(d.fileName()).hasMatch())
                continue;
            tagDirs << d.absoluteFilePath();
            QDirIterator it(d.absoluteFilePath(), QDir::Files | QDir::Hidden | QDir::NoSymLinks,
                            QDirIterator::Subdirectories);
            while (it.hasNext()) {
                it.next();
                const QFileInfo fi = it.fileInfo();
                dropped += fi.size();
                if (fi.size() == 0)
                    continue;
                const QString rel = fi.absoluteFilePath().mid(d.absoluteFilePath().size());
                auto cur = newest.find(rel);
                if (cur == newest.end() || fi.lastModified() > cur->mtime)
                    newest.insert(rel, Pick{fi.absoluteFilePath(), fi.lastModified(), d.fileName()});
            }
        }
    }
    for (auto it = newest.begin(); it != newest.end(); ++it) {
        const bool playlist = it.key() == QLatin1String("/playlist.json");
        const QString dest =
            playlist ? playlistDir + QLatin1Char('/') + it->tag + QStringLiteral(".json") : filesDir + it.key();
        const QFileInfo have(dest);
        if (have.exists() && have.lastModified() >= it->mtime)
            continue;
        QDir().mkpath(QFileInfo(dest).absolutePath());
        QFile::remove(dest);
        const qint64 size = QFileInfo(it->path).size();
        if (QFile::rename(it->path, dest))
            dropped -= size;
    }
    for (const QString &d : tagDirs)
        QDir(d).removeRecursively();
    for (const QString &root : roots)
        if (root != filesDir)
            QDir().rmdir(root);
    return dropped;
}

void removeTaggedTrackDirs(const QString &cacheRoot) {
    static const QRegularExpression tagged(QStringLiteral("^[^@]+@(HX-.+|untagged|local)?$"));
    for (const QFileInfo &top : QDir(cacheRoot).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
        bool any = false;
        for (const QFileInfo &d : QDir(top.filePath()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (tagged.match(d.fileName()).hasMatch()) {
                QDir(d.filePath()).removeRecursively();
                any = true;
            }
        }
        if (any)
            QDir().rmdir(top.filePath());
    }
}

} // namespace hxdl
