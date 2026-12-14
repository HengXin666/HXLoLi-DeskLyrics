// 一份歌词的资源: ASS, 字体 (与博客写进 Worker 的同一组文件), 贴图, 裁剪包围盒.
// 落盘在 ~/.cache/hxloli-studio: files/<仓库相对路径> 每个文件一份 (见 asset_cache.h), tracks/<trackId>/<lyricKey>/
// 放字体目录与 fonts.conf. 本地有就先用; CDN tag 变了才在后台向远端核对, 内容变了才替换并重新发 ready
#pragma once

#include "assets/asset_cache.h"
#include "bridge/protocol.h"
#include "lyrics/crop.h"

#include <QObject>
#include <functional>
#include <memory>

class QNetworkAccessManager;

namespace hxdl {

struct TrackAssets {
    QString trackId;
    QString version;
    QString assFile;  // 解压后的 .ass
    QString assDir;   // 渲染线程的工作目录: ASS 里 \1img 的相对路径从这里找
    QString fontsDir; // 含 .fallback-default.woff2
    QString workDir;  // fonts.conf 与 fontconfig 缓存
    CropSource crop;
    int fontCount = 0;
};

class TrackLoader : public QObject {
    Q_OBJECT
public:
    // retryDelayMs: 网络失败后第 n 次重试前等 retryDelayMs * 3^(n-1)
    TrackLoader(QString cacheRoot, QStringList localRoots, QObject *parent = nullptr, int retryDelayMs = 1500,
                qint64 maxCacheBytes = AssetCache::kDefaultMaxBytes);
    ~TrackLoader() override;

    // 开始取一份歌词; 之前没完成的取消 (结果不再发出)
    void load(const proto::Track &t);
    void cancel();

signals:
    // ASS, 字体, 内联贴图齐了; 其余贴图在后台继续写进 assDir. 后台核对发现远端变了会对同一份歌词再发一次
    void ready(const hxdl::TrackAssets &assets);
    void failed(const QString &trackId, const QString &why);
    void imagesDone(const QString &trackId, int delivered, int missing);

private:
    struct Job;
    enum class Got { Unchanged, Changed, Failed };
    using Then = std::function<void(Got, const QString &why)>;

    void start(const proto::Track &t, bool recheck);
    void step(const std::shared_ptr<Job> &job);
    void fetchFile(const std::shared_ptr<Job> &job, const QString &rel, int tries, Then then);
    void fetchAss(const std::shared_ptr<Job> &job, int tries, Then then);
    void store(const std::shared_ptr<Job> &job, const QString &rel, const QString &source, const QByteArray &body,
               const QString &etag, const QString &remote, Then then);
    void retry(const std::shared_ptr<Job> &job, int tries, const QString &why, std::function<void()> again, Then then);
    void revalidate(const std::shared_ptr<Job> &job);

    QString cacheRoot_;
    QStringList localRoots_;
    int retryDelayMs_;
    AssetCache cache_;
    QNetworkAccessManager *nam_;
    std::shared_ptr<Job> current_;
};

// 同 assImageLoader.ts resolveAssImagePath
QString resolveAssImagePath(const QString &assPath, const QString &rel);
// 同 AssLyrics.tsx: assFontMap 值 + fonts 按 /static/ 相对路径去重, 无同名 NotoSansSC 时补完整版
QStringList blogFontList(const QJsonObject &detail);

} // namespace hxdl

Q_DECLARE_METATYPE(hxdl::TrackAssets)
