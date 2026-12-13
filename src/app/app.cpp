#include "app/app.h"

#include "app/controller.h"
#include "app/lyrics_session.h"
#include "app/tray.h"
#include "library/library.h"
#include "mpris/mpris.h"
#include "player/player.h"
#include "ui/cache_info.h"
#include "ui/perf_monitor.h"
#include "ui/track_model.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMap>
#include <QMenu>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSaveFile>
#include <QStandardPaths>
#include <QVariantMap>
#include <QWindow>

namespace hxdl {

namespace {

QString serverName() {
    return QStringLiteral("hx-desk-lyrics-") + qEnvironmentVariable("USER", QStringLiteral("user"));
}

QString autostartPath() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
           QStringLiteral("/autostart/hx-desk-lyrics.desktop");
}

// AppImage 里 applicationFilePath 是挂载点里的临时路径, 要用 $APPIMAGE
QString selfExecutable() {
    const QString appimage = qEnvironmentVariable("APPIMAGE");
    return appimage.isEmpty() ? QCoreApplication::applicationFilePath() : appimage;
}

} // namespace

App::App(AppOptions opt, QObject *parent) : QObject(parent), opt_(std::move(opt)) {
    ctl_ = std::make_unique<Controller>(opt_.overlay);
    const QString cache =
        QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/hx-desk-lyrics");
    // 网络都不通时的最后来源, 也让本机已有的音频免下载
    QStringList repos;
    for (const char *rel : {"/Loli/code/HXLoLis/blog/HXLoLi-Music", "/Loli/code/HXLoLis/HXLoLi-Music"})
        repos << QDir::homePath() + QLatin1String(rel);
    const PlayerPrefs prefs = loadPlayerPrefs();
    lib_ = std::make_unique<Library>(cache, repos, prefs.musicDirs);
    player_ = std::make_unique<Player>(lib_.get());

    SessionOptions so;
    so.port = opt_.overlay.port;
    so.maxFps = opt_.overlay.maxFps;
    so.maxCanvasScale = canvasScaleCap(opt_.overlay.quality);
    so.cacheRoot = cache;
    so.localMusicRoots = repos;
    session_ = std::make_unique<LyricsSession>(ctl_->hub(), so);
    player_->setLyricsSink([s = session_.get()](const proto::Message &m) { s->feed(m, Source::Player); });

    connect(ctl_.get(), &Controller::stateChanged, session_.get(), &LyricsSession::windowChanged);
    connect(ctl_->hub(), &OverlayHub::exposedChanged, session_.get(), &LyricsSession::windowChanged);
    connect(ctl_.get(), &Controller::stateChanged, this, &App::overlayChanged);
    connect(ctl_->hub(), &OverlayHub::controlClicked, this, &App::onControl);
    connect(ctl_->hub(), &OverlayHub::contextMenuRequested, this, &App::popupContextMenu);
    connect(session_.get(), &LyricsSession::phaseChanged, this, [this](Phase p) {
        lyricsPhase_ = QString::fromLatin1(phaseName(p));
        emit lyricsPhaseChanged();
    });
    connect(lib_.get(), &Library::status, this, [this](const QString &s) {
        libraryStatus_ = s;
        emit libraryStatusChanged();
    });
    connect(lib_.get(), &Library::changed, this, [this] {
        libraryStatus_.clear();
        emit libraryStatusChanged();
    });
    for (auto sig : {&Player::trackChanged, &Player::playingChanged, &Player::lyricChanged})
        connect(player_.get(), sig, this, &App::syncNowPlaying);

    model_ = std::make_unique<TrackModel>(lib_.get(), player_.get());
    filter_ = std::make_unique<TrackFilter>(model_.get(), lib_.get(), player_.get());
    perf_ = std::make_unique<PerfMonitor>(session_.get());
    cache_ = std::make_unique<CacheInfo>(cache);
}

App::~App() {
    player_->setLyricsSink({});
    perf_->setActive(false);
    if (engine_)
        engine_.reset();
}

bool App::handOffToRunning(const QByteArray &command) {
    QLocalSocket s;
    s.connectToServer(serverName());
    if (!s.waitForConnected(300))
        return false;
    s.write(command + "\n");
    s.waitForBytesWritten(300);
    return true;
}

void App::listenForHandOff() {
    server_ = new QLocalServer(this);
    QLocalServer::removeServer(serverName()); // 上次崩溃留下的套接字
    if (!server_->listen(serverName())) {
        qWarning("[app] single-instance server: %s", qPrintable(server_->errorString()));
        return;
    }
    connect(server_, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *c = server_->nextPendingConnection()) {
            connect(c, &QLocalSocket::readyRead, this, [this, c] {
                runCommand(c->readAll().trimmed());
                c->disconnectFromServer();
            });
            connect(c, &QLocalSocket::disconnected, c, &QObject::deleteLater);
        }
    });
}

