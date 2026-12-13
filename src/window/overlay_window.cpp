#include "window/overlay_window.h"

#include <LayerShellQt/Window>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QScreen>
#include <QSurfaceFormat>
#include <QSvgRenderer>
#include <algorithm>
#include <cmath>

namespace hxdl {

namespace {

using LsWindow = LayerShellQt::Window;

// 同 HX-Music LyricsWindow.qml: 24 px 图标, 间距 10, 两组之间空 32
constexpr int kIcon = 24;
constexpr int kSpacing = 10;
constexpr int kGroupGap = 32;
constexpr int kBarTop = 6;
// 同 HX-Music FullScreenWindow.qml: bw 3 + obscureBw 10 内算边缘缩放
constexpr int kEdge = 13;
const QColor kHighlight(0xff, 0x13, 0xff); // HX-Music Theme.highlightingColor 默认值
const QColor kUnlockedBg(0, 0, 0, 0x3f);   // HX-Music 解锁时的 #3f000000

constexpr Control kOrder[] = {Control::Prev,       Control::Toggle,        Control::Next, Control::Reset,
                              Control::OffsetBack, Control::OffsetForward, Control::Lock, Control::Center,
                              Control::Fullscreen, Control::Close};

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

OverlayWindow::OverlayWindow(OverlayHub *hub, QScreen *output) : hub_(hub), output_(output) {
    QSurfaceFormat fmt = format();
    fmt.setAlphaBufferSize(8);
    setFormat(fmt);
    setTitle(QStringLiteral("hx-desk-lyrics"));
    setFlags(Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus | Qt::WindowStaysOnTopHint);
}

QPoint OverlayWindow::origin() const {
    return output_->geometry().topLeft();
}

QRect OverlayWindow::localBox() const {
    return hub_->box().translated(-origin());
}

void OverlayWindow::map() {
    if (mapped())
        return;
    exposedDpr_ = 0;
    setScreen(output_);
    resize(output_->geometry().size());
    auto *ls = LsWindow::get(this);
    ls->setScope(QStringLiteral("hx-desk-lyrics"));
    ls->setScreen(output_);
    ls->setLayer(hub_->overlayLayer() ? LsWindow::LayerOverlay : LsWindow::LayerTop);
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
    logState("map");
}

void OverlayWindow::unmap() {
    if (!handle())
        return;
    hide();
    destroy();
    hot_.reset();
    hub_->hoverChanged(this, false); // destroy() 不发 Leave
    qInfo("[window] unmapped %s", qPrintable(output_->name()));
}

void OverlayWindow::setLayer(bool overlay) {
    if (handle())
        LsWindow::get(this)->setLayer(overlay ? LsWindow::LayerOverlay : LsWindow::LayerTop);
}

// 解锁: 输入区 = 框落在本屏的部分; 锁定: 只有主屏上的锁按钮; 都没有时整窗穿透
void OverlayWindow::applyInputRegion() {
    QRect r;
    const QRect lb = localBox();
    if (!hub_->clickThrough())
        r = lb.intersected(QRect(QPoint(), size()));
    else if (isHome())
        r = buttonRect(Control::Lock).adjusted(-3, -3, 3, 3).translated(lb.topLeft());
    const bool none = r.isEmpty();
    if (bool(flags() & Qt::WindowTransparentForInput) != none)
        setFlag(Qt::WindowTransparentForInput, none);
    setMask(none ? QRegion() : QRegion(r));
}

void OverlayWindow::refresh(const QRect &global) {
    const QRect r = global.translated(-origin()).intersected(QRect(QPoint(), size()));
    if (!r.isEmpty() && mapped())
        update(r);
}

QRect OverlayWindow::buttonRect(Control c) const {
    int total = 0;
    for (Control k : kOrder)
        total += (k == kOrder[0] ? 0 : kSpacing) + (groupStart(k) ? kGroupGap + kSpacing : 0) + kIcon;
    int x = (hub_->box().width() - total) / 2;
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
    const auto hit = [&](Control c) { return buttonRect(c).adjusted(-3, -3, 3, 3).contains(p); };
    if (hub_->clickThrough())
        return isHome() && hit(Control::Lock) ? std::optional(Control::Lock) : std::nullopt;
    for (Control c : kOrder)
        if (hit(c))
            return c;
    return std::nullopt;
}

int OverlayWindow::edgeAt(QPoint p) const {
    if (hub_->clickThrough() || hub_->fullscreen())
        return None;
    const QSize s = hub_->box().size();
    int e = None;
    if (p.x() < kEdge)
        e |= L;
    else if (p.x() >= s.width() - kEdge)
        e |= R;
    if (p.y() < kEdge)
        e |= T;
    else if (p.y() >= s.height() - kEdge)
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

void OverlayWindow::exposeEvent(QExposeEvent *event) {
    QRasterWindow::exposeEvent(event);
    if (isExposed() && devicePixelRatio() != exposedDpr_) {
        exposedDpr_ = devicePixelRatio();
        iconCache_.clear();
        logState("exposed");
        if (isHome())
            emit hub_->exposedChanged();
    }
}

bool OverlayWindow::event(QEvent *e) {
    if (e->type() == QEvent::Enter || e->type() == QEvent::Leave) {
        if (e->type() == QEvent::Leave)
            hot_.reset();
        hub_->hoverChanged(this, e->type() == QEvent::Enter);
    }
    return QRasterWindow::event(e);
}

void OverlayWindow::mousePressEvent(QMouseEvent *e) {
    const QPoint local = e->position().toPoint();
    const QPoint p = local - localBox().topLeft();
    if (e->button() == Qt::RightButton) {
        emit hub_->contextMenuRequested(this, local);
        return;
    }
    if (e->button() != Qt::LeftButton)
        return;
    if (const auto c = controlAt(p)) {
        pressed_ = c;
        refresh(hub_->box());
        return;
    }
    if (hub_->clickThrough() || (hub_->fullscreen() && edgeAt(p) == None))
        return;
    // 全局坐标 = 本屏原点 + 窗口内坐标; 按下期间 Wayland 把指针隐式交给本 surface, 出了本屏也照样收到
    pressAt_ = origin() + local;
    pressBox_ = hub_->box();
    pressEdge_ = edgeAt(p);
    hub_->beginDrag();
}

void OverlayWindow::mouseMoveEvent(QMouseEvent *e) {
    const QPoint local = e->position().toPoint();
    if (pressAt_) {
        const QPoint d = origin() + local - *pressAt_;
        QRect r = pressBox_;
        const QSize m = OverlayHub::kMinSize;
        if (pressEdge_ == None) {
            r.moveTopLeft(pressBox_.topLeft() + d);
        } else {
            if (pressEdge_ & L)
                r.setLeft(std::min(r.right() - m.width(), r.left() + d.x()));
            if (pressEdge_ & R)
                r.setRight(std::max(r.left() + m.width(), r.right() + d.x()));
            if (pressEdge_ & T)
                r.setTop(std::min(r.bottom() - m.height(), r.top() + d.y()));
            if (pressEdge_ & B)
                r.setBottom(std::max(r.top() + m.height(), r.bottom() + d.y()));
            if (hub_->keepAspect())
                r = keepAspect(r);
        }
        if (r != hub_->box())
            emit hub_->rectChanging(r);
        return;
    }
    const QPoint p = local - localBox().topLeft();
    updateCursor(p);
    const auto hot = controlAt(p);
    if (hot != hot_) {
        hot_ = hot;
        refresh(hub_->box());
    }
}

// 按下时歌词区 (去掉控制条) 的宽高比不变: 拖左右边跟着改高, 拖上下边跟着改宽 (以中线对称)
QRect OverlayWindow::keepAspect(QRect r) const {
    const int bar = OverlayHub::kBarHeight;
    const double ratio = double(pressBox_.width()) / std::max(1, pressBox_.height() - bar);
    const QSize m = OverlayHub::kMinSize;
    if (pressEdge_ & (L | R)) {
        const int h = std::max(m.height(), int(std::lround(r.width() / ratio)) + bar);
        if (pressEdge_ & T)
            r.setTop(r.bottom() - h + 1);
        else
            r.setHeight(h);
    } else {
        const int w = std::max(m.width(), int(std::lround((r.height() - bar) * ratio)));
        const int cx = pressBox_.center().x();
        r.setLeft(cx - w / 2);
        r.setWidth(w);
    }
    return r;
}

void OverlayWindow::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton)
        return;
    const QPoint p = e->position().toPoint() - localBox().topLeft();
    if (pressAt_) {
        pressAt_.reset();
        hub_->endDrag();
        emit hub_->rectFinished(hub_->box());
        updateCursor(e->position().toPoint() - localBox().topLeft());
        return;
    }
    const auto c = controlAt(p);
    if (pressed_ && c == pressed_)
        emit hub_->controlClicked(*c);
    pressed_.reset();
    refresh(hub_->box());
}

void OverlayWindow::mouseDoubleClickEvent(QMouseEvent *e) {
    const QPoint p = e->position().toPoint() - localBox().topLeft();
    if (e->button() == Qt::LeftButton && !hub_->clickThrough() && !controlAt(p) && edgeAt(p) == None)
        emit hub_->fitRequested();
}

void OverlayWindow::logState(const char *why) const {
    const QRect b = hub_->box();
    qInfo("[window] %s %s: dpr=%.3f size=%dx%d box=%d,%d %dx%d home=%d visible=%d exposed=%d", why,
          qPrintable(output_->name()), devicePixelRatio(), width(), height(), b.x(), b.y(), b.width(), b.height(),
          isHome(), isVisible(), isExposed());
}

// 白色 SVG (HX-Music 的图标) 按本屏物理像素渲染后着色, 缓存
QImage OverlayWindow::icon(const QString &name, const QColor &tint) {
    const qreal dpr = devicePixelRatio();
    const QString key = name + QLatin1Char('#') + QString::number(tint.rgba());
    if (auto it = iconCache_.constFind(key); it != iconCache_.constEnd())
        return *it;
    QImage img(QSize(kIcon, kIcon) * dpr, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QSvgRenderer svg(QStringLiteral(":/overlay/%1.svg").arg(name));
    {
        QPainter ip(&img);
        svg.render(&ip);
        ip.setCompositionMode(QPainter::CompositionMode_SourceIn);
        ip.fillRect(img.rect(), tint);
    }
    img.setDevicePixelRatio(dpr);
    iconCache_.insert(key, img);
    return img;
}

void OverlayWindow::paintBar(QPainter &p) {
    const bool locked = hub_->clickThrough();
    for (Control c : kOrder) {
        if (locked && (c != Control::Lock || !isHome() || !hub_->lockVisible()))
            continue;
        QString name;
        switch (c) {
        case Control::Prev: name = QStringLiteral("previous"); break;
        case Control::Toggle: name = hub_->playing() ? QStringLiteral("pause") : QStringLiteral("play"); break;
        case Control::Next: name = QStringLiteral("next"); break;
        case Control::Reset: name = QStringLiteral("reset"); break;
        case Control::OffsetBack: name = QStringLiteral("back"); break;
        case Control::OffsetForward: name = QStringLiteral("enter"); break;
        case Control::Lock: name = locked ? QStringLiteral("unlock") : QStringLiteral("lock"); break;
        case Control::Center: name = QStringLiteral("center"); break;
        case Control::Fullscreen: name = hub_->fullscreen() ? QStringLiteral("restore") : QStringLiteral("up"); break;
        case Control::Close: name = QStringLiteral("close"); break;
        }
        const QRect r = buttonRect(c);
        if (hot_ == c || pressed_ == c) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, pressed_ == c ? 56 : 32));
            p.drawRoundedRect(QRectF(r).adjusted(-3, -3, 3, 3), 6, 6);
        }
        p.drawImage(r.topLeft(), icon(name, kHighlight));
    }
    if (locked)
        return;
    // 左侧: 提示 (偏移, 按钮说明) 或曲名
    const QString text = !hub_->flashText().isEmpty() ? hub_->flashText()
                         : hot_                       ? QString::fromUtf8(tipOf(*hot_))
                                                      : hub_->title();
    if (text.isEmpty())
        return;
    QFont f(QStringLiteral("Noto Sans CJK SC"));
    f.setPixelSize(12);
    p.setFont(f);
    p.setPen(QColor(255, 255, 255, 190));
    const QRect tr(12, kBarTop, std::max(0, buttonRect(Control::Prev).left() - 24), kIcon);
    p.drawText(tr, Qt::AlignVCenter | Qt::AlignLeft, p.fontMetrics().elidedText(text, Qt::ElideRight, tr.width()));
}

