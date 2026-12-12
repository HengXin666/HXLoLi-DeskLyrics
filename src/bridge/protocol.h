// 博客页面与浮层之间的 WebSocket 消息 (JSON, 字段名与 HXLoLi deskLyricsBridge.ts 一致)
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <optional>
#include <variant>

namespace hxdl::proto {

inline constexpr int kVersion = 1;

// page -> overlay, 连接后第一条
struct Hello {
    int proto = 0;
    QString client;
    QString tabId;
};

// 音乐 CDN: url = origin + 路径 + query; 出错再试 jsdelivr + 路径
struct Cdn {
    QString origin;
    QString query;
    QString jsdelivr;
};

// page -> overlay, 曲目或歌词版本变化时
struct Track {
    QString trackId;
    QString lyricKey;
    QString detailId;
    QString title;
    QString artist;
    QString assPath; // "/static/music/..ass"
    QString cdnTag;  // MUSIC_CDN_TAG, 决定缓存版本
    Cdn cdn;
    QStringList fonts;       // 博客实际写进 Worker 的字体, /static/... 相对路径, 按写入顺序
    QString fallbackFontUrl; // 博客 static/music/ass-worker/default.woff2 的绝对地址
    double offsetMs = 0;
    // 本机歌曲的 ASS 绝对路径 (播放器发, 页面不发); 非空时不取 detail 与字体清单, 用 ASS 同目录的字体
    QString localAss;

    // 缓存目录名与 "是不是同一份歌词" 的判断都用它
    QString version() const { return lyricKey + QLatin1Char('@') + cdnTag; }
    bool sameLyric(const Track &o) const { return trackId == o.trackId && version() == o.version(); }
};

// page -> overlay, 播放/暂停/换曲时立即发, 播放中约每秒一次; seek 也用这个形状
struct State {
    bool playing = false;
    double positionMs = 0; // audio.currentTime, 不含偏移
    double rate = 1;
    double sentAtEpochMs = 0; // 采样时刻 Date.now()
    double offsetMs = 0;      // 博客的歌词偏移 (globalSubtitleOffset)
    bool seek = false;        // 跳转: 立即对齐, 不平滑
};

struct Stop {
    QString reason;
};

using Message = std::variant<Hello, Track, State, Stop>;

// 解析失败返回 nullopt 并写 err
std::optional<Message> parse(const QByteArray &json, QString *err);

// overlay -> page: {type:"status", proto, state, trackId, detail}
QByteArray status(const QString &state, const QString &trackId, const QString &detail);

} // namespace hxdl::proto