void App::runCommand(const QByteArray &line) {
    qInfo("[app] command: %s", line.constData());
    if (line == "show")
        showMain();
    else if (line == "toggle")
        player_->toggle();
    else if (line == "next")
        player_->next();
    else if (line == "prev")
        player_->prev();
    else if (line.startsWith("play "))
        player_->playIndex(line.mid(5).toInt());
    else if (line.startsWith("seek "))
        player_->seek(line.mid(5).toLongLong());
}

void App::start() {
    listenForHandOff();
    ctl_->start();
    if (opt_.tray)
        tray_ = std::make_unique<Tray>(this);
    // 媒体键与 Plasma 媒体小部件; 网页驱动歌词时网页的播放由浏览器自己的 MPRIS 管, 这里只代表本机播放器
    mpris_ =
        std::make_unique<Mpris>(player_.get(), lib_.get(), Mpris::Hooks{[this] { showMain(); }, [this] { quit(); }});
    lib_->refresh();
    if (!opt_.startHidden)
        showMain();
}

void App::showMain() {
    if (!engine_) {
        engine_ = std::make_unique<QQmlApplicationEngine>();
        QQmlContext *ctx = engine_->rootContext();
        ctx->setContextProperty(QStringLiteral("app"), this);
        ctx->setContextProperty(QStringLiteral("player"), player_.get());
        ctx->setContextProperty(QStringLiteral("tracks"), filter_.get());
        ctx->setContextProperty(QStringLiteral("perf"), perf_.get());
        ctx->setContextProperty(QStringLiteral("cache"), cache_.get());
        engine_->loadFromModule("HxMusic", "Main");
        if (engine_->rootObjects().isEmpty()) {
            qWarning("[app] main window failed to load");
            engine_.reset();
            return;
        }
    }
    if (auto *w = qobject_cast<QQuickWindow *>(engine_->rootObjects().constFirst())) {
        w->show();
        w->raise();
        w->requestActivate();
    }
}

void App::quit() {
    player_->savePrefs();
    QCoreApplication::quit();
}

void App::onControl(Control c) {
    switch (c) {
    case Control::Prev: player_->prev(); return;
    case Control::Toggle: player_->toggle(); return;
    case Control::Next: player_->next(); return;
    case Control::Reset: player_->seek(0); return;
    case Control::OffsetBack:
    case Control::OffsetForward: {
        // 同 HX-Music lyricAddOffset(±500): 歌词时间 = 播放位置 + 偏移
        const double ms = player_->addLyricOffset(c == Control::OffsetBack ? -500 : 500);
        ctl_->hub()->flash(QStringLiteral("歌词偏移 %1%2 s")
                               .arg(ms > 0 ? QStringLiteral("+") : QString())
                               .arg(ms / 1000.0, 0, 'f', 1));
        return;
    }
    case Control::Lock: setLocked(!locked()); return;
    case Control::Center: ctl_->centerHorizontally(); return;
    case Control::Fullscreen: ctl_->toggleFullscreen(); return;
    case Control::Close: setOverlayShown(false); return;
    }
}

// 浮窗右键菜单: 选歌 (按番剧 / 目录分组), 歌词版本, 打开播放器
void App::popupContextMenu(QWindow *w, QPoint pos) {
    songMenu_ = std::make_unique<QMenu>();
    const auto &all = lib_->tracks();
    QMenu *songs = songMenu_->addMenu(QStringLiteral("选歌"));
    QMap<QString, QMenu *> groups;
    for (int i = 0; i < all.size(); ++i) {
        const LibraryTrack &t = all[i];
        const QString g = (t.origin == Origin::Local ? QStringLiteral("本地 · ") : QString()) + t.group;
        QMenu *&sub = groups[g];
        if (!sub)
            sub = new QMenu(g, songs);
        QAction *a = sub->addAction(t.artist.isEmpty() ? t.title : t.title + QStringLiteral(" - ") + t.artist);
        a->setCheckable(true);
        a->setChecked(i == player_->current());
        connect(a, &QAction::triggered, this, [this, i] { player_->playIndex(i); });
    }
    for (QMenu *m : std::as_const(groups))
        songs->addMenu(m);
    songs->setEnabled(!groups.isEmpty());

    const QStringList labels = player_->lyricLabels();
    QMenu *lyrics = songMenu_->addMenu(QStringLiteral("歌词版本"));
    for (int i = 0; i < labels.size(); ++i) {
        QAction *a = lyrics->addAction(labels[i]);
        a->setCheckable(true);
        a->setChecked(i == player_->lyricIndex());
        connect(a, &QAction::triggered, this, [this, i] { player_->setLyricIndex(i); });
    }
    lyrics->setEnabled(labels.size() > 1);
    songMenu_->addSeparator();
    songMenu_->addAction(QStringLiteral("裁到歌词大小 (双击空白处同样)"), ctl_.get(), &Controller::fitToLyrics);
    QAction *aspect = songMenu_->addAction(QStringLiteral("缩放时锁定比例"));
    aspect->setCheckable(true);
    aspect->setChecked(ctl_->config().keepAspect);
    connect(aspect, &QAction::toggled, this, [this](bool on) { ctl_->setKeepAspect(on); });
    songMenu_->addAction(QStringLiteral("打开播放器"), this, &App::showMain);
    songMenu_->addAction(QStringLiteral("锁定"), this, [this] { setLocked(true); });
    // 菜单要以浮窗 (layer surface) 为父才能在 Wayland 上作为 popup 弹出
    songMenu_->winId();
    songMenu_->windowHandle()->setTransientParent(w);
    songMenu_->popup(w->mapToGlobal(pos));
}

