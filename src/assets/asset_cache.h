// 曲库文件的本机缓存: 每个仓库相对路径存一份 <dir>/<rel>, index.json 记核对远端用的元数据
#pragma once

#include <QHash>
#include <QString>
#include <QStringList>

namespace hxdl {

struct CacheEntry {
    QString etag;       // 远端给的 ETag, 下次带 If-None-Match
    QString remote;     // 实际下载的远端路径; 大 ASS 存解压后的文本, 这里是 .gz
    QString checkedTag; // 最近一次与远端核对过的 CDN tag; 和当前 tag 不同才需要再核对
    QString sha1;       // 内容哈希 (hex); 空表示还没算过
    qint64 size = 0;
    qint64 usedAt = 0; // 最近使用 (毫秒时间戳), 超上限时按它淘汰
};

class AssetCache {
public:
    static constexpr qint64 kDefaultMaxBytes = 512ll << 20;
    enum class Put { Unchanged, Replaced, Failed };

    // 打开时收拢: 认领索引外的文件, 丢掉文件已不在的条目, 超上限的淘汰
    explicit AssetCache(QString dir, qint64 maxBytes = kDefaultMaxBytes);

    QString path(const QString &rel) const;
    bool has(const QString &rel) const;
    bool fresh(const QString &rel, const QString &tag) const;
    CacheEntry entry(const QString &rel) const;
    qint64 totalBytes() const;

    void touch(const QString &rel);
    // 远端说没变 (304 或同内容): 只记核对过的 tag
    void confirm(const QString &rel, const QString &tag, const QString &etag);
    // 内容与已有的相同时不重写; 变了才原子替换
    Put put(const QString &rel, const QByteArray &body, const QString &tag, const QString &etag, const QString &remote);
    // 写回 index.json (touch 只改内存)
    void flush();

private:
    void reconcile();
    void prune();
    void save();

    QString dir_;
    qint64 max_;
    QHash<QString, CacheEntry> entries_;
    bool dirty_ = false;
};

// 把 <root>/<CDN tag>/<rel> 的旧布局收拢进 filesDir/<rel>: 每个路径留最新的非空一份, 其余删掉;
// 最新的 playlist.json 移成 playlistDir/<tag>.json. roots 里只认 tag 目录, 其它内容不动. 返回删掉的字节数
qint64 collapseTagDirs(const QString &filesDir, const QStringList &roots, const QString &playlistDir);
// 删掉旧布局按 tag 建的歌词渲染目录 <trackId>/<lyricKey>@<tag>, 现在在 tracks/<trackId>/<lyricKey>
void removeTaggedTrackDirs(const QString &cacheRoot);

} // namespace hxdl
