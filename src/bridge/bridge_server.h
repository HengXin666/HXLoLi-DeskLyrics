// 只监听回环的 WebSocket 服务: 校验 Origin, 只认最近 hello 的那个页面
#pragma once

#include "bridge/protocol.h"

#include <QObject>
#include <QPointer>

class QWebSocket;
class QWebSocketServer;

namespace hxdl {

class BridgeServer : public QObject {
    Q_OBJECT
public:
    explicit BridgeServer(quint16 port, QObject *parent = nullptr);

    bool listening() const;
    void sendStatus(const QByteArray &json);

signals:
    void message(const hxdl::proto::Message &msg);
    // 当前页面断开 (关标签页, 关掉开关, 换了 Leader)
    void clientGone();

private:
    void onNewConnection();
    void onText(QWebSocket *ws, const QString &text);

    QWebSocketServer *server_;
    QPointer<QWebSocket> active_;
};

bool originAllowed(const QString &origin);

} // namespace hxdl
