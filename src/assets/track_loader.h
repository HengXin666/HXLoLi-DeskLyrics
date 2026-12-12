// 一份歌词的资源: ASS, 字体 (与博客写进 Worker 的同一组文件), 贴图, 裁剪包围盒.
// 落盘在 ~/.cache/hx-desk-lyrics: files/<tag>/<仓库相对路径> 存文件, <trackId>/<lyricKey>@<tag>/ 放字体目录与
// fonts.conf; 已有的文件不再下载
#pragma once

#include "bridge/protocol.h"
#include "lyrics/crop.h"

#include <QObject>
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
    TrackLoader(QString cacheRoot, QStringList localRoots, QObject *parent = nullptr);
    ~TrackLoader() override;

    // 开始取一份歌词; 之前没完成的取消 (结果不再发出)
    void load(const proto::Track &t);
    void cancel();

signals:
    // ASS, 字体, 内联贴图齐了; 其余贴图在后台继续写进 assDir
    void ready(const hxdl::TrackAssets &assets);
    void failed(const QString &trackId, const QString &why);
    void imagesDone(const QString &trackId, int delivered, int missing);

private:
    struct Job;
    void step(const std::shared_ptr<Job> &job);

    QString cacheRoot_;
    QStringList localRoots_;
    QNetworkAccessManager *nam_;
    std::shared_ptr<Job> current_;
};

// 同 assImageLoader.ts resolveAssImagePath
QString resolveAssImagePath(const QString &assPath, const QString &rel);
// 同 AssLyrics.tsx: assFontMap 值 + fonts 按 /static/ 相对路径去重, 无同名 NotoSansSC 时补完整版
QStringList blogFontList(const QJsonObject &detail);

} // namespace hxdl

Q_DECLARE_METATYPE(hxdl::TrackAssets)
