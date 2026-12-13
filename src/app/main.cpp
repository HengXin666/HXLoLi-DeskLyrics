// 入口: 解析命令行, 读配置, 已有实例时把它的窗口叫出来, 否则启动播放器, 浮层与托盘; 写作参数另走写作进程
#include "app/app.h"
#include "app/app_names.h"
#include "app/cli.h"
#include "app/migrate.h"
#include "app/writer_launch.h"

#include <QApplication>
#include <QCoreApplication>
#include <QIcon>
#include <QQuickStyle>
#include <cstdio>

int main(int argc, char *argv[]) {
    // nohup 启动时 stderr 不是终端, Qt 默认会把日志转给 journald
    if (!qEnvironmentVariableIsSet("QT_FORCE_STDERR_LOGGING"))
        qputenv("QT_FORCE_STDERR_LOGGING", "1");
    qSetMessagePattern(QStringLiteral("%{time hh:mm:ss.zzz} %{message}"));
    if (hxdl::wantsWriter(argc, argv))
        return hxdl::runWriter(argc, argv);
    // 遥控命令 (--toggle/--next/--prev/--play/--seek) 只连本地套接字, 不需要图形会话: 从快捷键脚本, tty 或 ssh 里也能用
    for (int i = 1; i < argc; ++i) {
        const QByteArray a(argv[i]);
        if (a == "--toggle" || a == "--next" || a == "--prev" || a.startsWith("--play") || a.startsWith("--seek")) {
            QCoreApplication core(argc, argv);
            QCoreApplication::setApplicationName(hxdl::kAppId);
            const auto cli = hxdl::parseCli(QCoreApplication::arguments());
            if (!cli)
                return 2;
            if (hxdl::App::handOffToRunning(cli->command))
                return 0;
            std::fprintf(stderr, "%s: no running instance\n", qPrintable(hxdl::kAppId));
            return 1;
        }
    }
    QApplication app(argc, argv);
    QApplication::setApplicationName(hxdl::kAppId);
    QApplication::setApplicationDisplayName(hxdl::kDisplayName);
    QApplication::setApplicationVersion(QStringLiteral(PROJECT_VERSION));
    QApplication::setDesktopFileName(hxdl::kAppId);
    QApplication::setWindowIcon(QIcon(hxdl::kAppIcon));
    QApplication::setQuitOnLastWindowClosed(false);
    // 主窗口自己画全部控件, 不跟系统 (Breeze) 风格走
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    const auto cli = hxdl::parseCli(QApplication::arguments());
    if (!cli)
        return 2;
    if (cli->listOutputs) {
        hxdl::printOutputs();
        return 0;
    }

    hxdl::migrateLegacyDirs();
    hxdl::OverlayConfig cfg = hxdl::loadConfig();
    const bool changed = !cli->pinConnector.isEmpty() || cli->anchor || cli->margin || cli->size || cli->overlayLayer ||
                         cli->locked || cli->port || cli->maxFps;
    if (!hxdl::applyCli(*cli, cfg))
        return 2;
    if (changed) {
        if (!hxdl::saveConfig(cfg)) {
            std::fprintf(stderr, "%s: cannot write %s\n", qPrintable(hxdl::kAppId), qPrintable(hxdl::configPath()));
            return 1;
        }
        qInfo("[app] config saved to %s", qPrintable(hxdl::configPath()));
    }
    if (cli->exitAfterPin)
        return 0;
    if (hxdl::App::handOffToRunning(cli->command)) {
        qInfo("[app] already running, sent '%s'", cli->command.constData());
        return 0;
    }
    if (cli->command != "show")
        return 1; // 遥控命令却没有实例在跑

    hxdl::migrateLegacyAutostart();
    hxdl::App hub({cfg, !cli->noTray, cli->startHidden});
    hub.start();
    return app.exec();
}
