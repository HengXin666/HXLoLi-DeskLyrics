#include "window/overlay_window.h"

#include <LayerShellQt/Window>
#include <QHash>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QScreen>
#include <QSurfaceFormat>
#include <QSvgRenderer>
#include <algorithm>

namespace hxdl {

namespace {

struct AnchorEntry {
    Anchor9 anchor;
    const char *name;
};

constexpr AnchorEntry kAnchors[] = {
    {Anchor9::TopLeft, "top-left"},
    {Anchor9::Top, "top"},
    {Anchor9::TopRight, "top-right"},
    {Anchor9::Left, "left"},
    {Anchor9::Center, "center"},
    {Anchor9::Right, "right"},
    {Anchor9::BottomLeft, "bottom-left"},
    {Anchor9::Bottom, "bottom"},
    {Anchor9::BottomRight, "bottom-right"},
};

using LsWindow = LayerShellQt::Window;

// 同 HX-Music LyricsWindow.qml: 24 px 图标, 间距 10, 两组之间空 32, 离顶边 8
constexpr int kIcon = 24;
constexpr int kSpacing = 10;
constexpr int kGroupGap = 32;
constexpr int kBarTop = 6;
// 同 HX-Music FullScreenWindow.qml: bw 3 + obscureBw 10 内算边缘缩放
constexpr int kEdge = 13;
constexpr int kLingerMs = 1500;
constexpr int kFlashMs = 1500;
const QColor kHighlight(0xff, 0x13, 0xff); // HX-Music Theme.highlightingColor 默认值
const QColor kUnlockedBg(0, 0, 0, 0x3f);   // HX-Music 解锁时的 #3f000000

constexpr Control kOrder[] = {Control::Prev,       Control::Toggle,        Control::Next, Control::Reset,
                              Control::OffsetBack, Control::OffsetForward, Control::Lock, Control::Center,
                              Control::Fullscreen, Control::Close};

// 每个按钮前面要不要空一组的间隔
bool groupStart(Control c) {
    return c == Control::OffsetBack || c == Control::Center;
}

const char *tipOf(Control c) {
    switch (c) {
    case Control::Prev: return "上一首";
    case Control::Toggle: return "播放 / 暂停";
    case Control::Next: return "下一首";
    case Control::Reset: return "从头播放";
    case Control::OffsetBack: return "歌词偏移 -0.5 s";
    case Control::OffsetForward: return "歌词偏移 +0.5 s";
    case Control::Lock: return "锁定";
    case Control::Center: return "水平居中";
    case Control::Fullscreen: return "铺满屏幕";
    case Control::Close: return "关闭桌面歌词";
    }
    return "";
}

} // namespace

QString anchorName(Anchor9 a) {
    for (const auto &e : kAnchors)
        if (e.anchor == a)
            return QString::fromLatin1(e.name);
    return QStringLiteral("bottom");
}

std::optional<Anchor9> parseAnchor(const QString &name) {
    for (const auto &e : kAnchors)
        if (name == QLatin1String(e.name))
            return e.anchor;
    return std::nullopt;
}

OverlayWindow::OverlayWindow() {
    QSurfaceFormat fmt = format();
    fmt.setAlphaBufferSize(8);
    setFormat(fmt);
    setTitle(QStringLiteral("hx-desk-lyrics"));
    applyFlags();
    // 截图验证用: 不动鼠标也画出悬停时的样子
    hovered_ = qEnvironmentVariableIsSet("HXDL_FORCE_HOVER");
    lingerTimer_.setSingleShot(true);
    lingerTimer_.setInterval(kLingerMs);
    connect(&lingerTimer_, &QTimer::timeout, this, [this] {
        lockLinger_ = false;
        update(box());
    });
    flashTimer_.setSingleShot(true);
    flashTimer_.setInterval(kFlashMs);
    connect(&flashTimer_, &QTimer::timeout, this, [this] {
        flash_.clear();
        update(box());
    });
}

void OverlayWindow::applyFlags() {
    setFlags(Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus | Qt::WindowStaysOnTopHint);
}

// 锁定: 输入区只有锁按钮; 解锁: 歌词框. 窗口本身铺满整块输出, 输入区外的点击都穿透
void OverlayWindow::applyInputRegion() {
    const QRect lock = buttonRect(Control::Lock).adjusted(-3, -3, 3, 3).translated(box().topLeft());
    setMask(QRegion(clickThrough_ ? lock : box()));
}

QRect OverlayWindow::box() const {
    return placement_.rect;
}

QRect OverlayWindow::buttonRect(Control c) const {
    int total = 0;
    for (Control k : kOrder)
        total += (k == kOrder[0] ? 0 : kSpacing) + (groupStart(k) ? kGroupGap + kSpacing : 0) + kIcon;
    int x = (box().width() - total) / 2;
    for (Control k : kOrder) {
        if (k != kOrder[0])
            x += kSpacing;
        if (groupStart(k))
            x += kGroupGap + kSpacing;
        if (k == c)
            return QRect(x, kBarTop, kIcon, kIcon);
        x += kIcon;
    }
    return {};
}

std::optional<Control> OverlayWindow::controlAt(QPoint p) const {
    if (clickThrough_)
        return buttonRect(Control::Lock).adjusted(-3, -3, 3, 3).contains(p) ? std::optional(Control::Lock)
                                                                            : std::nullopt;
    for (Control c : kOrder)
        if (buttonRect(c).adjusted(-3, -3, 3, 3).contains(p))
            return c;
    return std::nullopt;
}

int OverlayWindow::edgeAt(QPoint p) const {
    if (clickThrough_ || fullscreen_)
        return None;
    int e = None;
    if (p.x() < kEdge)
        e |= L;
    else if (p.x() >= box().width() - kEdge)
        e |= R;
    if (p.y() < kEdge)
        e |= T;
    else if (p.y() >= box().height() - kEdge)
        e |= B;
    return e;
}

void OverlayWindow::updateCursor(QPoint p) {
    const int e = pressAt_ ? pressEdge_ : edgeAt(p);
    Qt::CursorShape shape = Qt::ArrowCursor;
    if (e == (L | T) || e == (R | B))
        shape = Qt::SizeFDiagCursor;
    else if (e == (R | T) || e == (L | B))
        shape = Qt::SizeBDiagCursor;
    else if (e & (L | R))
        shape = Qt::SizeHorCursor;
    else if (e & (T | B))
        shape = Qt::SizeVerCursor;
    else if (controlAt(p))
        shape = Qt::PointingHandCursor;
    if (cursor().shape() != shape)
        setCursor(shape);
}

bool OverlayWindow::lockVisible() const {
    return !clickThrough_ || hovered_ || lockLinger_;
}

void OverlayWindow::place(const WindowPlacement &p) {
    placement_ = p;
    exposedDpr_ = 0;
    if (handle()) {
        hide();
        destroy();
    }
    setScreen(p.screen);
    if (p.screen)
        resize(p.screen->geometry().size());

    // 同 HX-Music FullScreenWindow.qml: 一块铺满输出的透明 surface, 歌词框在里面移动.
    // 拖动时不用请合成器挪 surface, 指针坐标始终相对固定的原点, 不会来回抖
    auto *ls = LsWindow::get(this);
    ls->setScope(QStringLiteral("hx-desk-lyrics"));
    ls->setScreen(p.screen);
    ls->setLayer(p.overlayLayer ? LsWindow::LayerOverlay : LsWindow::LayerTop);
    ls->setKeyboardInteractivity(LsWindow::KeyboardInteractivityNone);
    ls->setActivateOnShow(false);
    ls->setCloseOnDismissed(false);
    ls->setExclusiveZone(-1);
    ls->setAnchors(LsWindow::Anchors(LsWindow::AnchorTop) | LsWindow::AnchorLeft | LsWindow::AnchorRight |
                   LsWindow::AnchorBottom);
    ls->setMargins(QMargins());
    ls->setDesiredSize(QSize(0, 0));

    applyInputRegion();
    show();
    logState("place");
    emit placedOn(p.screen ? p.screen->name() : QString());
}

void OverlayWindow::setRect(const QRect &r) {
    if (r == placement_.rect)
        return;
    const QRect old = placement_.rect;
    const bool resized = r.size() != old.size();
    placement_.rect = r;
    applyInputRegion();
    update(QRegion(old.adjusted(-1, -1, 1, 1)) | QRegion(r.adjusted(-1, -1, 1, 1)));
    if (resized)
        emit exposedChanged(); // 歌词按新尺寸重画
}

void OverlayWindow::park() {
    if (handle()) {
        hide();
        destroy();
    }
    qInfo("[window] parked (pinned output absent or hidden)");
}

void OverlayWindow::setClickThrough(bool on) {
    if (on == clickThrough_)
        return;
    clickThrough_ = on;
    hot_.reset();
    pressAt_.reset();
    // 刚锁上时让解锁按钮留一会儿, 用户知道去哪解锁 (同 HX-Music showUnlockTmp)
    lockLinger_ = on;
    if (on)
        lingerTimer_.start();
    applyInputRegion();
    qInfo("[window] click-through=%d (input region %s)", on, on ? "lock button" : "whole window");
    update(box());
}

void OverlayWindow::setOverlayLayer(bool on) {
    placement_.overlayLayer = on;
    LsWindow::get(this)->setLayer(on ? LsWindow::LayerOverlay : LsWindow::LayerTop);
    qInfo("[window] layer=%s", on ? "overlay" : "top");
}

void OverlayWindow::setFullscreenState(bool on) {
    fullscreen_ = on;
    update(box());
}

void OverlayWindow::setInfo(const QString &info) {
    info_ = info;
}

QSize OverlayWindow::lyricsSize() const {
    return QSize(box().width(), std::max(1, box().height() - kBarHeight));
}

void OverlayWindow::setFrame(const QImage &frame) {
    if (frame.isNull() && frame_.isNull())
        return;
    frame_ = frame;
    update(box()); // 只重画歌词框, 整屏 surface 其余部分不动
}

void OverlayWindow::setNowPlaying(const QString &title, bool playing) {
    if (title == title_ && playing == playing_)
        return;
    title_ = title;
    playing_ = playing;
    if (!clickThrough_)
        update(box());
}

void OverlayWindow::flash(const QString &text) {
    flash_ = text;
    flashTimer_.start();
    update(box());
}

void OverlayWindow::exposeEvent(QExposeEvent *event) {
    QRasterWindow::exposeEvent(event);
    if (isExposed()) {
        logState("exposed");
        if (devicePixelRatio() != exposedDpr_) {
            exposedDpr_ = devicePixelRatio();
            emit exposedChanged();
        }
    }
}

void OverlayWindow::resizeEvent(QResizeEvent *event) {
    QRasterWindow::resizeEvent(event);
    applyInputRegion();
}

bool OverlayWindow::event(QEvent *e) {
    if ((e->type() == QEvent::Enter || e->type() == QEvent::Leave) && !qEnvironmentVariableIsSet("HXDL_FORCE_HOVER")) {
        hovered_ = e->type() == QEvent::Enter;
        if (hovered_) {
            lingerTimer_.stop();
            lockLinger_ = false;
        } else {
            hot_.reset();
            if (clickThrough_) {
                lockLinger_ = true;
                lingerTimer_.start();
            }
        }
        update(box());
    }
    return QRasterWindow::event(e);
}

void OverlayWindow::mousePressEvent(QMouseEvent *e) {
    const QPoint p = e->position().toPoint() - box().topLeft();
    if (e->button() == Qt::RightButton) {
        emit contextMenuRequested(e->position().toPoint());
        return;
    }
    if (e->button() != Qt::LeftButton)
        return;
    if (const auto c = controlAt(p)) {
        pressed_ = c;
        update(box());
        return;
    }
    if (clickThrough_ || fullscreen_)
        return;
    // 窗口铺满输出且不动, 窗口坐标就是输出上的坐标
    pressAt_ = e->position().toPoint();
    pressRect_ = placement_.rect;
    pressEdge_ = edgeAt(p);
}

void OverlayWindow::mouseMoveEvent(QMouseEvent *e) {
    const QPoint p = e->position().toPoint() - box().topLeft();
    if (pressAt_) {
        const QPoint d = e->position().toPoint() - *pressAt_;
        QRect r = pressRect_;
        if (pressEdge_ == None) {
            r.moveTopLeft(pressRect_.topLeft() + d);
        } else {
            if (pressEdge_ & L)
                r.setLeft(std::min(r.right() - kMinSize.width(), r.left() + d.x()));
            if (pressEdge_ & R)
                r.setRight(std::max(r.left() + kMinSize.width(), r.right() + d.x()));
            if (pressEdge_ & T)
                r.setTop(std::min(r.bottom() - kMinSize.height(), r.top() + d.y()));
            if (pressEdge_ & B)
                r.setBottom(std::max(r.top() + kMinSize.height(), r.bottom() + d.y()));
        }
        if (r != placement_.rect)
            emit rectChanging(r);
        return;
    }
    updateCursor(p);
    const auto hot = controlAt(p);
    if (hot != hot_) {
        hot_ = hot;
        update(box());
    }
}

void OverlayWindow::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton)
        return;
    const QPoint p = e->position().toPoint() - box().topLeft();
    if (pressAt_) {
        const QPoint grab = *pressAt_ - pressRect_.topLeft();
        const bool moving = pressEdge_ == None;
        pressAt_.reset();
        if (moving)
            emit dropped(e->position().toPoint(), grab);
        else
            emit rectFinished(placement_.rect);
        updateCursor(p);
        return;
    }
    const auto c = controlAt(p);
    if (pressed_ && c == pressed_)
        emit controlClicked(*c);
    pressed_.reset();
    update(box());
}

