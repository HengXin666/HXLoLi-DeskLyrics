// 本机播放器: QMediaPlayer 放曲库里的歌, 把曲目与进度按博客的消息形状交给歌词会话
#pragma once

#include "bridge/protocol.h"
#include "library/library.h"
#include "player/level_meter.h"

#include <QHash>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <functional>

class QAudioOutput;
class QMediaPlayer;
class QNetworkAccessManager;
class QNetworkReply;

namespace hxdl {

enum class PlayMode { ListLoop = 0, Single = 1, Shuffle = 2 };

// 写在 ~/.config/hx-desk-lyrics/player.json, 只由 Player 读写
struct PlayerPrefs {
    double volume = 0.8;
    PlayMode mode = PlayMode::ListLoop;
    bool lossless = false; // 远程有网页版副本时也放原文件
    QString lastTrackId;
    qint64 lastPositionMs = 0;
    double offsetMs = 0;
    QStringList musicDirs;
    QHash<QString, QString> lyricChoice; // trackId -> lyric key
};
PlayerPrefs loadPlayerPrefs();
bool savePlayerPrefs(const PlayerPrefs &p);

class Player : public QObject {
    Q_OBJECT
    Q_PROPERTY(int current READ current NOTIFY trackChanged)
    Q_PROPERTY(QString title READ title NOTIFY trackChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY trackChanged)
    Q_PROPERTY(QUrl cover READ cover NOTIFY trackChanged)
    Q_PROPERTY(QStringList lyricLabels READ lyricLabels NOTIFY trackChanged)
    Q_PROPERTY(int lyricIndex READ lyricIndex NOTIFY lyricChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(qint64 position READ position NOTIFY positionChanged)
    Q_PROPERTY(qint64 duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(int mode READ mode NOTIFY modeChanged)
    Q_PROPERTY(double buffering READ buffering NOTIFY bufferingChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool lossless READ lossless WRITE setLossless NOTIFY losslessChanged)
    Q_PROPERTY(double lyricOffset READ lyricOffset NOTIFY lyricOffsetChanged)
    Q_PROPERTY(hxdl::LevelMeter *meter READ meter CONSTANT)
public:
    using Sink = std::function<void(const proto::Message &)>;

    Player(Library *lib, QObject *parent = nullptr);
    ~Player() override;

    void setLyricsSink(Sink sink) { sink_ = std::move(sink); }
    // 启动后回到上次的歌与位置 (暂停)
    void restore();
    PlayerPrefs &prefs() { return prefs_; }
    void savePrefs();

    int current() const { return current_; }
    QString title() const;
    QString artist() const;
    QUrl cover() const;
    QStringList lyricLabels() const;
    int lyricIndex() const;
    bool playing() const;
    qint64 position() const;
    qint64 duration() const;
    double volume() const { return prefs_.volume; }
    int mode() const { return int(prefs_.mode); }
    double buffering() const { return buffering_; }
    QString status() const { return status_; }
    bool lossless() const { return prefs_.lossless; }

    // queue 为曲库下标; 空时用整个曲库
    Q_INVOKABLE void playIndex(int libIndex, const QList<int> &queue = {});
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void next();
    Q_INVOKABLE void prev();
    Q_INVOKABLE void seek(qint64 ms);
    Q_INVOKABLE void setLyricIndex(int i);
    Q_INVOKABLE void cycleLyric();
    Q_INVOKABLE void cycleMode();
    // 歌词偏移加 ms (歌词时间 = 播放位置 + 偏移), 返回新的偏移
    Q_INVOKABLE double addLyricOffset(double ms);
    double lyricOffset() const { return prefs_.offsetMs; }
    LevelMeter *meter() const { return meter_; }
    void setVolume(double v);
    void setLossless(bool on);

signals:
    void trackChanged();
    void lyricChanged();
    void playingChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void modeChanged();
    void bufferingChanged();
    void statusChanged();
    void losslessChanged();
    void lyricOffsetChanged();

private:
    void open(int libIndex, bool autoplay, qint64 startMs);
    void startSource(const QUrl &url, bool autoplay, qint64 startMs);
    void download(const LibraryTrack &t, const QString &rel, const QString &dest, bool autoplay, qint64 startMs,
                  bool jsdelivr);
    QString audioRel(const LibraryTrack &t) const;
    void onLibraryChanged();
    void sendTrack();
    void sendState(bool seek, qint64 atMs = -1);
    void setStatus(const QString &s);
    void setBuffering(double b);
    const LibraryTrack *track() const;
    int step(int dir) const;

    Library *lib_;
    QMediaPlayer *mp_;
    QAudioOutput *out_;
    LevelMeter *meter_;
    QNetworkAccessManager *nam_;
    QNetworkReply *dl_ = nullptr;
    PlayerPrefs prefs_;
    Sink sink_;
    QStringList queue_; // 曲目 id, 曲库刷新后仍有效
    int current_ = -1;
    QString currentId_;
    double buffering_ = -1;
    QString status_;
    QTimer heartbeat_;
    QTimer uiTick_; // 界面进度 4 Hz 刷新; QMediaPlayer 自己的 positionChanged 太密, 主窗口开着时 CPU 翻倍
    QTimer saveTimer_;
    // 上次发出的位置样本: 心跳时只在实际位置偏离外推超过阈值才再发, 避免 position() 的抖动让歌词跳
    qint64 anchorPos_ = 0;
    qint64 anchorAt_ = 0;
    qint64 pendingSeek_ = -1;
    bool pendingPlay_ = false;
};

} // namespace hxdl
