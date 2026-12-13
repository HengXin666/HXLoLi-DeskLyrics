// 桌面歌词浮窗的总状态: 歌词框用全局 (整个桌面) 逻辑坐标, 每块屏一层铺满该屏的透明 layer surface
// (OverlayWindow) 各画框落在自己屏上的那一块. 拖动时所有屏的 surface 都映射, 框跨屏时两边各画一半, 全程跟手;
// 松手后框中心所在的屏是 "主屏": 歌词按主屏的缩放比出图, 锁定时的锁按钮也只在主屏上; 其余屏的 surface 取消映射.
// 交互照搬 HX-Music LyricsWindow.qml (见 overlay_window.h)
#pragma once

#include <QHash>
#include <QImage>
#include <QObject>
#include <QRect>
#include <QSet>
#include <QTimer>
#include <optional>

class QScreen;
class QWindow;

namespace hxdl {

class OverlayWindow;

enum class Anchor9 { TopLeft, Top, TopRight, Left, Center, Right, BottomLeft, Bottom, BottomRight };
QString anchorName(Anchor9 a);
std::optional<Anchor9> parseAnchor(const QString &name);

// 控制条按钮, 从左到右 (同 HX-Music): 播放三键与重播 | 歌词偏移 -0.5 s, +0.5 s, 锁 | 水平居中, 铺满屏幕, 关闭
enum class Control { Prev, Toggle, Next, Reset, OffsetBack, OffsetForward, Lock, Center, Fullscreen, Close };

class OverlayHub : public QObject {
    Q_OBJECT
public:
    // 控制条高度; 歌词画在它下面
    static constexpr int kBarHeight = 32;
    static constexpr QSize kMinSize{320, 96};

    explicit OverlayHub(QObject *parent = nullptr);
    ~OverlayHub() override;

    // 显示在 home 屏, box 为全局逻辑坐标
    void show(QScreen *home, const QRect &box);
    // 首选屏不在或用户隐藏: 全部取消映射
    void park();
    bool isVisible() const;
    QScreen *home() const { return home_; }
    QRect box() const { return box_; }
    // 拖动/缩放/居中/铺满: 只重画, surface 不动
    void setBox(const QRect &box);
    // 换主屏 (拖到另一块屏松手): 不重建 surface, 只换出图的缩放比与输入区
    void setHome(QScreen *home);

    void setClickThrough(bool on);
    bool clickThrough() const { return clickThrough_; }
    void setKeepAspect(bool on) { keepAspect_ = on; }
    bool keepAspect() const { return keepAspect_; }
    void setOverlayLayer(bool on);
    bool overlayLayer() const { return overlayLayer_; }
    void setFullscreenState(bool on);
    bool fullscreen() const { return fullscreen_; }

    // 已按主屏物理像素缩放好的歌词帧 (带 devicePixelRatio); 空图清空
    void setFrame(const QImage &frame, const QRectF &drawnPx = {});
    const QImage &frame() const { return frame_; }
    // 歌词实际画到的范围 (相对歌词区左上, 逻辑像素); 没有内容时为空
    QRectF drawn() const { return drawn_; }
    // 没有歌词帧时在歌词区居中显示的一行 (加载中, 加载失败); 空 = 不显示
    void setStatusText(const QString &text);
    const QString &statusText() const { return statusText_; }
    QSize lyricsSize() const;
    qreal devicePixelRatio() const;
    void setNowPlaying(const QString &title, bool playing);
    QString title() const { return title_; }
    bool playing() const { return playing_; }
    void flash(const QString &text);
    QString flashText() const { return flash_; }

    // 窗口回调
    void hoverChanged(OverlayWindow *w, bool in);
    bool hovered() const { return !hovered_.isEmpty(); }
    bool lockVisible() const;
    void beginDrag();
    void endDrag();
    bool dragging() const { return dragging_; }
    OverlayWindow *homeWindow() const;

signals:
    void exposedChanged(); // 主屏的缩放比或歌词框尺寸变了: 歌词要按新的物理尺寸重画
    void controlClicked(hxdl::Control c);
    void rectChanging(const QRect &globalBox);
    void rectFinished(const QRect &globalBox);
    // 右键: 在哪个窗口, 窗口内逻辑坐标
    void contextMenuRequested(QWindow *w, QPoint pos);
    // 解锁时双击空白: 把框裁到歌词实际占的大小
    void fitRequested();

private:
    void syncWindows();
    OverlayWindow *ensureWindow(QScreen *s);
    void updateAll(const QRect &oldBox);

    QHash<QScreen *, OverlayWindow *> windows_;
    QScreen *home_ = nullptr;
    QRect box_{0, 0, 1000, 172};
    bool shown_ = false;
    bool clickThrough_ = true;
    bool overlayLayer_ = false;
    bool fullscreen_ = false;
    bool dragging_ = false;
    QImage frame_;
    QRectF drawn_;
    QString statusText_;
    bool keepAspect_ = false;
    QString title_;
    bool playing_ = false;
    QString flash_;
    QTimer flashTimer_;
    QSet<const OverlayWindow *> hovered_; // 按窗口记: 取消映射的 surface 收不到 Leave, 不能计数
    bool lockLinger_ = false;             // 锁定后鼠标离开, 锁按钮再留 1.5 s (同 HX-Music)
    QTimer lingerTimer_;
};

} // namespace hxdl
