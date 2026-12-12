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
    void setShown(bool shown);
    // 浮层拖动/缩放中与松开 (逻辑坐标, 相对输出左上角); 松开后写盘
    void setRect(const QRect &r);
    void finishRect(const QRect &r);
    void centerHorizontally();
    // 拖动松手: 指针落在另一块屏上就把歌词框搬过去并钉到那块屏
    void dropAt(QPoint pointer, QPoint grab);
    // 铺满整块屏 / 回到原来的位置与大小
    void toggleFullscreen();

signals:
    void stateChanged();

private:
    void reconcile(const char *why);
    WindowPlacement placementFor(QScreen *s);
    QSize outputSize() const;
    void refreshLines();

    OverlayConfig cfg_;
    OverlayWindow window_;
    QString current_; // 当前所在连接器, 隐藏时为空
    std::optional<QRect> beforeFullscreen_;
};

} // namespace hxdl
