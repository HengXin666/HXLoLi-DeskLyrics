// 透明, 置顶, 绑定到指定输出的 layer-shell 歌词浮窗. surface 铺满整块输出, 歌词框画在其中 (同 HX-Music
// FullScreenWindow.qml), 输入区只给歌词框; 交互照搬 HX-Music 的 LyricsWindow.qml:
// 顶部 32 px 是控制条, 歌词画在它下面; 解锁时整窗半透明底, 控制条常显, 拖动移动, 拖边缩放, 右键菜单;
// 锁定时只有控制条上的锁按钮收输入 (悬停才显示, 离开 1.5 s 后隐藏), 其余点击穿透
#pragma once

#include <QHash>
#include <QImage>
#include <QPoint>
#include <QRasterWindow>
#include <QRect>
#include <QSize>
#include <QTimer>
#include <optional>

namespace hxdl {

enum class Anchor9 { TopLeft, Top, TopRight, Left, Center, Right, BottomLeft, Bottom, BottomRight };

QString anchorName(Anchor9 a);
std::optional<Anchor9> parseAnchor(const QString &name);

// 控制条按钮, 从左到右 (同 HX-Music): 播放三键与重播 | 歌词偏移 -0.5 s, +0.5 s, 锁 | 水平居中, 铺满屏幕, 关闭
enum class Control { Prev, Toggle, Next, Reset, OffsetBack, OffsetForward, Lock, Center, Fullscreen, Close };

struct WindowPlacement {
    QScreen *screen = nullptr;
    QRect rect{0, 0, 1000, 172}; // 在输出上的逻辑坐标 (锚左上, 边距即位置)
    bool overlayLayer = false;   // false 为 Top 层
};

class OverlayWindow : public QRasterWindow {
    Q_OBJECT
public:
    // 控制条高度; 歌词画在它下面
    static constexpr int kBarHeight = 32;
    static constexpr QSize kMinSize{320, 96};

    OverlayWindow();

    // layer surface 创建后不能换输出, 所以每次放置都销毁重建
    void place(const WindowPlacement &p);
    // 首选输出不在时调用: 取消映射并释放 surface
    void park();
    bool parked() const { return !isVisible(); }
    // 移动与缩放只重画, surface 不动
    void setRect(const QRect &r);
    QRect placedRect() const { return placement_.rect; }

    void setClickThrough(bool on);
    bool clickThrough() const { return clickThrough_; }
    void setOverlayLayer(bool on);
    void setFullscreenState(bool on);
    void setInfo(const QString &info);
    // 已按物理像素缩放好的歌词帧 (带 devicePixelRatio); 空图清空
    void setFrame(const QImage &frame);
    // 歌词区域 (逻辑像素), 渲染按它的物理尺寸出图
    QSize lyricsSize() const;
    void setNowPlaying(const QString &title, bool playing);
    // 在控制条左侧短暂显示一行提示 (如歌词偏移)
    void flash(const QString &text);

signals:
    void placedOn(const QString &connector);
    // 映射到屏幕, 缩放比或尺寸变了: 歌词要按新的物理尺寸重画
    void exposedChanged();
    void controlClicked(hxdl::Control c);
    // 拖动或缩放中 (逻辑坐标), 松开时 rectFinished
    void rectChanging(const QRect &r);
    void rectFinished(const QRect &r);
    // 移动拖拽松手: 指针在窗口 (= 输出) 里的坐标, 可能在输出外 (Wayland 按下期间隐式抓取指针);
    // grab 为按下时指针在歌词框里的位置. 控制器据此判断是不是拖到了另一块屏
    void dropped(QPoint pointer, QPoint grab);
    // 右键: pos 为窗口内逻辑坐标
    void contextMenuRequested(QPoint pos);

protected:
    void paintEvent(QPaintEvent *event) override;
    void exposeEvent(QExposeEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool event(QEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;

private:
    // 边缘缩放方向, 位标志
    enum Edge { None = 0, L = 1, R = 2, T = 4, B = 8 };

    void applyFlags();
    void applyInputRegion();
    // 歌词框在窗口 (= 整块输出) 里的矩形
    QRect box() const;
    QRect buttonRect(Control c) const;
    std::optional<Control> controlAt(QPoint p) const;
    int edgeAt(QPoint p) const;
    void updateCursor(QPoint p);
    bool lockVisible() const;
    void paintBar(QPainter &p);
    QImage icon(const QString &name, QSize px, const QColor &tint);
    void logState(const char *why) const;

    WindowPlacement placement_;
    bool clickThrough_ = true;
    bool fullscreen_ = false;
    QImage frame_;
    QString info_;
    QString title_;
    bool playing_ = false;
    bool hovered_ = false;
    bool lockLinger_ = false; // 锁定后鼠标离开, 锁按钮再留 1.5 s
    QTimer lingerTimer_;
    QString flash_;
    QTimer flashTimer_;
    std::optional<Control> hot_;
    std::optional<Control> pressed_;
    // 拖动/缩放: 按下时指针的屏幕坐标 (逻辑), 按下时的窗口矩形, 方向 (0 为移动)
    std::optional<QPoint> pressAt_;
    QRect pressRect_;
    int pressEdge_ = 0;
    QHash<QString, QImage> iconCache_;
    int paints_ = 0;
    qreal exposedDpr_ = 0;
};

} // namespace hxdl
