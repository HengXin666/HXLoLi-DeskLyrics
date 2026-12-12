#include "bridge/bridge_server.h"

#include <QHostAddress>
#include <QUrl>
#include <QWebSocket>
#include <QWebSocketServer>

namespace hxdl {

bool originAllowed(const QString &origin) {
    const QUrl u(origin);
    const QString host = u.host();
    if (u.scheme() == QLatin1String("https"))
        return host == QLatin1String("km.woa.qzz.io") || host == QLatin1String("hengxin666.github.io");
    // 本机开发服务器
    return u.scheme() == QLatin1String("http") &&
           (host == QLatin1String("localhost") || host == QLatin1String("127.0.0.1"));
}

BridgeServer::BridgeServer(quint16 port, QObject *parent)
    : QObject(parent),
      server_(new QWebSocketServer(QStringLiteral("hx-desk-lyrics"), QWebSocketServer::NonSecureMode, this)) {
    if (!server_->listen(QHostAddress::LocalHost, port)) {
        qWarning("[bridge] cannot listen on 127.0.0.1:%u: %s", port, qPrintable(server_->errorString()));
        return;
    }
    qInfo("[bridge] listening ws://127.0.0.1:%u", port);
    connect(server_, &QWebSocketServer::newConnection, this, &BridgeServer::onNewConnection);
}

bool BridgeServer::listening() const {
    return server_->isListening();
}

void BridgeServer::onNewConnection() {
    while (QWebSocket *ws = server_->nextPendingConnection()) {
        const QString origin = ws->origin();
        if (!originAllowed(origin)) {
            qWarning("[bridge] reject origin '%s'", qPrintable(origin));
            ws->close(QWebSocketProtocol::CloseCodePolicyViolated, QStringLiteral("origin not allowed"));
            ws->deleteLater();
            continue;
        }
        qInfo("[bridge] connection from %s", qPrintable(origin));
        connect(ws, &QWebSocket::textMessageReceived, this, [this, ws](const QString &t) { onText(ws, t); });
        connect(ws, &QWebSocket::disconnected, this, [this, ws] {
            const bool wasActive = ws == active_;
            ws->deleteLater();
            qInfo("[bridge] disconnected%s", wasActive ? " (active)" : "");
            if (wasActive)
                emit clientGone();
        });
    }
}

void BridgeServer::onText(QWebSocket *ws, const QString &text) {
    QString err;
    const auto msg = proto::parse(text.toUtf8(), &err);
    if (!msg) {
        qWarning("[bridge] drop message: %s", qPrintable(err));
        return;
    }
    // 后 hello 的页面接管 (博客只有 Leader 标签页连接, 换 Leader 时新页面先 hello)
    if (std::holds_alternative<proto::Hello>(*msg)) {
        if (active_ && active_ != ws)
            active_->close(QWebSocketProtocol::CloseCodeNormal, QStringLiteral("replaced"));
        active_ = ws;
        qInfo("[bridge] hello from tab %s", qPrintable(std::get<proto::Hello>(*msg).tabId));
    } else if (ws != active_) {
        return;
    }
    emit message(*msg);
}

void BridgeServer::sendStatus(const QByteArray &json) {
    if (active_)
        active_->sendTextMessage(QString::fromUtf8(json));
}

} // namespace hxdl
