// 放置状态机: 首选输出在则显示在原位, 不在则隐藏, 回来后重建
#pragma once

#include "app/config.h"
#include "window/overlay_window.h"

#include <QObject>

namespace hxdl {

class Controller : public QObject {
    Q_OBJECT
public:
    explicit Controller(OverlayConfig cfg, QObject *parent = nullptr);

    void start();
    const OverlayConfig &config() const { return cfg_; }
    QString currentConnector() const { return current_; }
    OverlayWindow *window() { return &window_; }

    void setLocked(bool locked);
    void setOverlayLayer(bool on);
    // 换到另一块屏, 保留锚点与边距, 写盘
    void moveTo(const QString &connector);

signals:
    void stateChanged();

private:
    void reconcile(const char *why);
    WindowPlacement placementFor(QScreen *s) const;
    void refreshLines();

    OverlayConfig cfg_;
    OverlayWindow window_;
    QString current_; // 当前所在连接器, 隐藏时为空
};

} // namespace hxdl
