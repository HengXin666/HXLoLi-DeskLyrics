#include "app/writer_launch.h"

#include "app/app_names.h"
#include "app/migrate.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLibrary>
#include <QLocalServer>
#include <QLocalSocket>
#include <QProcess>
#include <cstdio>

namespace hxdl {

namespace {

using StartFn = bool (*)(const QStringList &);
using CommandFn = void (*)(const QStringList &);
using StopFn = void (*)();

QString serverName() {
    return kAppId + QStringLiteral("-write-") + qEnvironmentVariable("USER", QStringLiteral("user"));
}

QString pluginPath() {
    const QString app = QCoreApplication::applicationDirPath();
    for (const QString &p : {app + QStringLiteral("/libhxdl-write.so"),
                             app + QStringLiteral("/../lib/") + kAppId + QStringLiteral("/libhxdl-write.so")})
        if (QFileInfo::exists(p))
            return QDir::cleanPath(p);
    return {};
}

bool handOff(const QStringList &args) {
    QLocalSocket s;
    s.connectToServer(serverName());
    if (!s.waitForConnected(300))
        return false;
    s.write(QJsonDocument(QJsonArray::fromStringList(args)).toJson(QJsonDocument::Compact) + '\n');
    s.waitForBytesWritten(300);
    return true;
}

} // namespace

QString selfExecutable() {
    const QString appimage = qEnvironmentVariable("APPIMAGE");
    return appimage.isEmpty() ? QCoreApplication::applicationFilePath() : appimage;
}

bool wantsWriter(int argc, char *argv[]) {
    for (int i = 1; i < argc; ++i) {
        const QByteArray a(argv[i]);
        if (a == "--write" || a == "--new" || a.startsWith("--new=") || a == "--open" || a.startsWith("--open="))
            return true;
    }
    return false;
}

int runWriter(int argc, char *argv[]) {
    // QtWebEngine 从插件加载时要求在建 QApplication 之前打开共享 GL 上下文
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QApplication app(argc, argv);
    QApplication::setApplicationName(kAppId);
    QApplication::setApplicationDisplayName(kDisplayName);
    QApplication::setApplicationVersion(QStringLiteral(PROJECT_VERSION));
    QApplication::setDesktopFileName(kAppId);
    QApplication::setWindowIcon(QIcon(kAppIcon));
    const QStringList args = QApplication::arguments();
    if (handOff(args))
        return 0;
    migrateLegacyDirs();

    const QString path = pluginPath();
    QLibrary lib(path);
    if (path.isEmpty() || !lib.load()) {
        std::fprintf(stderr, "%s: writer plugin not available: %s\n", qPrintable(kAppId),
                     qPrintable(path.isEmpty() ? QStringLiteral("libhxdl-write.so not found") : lib.errorString()));
        return 1;
    }
    const auto start = reinterpret_cast<StartFn>(lib.resolve("hxdlWriteStart"));
    const auto command = reinterpret_cast<CommandFn>(lib.resolve("hxdlWriteCommand"));
    const auto stop = reinterpret_cast<StopFn>(lib.resolve("hxdlWriteStop"));
    if (!start || !command || !stop || !start(args))
        return 1;

    QLocalServer server;
    QLocalServer::removeServer(serverName());
    if (server.listen(serverName()))
        QObject::connect(&server, &QLocalServer::newConnection, &server, [&server, command] {
            while (QLocalSocket *c = server.nextPendingConnection()) {
                QObject::connect(c, &QLocalSocket::readyRead, c, [c, command] {
                    QStringList a;
                    for (const QJsonValue &v : QJsonDocument::fromJson(c->readAll()).array())
                        a << v.toString();
                    command(a);
                    c->disconnectFromServer();
                });
                QObject::connect(c, &QLocalSocket::disconnected, c, &QObject::deleteLater);
            }
        });
    const int code = app.exec();
    stop();
    return code;
}

void openWriter(const QStringList &extra) {
    if (!QProcess::startDetached(selfExecutable(), QStringList{QStringLiteral("--write")} + extra))
        qWarning("[app] cannot start writer process");
}

} // namespace hxdl
