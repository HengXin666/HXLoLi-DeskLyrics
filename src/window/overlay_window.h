// 一块屏上的歌词浮窗 surface: 铺满该屏的透明 layer surface, 画全局歌词框落在本屏的部分 (同 HX-Music
// FullScreenWindow.qml 的做法), 输入区只给框. 交互照搬 HX-Music LyricsWindow.qml: 顶部 32 px 控制条,
// 歌词画在它下面; 解锁时半透明底, 控制条常显, 按住空白拖动 (可跨屏), 拖边缩放, 右键菜单;
// 锁定时只有主屏上控制条的锁按钮收输入 (悬停才显示), 其余点击穿透
#pragma once

#include "window/overlay_hub.h"

#include <QHash>
#include <QImage>
#include <QPoint>
#include <QRasterWindow>
#include <QRect>
#include <optional>

namespace hxdl {

class OverlayWindow : public QRasterWindow {
    Q_OBJECT
public:
    OverlayWindow(OverlayHub *hub, QScreen *output);

    QScreen *output() const { return output_; }
    // layer surface 创建后不能换输出; 映射时按本屏的几何建, 取消映射时释放
    void map();
    void unmap();
    bool mapped() const { return handle() && isVisible(); }
    void setLayer(bool overlay);
    void applyInputRegion();
    // 本屏上要重画的部分 (全局坐标)
    void refresh(const QRect &global);
    // 全局歌词框在本窗口里的位置
    QRect localBox() const;
    // 控制条按钮 (相对歌词框左上)
    QRect buttonRect(Control c) const;

protected:
    void paintEvent(QPaintEvent *event) override;
    void exposeEvent(QExposeEvent *event) override;
    bool event(QEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    QRect keepAspect(QRect r) const;
    void paintStatus(QPainter &p, const QRect &area) const;

private:
    enum Edge { None = 0, L = 1, R = 2, T = 4, B = 8 };

    QPoint origin() const; // 本屏左上角的全局逻辑坐标
    bool isHome() const { return hub_->home() == output_; }
    std::optional<Control> controlAt(QPoint boxLocal) const;
    int edgeAt(QPoint boxLocal) const;
    void updateCursor(QPoint boxLocal);
    void paintBar(QPainter &p);
    QImage icon(const QString &name, const QColor &tint);
    void logState(const char *why) const;

    OverlayHub *hub_;
    QScreen *output_;
    std::optional<Control> hot_;
    std::optional<Control> pressed_;
    // 拖动/缩放: 按下时指针的全局坐标, 按下时的框, 方向 (0 为移动)
    std::optional<QPoint> pressAt_;
    QRect pressBox_;
    int pressEdge_ = 0;
    QHash<QString, QImage> iconCache_;
    qreal exposedDpr_ = 0;
    int paints_ = 0;
};

} // namespace hxdl
