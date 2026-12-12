// 入口: 解析命令行, 读配置, 启动浮层与托盘
#include "app/cli.h"
#include "app/controller.h"
#include "app/lyrics_session.h"
#include "app/tray.h"

#include <QApplication>
#include <QDir>
#include <QStandardPaths>
#include <cstdio>
#include <memory>

int main(int argc, char *argv[]) {
    // nohup 启动时 stderr 不是终端, Qt 默认会把日志转给 journald
    if (!qEnvironmentVariableIsSet("QT_FORCE_STDERR_LOGGING"))
        qputenv("QT_FORCE_STDERR_LOGGING", "1");
    qSetMessagePattern(QStringLiteral("%{time hh:mm:ss.zzz} %{message}"));
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("hx-desk-lyrics"));
    QApplication::setApplicationVersion(QStringLiteral(PROJECT_VERSION));
    QApplication::setQuitOnLastWindowClosed(false);

    const auto cli = hxdl::parseCli(QApplication::arguments());
    if (!cli)
        return 2;
    if (cli->listOutputs) {
        hxdl::printOutputs();
        return 0;
    }

    hxdl::OverlayConfig cfg = hxdl::loadConfig();
    const bool changed = !cli->pinConnector.isEmpty() || cli->anchor || cli->margin || cli->size || cli->overlayLayer ||
                         cli->locked || cli->port || cli->maxFps;
    if (!hxdl::applyCli(*cli, cfg))
        return 2;
    if (changed) {
        if (!hxdl::saveConfig(cfg)) {
            std::fprintf(stderr, "hx-desk-lyrics: cannot write %s\n", qPrintable(hxdl::configPath()));
            return 1;
        }
        qInfo("[app] config saved to %s", qPrintable(hxdl::configPath()));
    }
    if (cli->exitAfterPin)
        return 0;

    hxdl::Controller ctl(cfg);
    hxdl::SessionOptions opt;
    opt.port = cfg.port;
    opt.maxFps = cfg.maxFps;
    opt.cacheRoot =
        QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/hx-desk-lyrics");
    // 网络都不通时的最后来源: 本机的 HXLoLi-Music 仓库
    for (const char *rel : {"/Loli/code/HXLoLis/blog/HXLoLi-Music", "/Loli/code/HXLoLis/HXLoLi-Music"})
        opt.localMusicRoots << QDir::homePath() + QLatin1String(rel);
    hxdl::LyricsSession session(ctl.window(), opt);
    QObject::connect(&ctl, &hxdl::Controller::stateChanged, &session, &hxdl::LyricsSession::windowChanged);
    QObject::connect(ctl.window(), &hxdl::OverlayWindow::exposedChanged, &session, &hxdl::LyricsSession::windowChanged);
    ctl.start();
    std::unique_ptr<hxdl::Tray> tray;
    if (!cli->noTray)
        tray = std::make_unique<hxdl::Tray>(&ctl);
    return app.exec();
}
