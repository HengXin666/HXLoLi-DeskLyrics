#include "window/overlay_window.h"

#include <LayerShellQt/Window>
#include <QPainter>
#include <QScreen>
#include <QSurfaceFormat>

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

LsWindow::Anchors layerAnchors(Anchor9 a) {
    LsWindow::Anchors r;
    switch (a) {
    case Anchor9::TopLeft: return LsWindow::Anchors(LsWindow::AnchorTop) | LsWindow::AnchorLeft;
    case Anchor9::Top: return LsWindow::AnchorTop;
    case Anchor9::TopRight: return LsWindow::Anchors(LsWindow::AnchorTop) | LsWindow::AnchorRight;
    case Anchor9::Left: return LsWindow::AnchorLeft;
    case Anchor9::Center: return r;
    case Anchor9::Right: return LsWindow::AnchorRight;
    case Anchor9::BottomLeft: return LsWindow::Anchors(LsWindow::AnchorBottom) | LsWindow::AnchorLeft;
    case Anchor9::Bottom: return LsWindow::AnchorBottom;
    case Anchor9::BottomRight: return LsWindow::Anchors(LsWindow::AnchorBottom) | LsWindow::AnchorRight;
    }
    return r;
}

// 只在锚定的边上放边距, 未锚定的方向由合成器居中
QMargins layerMargins(LsWindow::Anchors anchors, QPoint m) {
    QMargins r;
    if (anchors & LsWindow::AnchorLeft)
        r.setLeft(m.x());
    if (anchors & LsWindow::AnchorRight)
        r.setRight(m.x());
    if (anchors & LsWindow::AnchorTop)
        r.setTop(m.y());
    if (anchors & LsWindow::AnchorBottom)
        r.setBottom(m.y());
    return r;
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
}

void OverlayWindow::applyFlags() {
    Qt::WindowFlags f = Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus | Qt::WindowStaysOnTopHint;
    if (clickThrough_)
        f |= Qt::WindowTransparentForInput;
    setFlags(f);
}

void OverlayWindow::place(const WindowPlacement &p) {
    placement_ = p;
    exposedDpr_ = 0;
    if (handle()) {
        hide();
        destroy();
    }
    setScreen(p.screen);
    resize(p.size);

    auto *ls = LsWindow::get(this);
    ls->setScope(QStringLiteral("hx-desk-lyrics"));
    ls->setScreen(p.screen);
    ls->setLayer(p.overlayLayer ? LsWindow::LayerOverlay : LsWindow::LayerTop);
    ls->setKeyboardInteractivity(LsWindow::KeyboardInteractivityNone);
    ls->setActivateOnShow(false);
    ls->setCloseOnDismissed(false);
    ls->setExclusiveZone(-1);
    const auto anchors = layerAnchors(p.anchor);
    ls->setAnchors(anchors);
    ls->setMargins(layerMargins(anchors, p.margin));
    ls->setDesiredSize(p.size);

    show();
    logState("place");
    emit placedOn(p.screen ? p.screen->name() : QString());
}

void OverlayWindow::park() {
    if (handle()) {
        hide();
        destroy();
    }
    qInfo("[window] parked (pinned output absent)");
}

void OverlayWindow::setClickThrough(bool on) {
    if (on == clickThrough_)
        return;
    clickThrough_ = on;
    applyFlags();
    qInfo("[window] click-through=%d (input region %s)", on, on ? "empty" : "whole window");
    update();
}

void OverlayWindow::setOverlayLayer(bool on) {
    placement_.overlayLayer = on;
    LsWindow::get(this)->setLayer(on ? LsWindow::LayerOverlay : LsWindow::LayerTop);
    qInfo("[window] layer=%s", on ? "overlay" : "top");
}

void OverlayWindow::setInfo(const QString &info) {
    info_ = info;
    if (!clickThrough_)
        update();
}

void OverlayWindow::setFrame(const QImage &frame) {
    if (frame.isNull() && frame_.isNull())
        return;
    frame_ = frame;
    update();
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

void OverlayWindow::logState(const char *why) const {
    const QScreen *s = screen();
    const auto *ls = LsWindow::get(const_cast<OverlayWindow *>(this));
    qInfo("[window] %s: QWindow::screen=%s layerShell.screen=%s dpr=%.3f logical=%dx%d visible=%d exposed=%d "
          "clickThrough=%d flags=0x%x",
          why, s ? qPrintable(s->name()) : "-", ls->screen() ? qPrintable(ls->screen()->name()) : "-",
          devicePixelRatio(), width(), height(), isVisible(), isExposed(), clickThrough_, unsigned(flags()));
}

void OverlayWindow::paintEvent(QPaintEvent *) {
    ++paints_;
    QPainter p(this);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(QRect(QPoint(), size()), Qt::transparent);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    if (!frame_.isNull())
        p.drawImage(QPointF(0, 0), frame_); // frame_ 带 dpr, 物理像素 1:1

    if (!clickThrough_) {
        // 解锁时画出边界与状态, 让用户看到可交互区域
        const QRectF area(0, 0, width(), height());
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        p.setPen(QPen(QColor(255, 255, 255, 160), 1.5, Qt::DashLine));
        p.setBrush(QColor(0, 0, 0, 70));
        p.drawRoundedRect(area.adjusted(1, 1, -1, -1), 10, 10);
        QFont small(QStringLiteral("Noto Sans CJK SC"));
        small.setPixelSize(14);
        p.setFont(small);
        p.setPen(QColor(255, 255, 255, 200));
        p.drawText(area.adjusted(12, 6, -12, -6), Qt::AlignTop | Qt::AlignHCenter,
                   info_ + QStringLiteral(" · dpr %1").arg(devicePixelRatio(), 0, 'f', 2));
    }
    if (paints_ <= 3 || paints_ % 1000 == 0)
        qInfo("[window] paint #%d on %s dpr=%.3f frame=%dx%d", paints_, screen() ? qPrintable(screen()->name()) : "-",
              devicePixelRatio(), frame_.width(), frame_.height());
}

} // namespace hxdl