// 加载中/失败提示: 粉色字加暗描边, 在任何壁纸上都看得清
void OverlayWindow::paintStatus(QPainter &p, const QRect &area) const {
    QFont f = p.font();
    f.setPixelSize(std::clamp(area.height() / 4, 14, 28));
    f.setBold(true);
    p.setFont(f);
    const QString text = p.fontMetrics().elidedText(hub_->statusText(), Qt::ElideRight, area.width() - 24);
    p.setPen(QColor(0, 0, 0, 160));
    for (const QPoint d : {QPoint(1, 1), QPoint(-1, 1), QPoint(1, -1), QPoint(-1, -1)})
        p.drawText(area.translated(d), Qt::AlignCenter, text);
    p.setPen(QColor(0xff, 0x88, 0xff));
    p.drawText(area, Qt::AlignCenter, text);
}

void OverlayWindow::paintEvent(QPaintEvent *event) {
    ++paints_;
    QPainter p(this);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(event->rect(), Qt::transparent);
    const QRect b = localBox();
    if (!b.intersects(event->rect()))
        return;
    if (!hub_->clickThrough())
        p.fillRect(b, kUnlockedBg);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    p.translate(b.topLeft());
    p.setClipRect(QRect(QPoint(), b.size()));
    // 帧按主屏的缩放比出图; 其它屏上 (拖动跨屏时) 由 QPainter 换算到本屏
    if (!hub_->clickThrough() && !hub_->drawn().isEmpty()) {
        // 解锁时标出歌词实际占的范围: 两侧空着说明要调宽, 上下空着说明要调高
        const QRectF d = hub_->drawn().translated(0, OverlayHub::kBarHeight);
        p.setPen(QPen(QColor(255, 136, 255, 110), 1, Qt::DashLine));
        p.setBrush(QColor(255, 136, 255, 26));
        p.drawRoundedRect(d.adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
    }
    if (!hub_->frame().isNull())
        p.drawImage(QPointF(0, OverlayHub::kBarHeight), hub_->frame());
    else if (!hub_->statusText().isEmpty())
        paintStatus(p, QRect(0, OverlayHub::kBarHeight, b.width(), b.height() - OverlayHub::kBarHeight));
    paintBar(p);
    if (paints_ <= 2 || paints_ % 2000 == 0)
        qInfo("[window] paint #%d on %s dpr=%.3f", paints_, qPrintable(output_->name()), devicePixelRatio());
}

} // namespace hxdl