void App::syncNowPlaying() {
    const QString who = player_->artist();
    ctl_->hub()->setNowPlaying(who.isEmpty() ? player_->title() : player_->title() + QStringLiteral(" - ") + who,
                               player_->playing());
}

bool App::overlayShown() const {
    return ctl_->config().shown;
}

void App::setOverlayShown(bool on) {
    ctl_->setShown(on);
    emit overlayChanged();
}

bool App::locked() const {
    return ctl_->config().locked;
}

void App::setLocked(bool on) {
    ctl_->setLocked(on);
    emit overlayChanged();
}

bool App::overlayLayer() const {
    return ctl_->config().overlayLayer;
}

void App::setOverlayLayer(bool on) {
    ctl_->setOverlayLayer(on);
    emit overlayChanged();
}

int App::renderQuality() const {
    return ctl_->config().quality;
}

void App::setRenderQuality(int q) {
    ctl_->setQuality(q);
    session_->setMaxCanvasScale(canvasScaleCap(ctl_->config().quality));
    emit overlayChanged();
}

QString App::overlayScreen() const {
    return ctl_->currentConnector();
}

QStringList App::musicDirs() const {
    return lib_->musicDirs();
}

void App::addMusicDir(const QUrl &dir) {
    const QString path = dir.isLocalFile() ? dir.toLocalFile() : dir.toString();
    QStringList dirs = lib_->musicDirs();
    if (path.isEmpty() || dirs.contains(path))
        return;
    dirs << path;
    lib_->setMusicDirs(dirs);
    player_->prefs().musicDirs = dirs;
    player_->savePrefs();
    emit musicDirsChanged();
}

QString App::homeDir() const {
    return QDir::homePath();
}

QVariantList App::musicPlaces() const {
    QVariantList out;
    QStringList seen;
    auto add = [&](const QString &name, const QString &path, bool music) {
        if (path.isEmpty() || seen.contains(path) || !QFileInfo(path).isDir())
            return;
        seen << path;
        out << QVariantMap{
            {QStringLiteral("name"), name}, {QStringLiteral("path"), path}, {QStringLiteral("music"), music}};
    };
    add(QStringLiteral("主目录"), QDir::homePath(), false);
    add(QStringLiteral("音乐"), QStandardPaths::writableLocation(QStandardPaths::MusicLocation), true);
    for (const QString &d : lib_->musicDirs())
        add(QFileInfo(d).fileName(), d, true);
    add(QStringLiteral("下载"), QStandardPaths::writableLocation(QStandardPaths::DownloadLocation), false);
    add(QStringLiteral("桌面"), QStandardPaths::writableLocation(QStandardPaths::DesktopLocation), false);
    add(QStringLiteral("根目录"), QStringLiteral("/"), false);
    return out;
}

void App::removeMusicDir(int i) {
    QStringList dirs = lib_->musicDirs();
    if (i < 0 || i >= dirs.size())
        return;
    dirs.removeAt(i);
    lib_->setMusicDirs(dirs);
    player_->prefs().musicDirs = dirs;
    player_->savePrefs();
    emit musicDirsChanged();
}

void App::refreshLibrary() {
    lib_->refresh();
}

bool App::autostart() const {
    return QFileInfo::exists(autostartPath());
}

void App::setAutostart(bool on) {
    if (on == autostart())
        return;
    if (!on) {
        QFile::remove(autostartPath());
    } else {
        QDir().mkpath(QFileInfo(autostartPath()).absolutePath());
        QSaveFile f(autostartPath());
        if (f.open(QIODevice::WriteOnly)) {
            f.write(QStringLiteral("[Desktop Entry]\nType=Application\nName=HXLoLi Music\n"
                                   "Comment=播放器与桌面歌词\nExec=\"%1\" --hidden\nIcon=hx-desk-lyrics\n"
                                   "X-GNOME-Autostart-enabled=true\n")
                        .arg(selfExecutable())
                        .toUtf8());
            f.commit();
        }
    }
    emit autostartChanged();
}

QString App::version() const {
    return QCoreApplication::applicationVersion();
}

} // namespace hxdl
