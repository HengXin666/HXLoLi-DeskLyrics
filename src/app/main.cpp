// 入口: 解析命令行, 读配置, 启动浮层与托盘
#include "app/cli.h"
#include "app/controller.h"
#include "app/tray.h"

#include <QApplication>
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
    const bool changed =
        !cli->pinConnector.isEmpty() || cli->anchor || cli->margin || cli->size || cli->overlayLayer || cli->locked;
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
    ctl.start();
    std::unique_ptr<hxdl::Tray> tray;
    if (!cli->noTray)
        tray = std::make_unique<hxdl::Tray>(&ctl);
    return app.exec();
}
