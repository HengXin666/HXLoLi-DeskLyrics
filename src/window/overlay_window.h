// 透明, 点击穿透, 绑定到指定输出的 layer-shell 浮层窗口; 只负责显示给它的歌词帧
#pragma once

#include <QImage>
#include <QPoint>
#include <QRasterWindow>
#include <QSize>
#include <optional>

namespace hxdl {

enum class Anchor9 { TopLeft, Top, TopRight, Left, Center, Right, BottomLeft, Bottom, BottomRight };

QString anchorName(Anchor9 a);
std::optional<Anchor9> parseAnchor(const QString &name);

struct WindowPlacement {
    QScreen *screen = nullptr;
    Anchor9 anchor = Anchor9::Bottom;
    QPoint margin{0, 80}; // 逻辑像素, x 作用于左右锚边, y 作用于上下锚边
    QSize size{1000, 140};
    bool overlayLayer = false; // false 为 Top 层
};

class OverlayWindow : public QRasterWindow {
    Q_OBJECT
public:
    OverlayWindow();

    // layer surface 创建后不能换输出, 所以每次放置都销毁重建
    void place(const WindowPlacement &p);
    // 首选输出不在时调用: 取消映射并释放 surface
    void park();
    bool parked() const { return !isVisible(); }

    void setClickThrough(bool on);
    bool clickThrough() const { return clickThrough_; }
    void setOverlayLayer(bool on);
    // 解锁时显示的状态行
    void setInfo(const QString &info);
    // 已按物理像素缩放好的歌词帧 (带 devicePixelRatio); 空图清空
    void setFrame(const QImage &frame);

signals:
    void placedOn(const QString &connector);
    // 映射到屏幕或缩放比变了: 歌词要按新的物理尺寸重画
    void exposedChanged();

protected:
    void paintEvent(QPaintEvent *event) override;
    void exposeEvent(QExposeEvent *event) override;

private:
    void applyFlags();
    void logState(const char *why) const;

    WindowPlacement placement_;
    bool clickThrough_ = true;
    QImage frame_;
    QString info_;
    int paints_ = 0;
    qreal exposedDpr_ = 0;
};

} // namespace hxdl