void OverlayWindow::logState(const char *why) const {
    const QScreen *s = screen();
    const auto *ls = LsWindow::get(const_cast<OverlayWindow *>(this));
    qInfo("[window] %s: QWindow::screen=%s layerShell.screen=%s dpr=%.3f rect=%d,%d %dx%d visible=%d exposed=%d "
          "clickThrough=%d",
          why, s ? qPrintable(s->name()) : "-", ls->screen() ? qPrintable(ls->screen()->name()) : "-",
          devicePixelRatio(), placement_.rect.x(), placement_.rect.y(), width(), height(), isVisible(), isExposed(),
          clickThrough_);
}

// 白色 SVG (HX-Music 的图标) 按物理像素渲染后着色, 缓存
QImage OverlayWindow::icon(const QString &name, QSize px, const QColor &tint) {
    const QString key = QStringLiteral("%1@%2x%3#%4").arg(name).arg(px.width()).arg(px.height()).arg(tint.rgba());
    if (auto it = iconCache_.constFind(key); it != iconCache_.constEnd())
        return *it;
    QImage img(px, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QSvgRenderer svg(QStringLiteral(":/overlay/%1.svg").arg(name));
    {
        QPainter ip(&img);
        svg.render(&ip);
        ip.setCompositionMode(QPainter::CompositionMode_SourceIn);
        ip.fillRect(img.rect(), tint);
    }
    iconCache_.insert(key, img);
    return img;
}

void OverlayWindow::paintBar(QPainter &p) {
    const qreal dpr = devicePixelRatio();
    const QSize px = QSize(kIcon, kIcon) * dpr;
    for (Control c : kOrder) {
        if (c != Control::Lock && clickThrough_)
            continue;
        if (c == Control::Lock && !lockVisible())
            continue;
        QString name;
        switch (c) {
        case Control::Prev: name = QStringLiteral("previous"); break;
        case Control::Toggle: name = playing_ ? QStringLiteral("pause") : QStringLiteral("play"); break;
        case Control::Next: name = QStringLiteral("next"); break;
        case Control::Reset: name = QStringLiteral("reset"); break;
        case Control::OffsetBack: name = QStringLiteral("back"); break;
        case Control::OffsetForward: name = QStringLiteral("enter"); break;
        case Control::Lock: name = clickThrough_ ? QStringLiteral("unlock") : QStringLiteral("lock"); break;
        case Control::Center: name = QStringLiteral("center"); break;
        case Control::Fullscreen: name = fullscreen_ ? QStringLiteral("restore") : QStringLiteral("up"); break;
        case Control::Close: name = QStringLiteral("close"); break;
        }
        const QRect r = buttonRect(c);
        if (hot_ == c || pressed_ == c) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, pressed_ == c ? 56 : 32));
            p.drawRoundedRect(QRectF(r).adjusted(-3, -3, 3, 3), 6, 6);
        }
        QImage img = icon(name, px, kHighlight);
        img.setDevicePixelRatio(dpr);
        p.drawImage(r.topLeft(), img);
    }
    if (clickThrough_)
        return;
    // 左侧: 提示 (偏移, 按钮说明) 或曲名; 不挡按钮
    QString text = !flash_.isEmpty() ? flash_ : hot_ ? QString::fromUtf8(tipOf(*hot_)) : title_;
    if (text.isEmpty())
        return;
    QFont f(QStringLiteral("Noto Sans CJK SC"));
    f.setPixelSize(12);
    p.setFont(f);
    p.setPen(QColor(255, 255, 255, 190));
    const QRect tr(12, kBarTop, std::max(0, buttonRect(Control::Prev).left() - 24), kIcon);
    p.drawText(tr, Qt::AlignVCenter | Qt::AlignLeft, p.fontMetrics().elidedText(text, Qt::ElideRight, tr.width()));
}

void OverlayWindow::paintEvent(QPaintEvent *event) {
    ++paints_;
    QPainter p(this);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(event->rect(), Qt::transparent);
    const QRect b = box();
    if (!clickThrough_)
        p.fillRect(b, kUnlockedBg);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    p.translate(b.topLeft());
    p.setClipRect(QRect(QPoint(), b.size()));
    if (!frame_.isNull())
        p.drawImage(QPointF(0, kBarHeight), frame_); // frame_ 带 dpr, 物理像素 1:1
    paintBar(p);
    if (paints_ <= 3 || paints_ % 1000 == 0)
        qInfo("[window] paint #%d on %s dpr=%.3f frame=%dx%d", paints_, screen() ? qPrintable(screen()->name()) : "-",
              devicePixelRatio(), frame_.width(), frame_.height());
}

} // namespace hxdl
