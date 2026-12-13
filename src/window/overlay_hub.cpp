#include "window/overlay_hub.h"

#include "window/overlay_window.h"

#include <QGuiApplication>
#include <QScreen>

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

constexpr int kLingerMs = 1500;
constexpr int kFlashMs = 1500;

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

OverlayHub::OverlayHub(QObject *parent) : QObject(parent) {
    lingerTimer_.setSingleShot(true);
    lingerTimer_.setInterval(kLingerMs);
    connect(&lingerTimer_, &QTimer::timeout, this, [this] {
        lockLinger_ = false;
        updateAll(box_);
    });
    flashTimer_.setSingleShot(true);
    flashTimer_.setInterval(kFlashMs);
    connect(&flashTimer_, &QTimer::timeout, this, [this] {
        flash_.clear();
        updateAll(box_);
    });
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this](QScreen *s) {
        if (OverlayWindow *w = windows_.take(s)) {
            w->unmap();
            delete w;
        }
        if (s == home_)
            home_ = nullptr; // 控制器随后 reconcile, 重新 show 或 park
    });
}

OverlayHub::~OverlayHub() {
    qDeleteAll(windows_);
}

OverlayWindow *OverlayHub::ensureWindow(QScreen *s) {
    OverlayWindow *&w = windows_[s];
    if (!w)
        w = new OverlayWindow(this, s);
    return w;
}

OverlayWindow *OverlayHub::homeWindow() const {
    return home_ ? windows_.value(home_) : nullptr;
}

// 主屏的 surface 总是映射; 拖动中所有屏都映射; 其余时候只映射框还压着的屏
void OverlayHub::syncWindows() {
    if (!shown_ || !home_) {
        for (OverlayWindow *w : std::as_const(windows_))
            w->unmap();
        return;
    }
    for (QScreen *s : QGuiApplication::screens()) {
        const bool want = s == home_ || dragging_ || box_.intersects(s->geometry());
        OverlayWindow *w = want ? ensureWindow(s) : windows_.value(s);
        if (!w)
            continue;
        if (want) {
            w->map();
            w->applyInputRegion();
        } else {
            w->unmap();
        }
    }
}

void OverlayHub::updateAll(const QRect &oldBox) {
    const QRect dirty = oldBox.united(box_).adjusted(-2, -2, 2, 2);
    for (OverlayWindow *w : std::as_const(windows_))
        w->refresh(dirty);
}

void OverlayHub::show(QScreen *home, const QRect &box) {
    const bool homeChanged = home != home_;
    shown_ = true;
    home_ = home;
    const QRect old = box_;
    box_ = box;
    syncWindows();
    updateAll(old);
    if (homeChanged || old.size() != box.size())
        emit exposedChanged();
}

void OverlayHub::park() {
    shown_ = false;
    syncWindows();
    qInfo("[window] parked (pinned output absent or hidden)");
}

bool OverlayHub::isVisible() const {
    const OverlayWindow *w = homeWindow();
    return shown_ && w && w->mapped();
}

void OverlayHub::setBox(const QRect &box) {
    if (box == box_)
        return;
    const QRect old = box_;
    box_ = box;
    syncWindows();
    updateAll(old);
    if (old.size() != box.size())
        emit exposedChanged(); // 歌词按新尺寸重画
}

void OverlayHub::setHome(QScreen *home) {
    if (home == home_)
        return;
    qInfo("[window] home %s -> %s", home_ ? qPrintable(home_->name()) : "-", home ? qPrintable(home->name()) : "-");
    home_ = home;
    syncWindows();
    updateAll(box_);
    emit exposedChanged(); // 缩放比可能不同, 按主屏重新出图
}

void OverlayHub::setClickThrough(bool on) {
    if (on == clickThrough_)
        return;
    clickThrough_ = on;
    // 刚锁上时让解锁按钮留一会儿, 用户知道去哪解锁 (同 HX-Music showUnlockTmp)
    lockLinger_ = on;
    if (on)
        lingerTimer_.start();
    for (OverlayWindow *w : std::as_const(windows_))
        if (w->mapped())
            w->applyInputRegion();
    updateAll(box_);
    qInfo("[window] click-through=%d (input %s)", on, on ? "lock button" : "lyrics box");
}

void OverlayHub::setOverlayLayer(bool on) {
    overlayLayer_ = on;
    for (OverlayWindow *w : std::as_const(windows_))
        w->setLayer(on);
}

void OverlayHub::setFullscreenState(bool on) {
    fullscreen_ = on;
    updateAll(box_);
}

void OverlayHub::setFrame(const QImage &frame, const QRectF &drawnPx) {
    if (frame.isNull() && frame_.isNull())
        return;
    frame_ = frame;
    const qreal dpr = frame.isNull() ? 1.0 : frame.devicePixelRatio();
    drawn_ = frame.isNull() ? QRectF() : QRectF(drawnPx.topLeft() / dpr, drawnPx.size() / dpr);
    const QRect lyrics = box_.adjusted(0, kBarHeight, 0, 0);
    for (OverlayWindow *w : std::as_const(windows_))
        w->refresh(lyrics); // 只重画歌词区, 整屏 surface 其余部分不动
}

void OverlayHub::setStatusText(const QString &text) {
    if (text == statusText_)
        return;
    statusText_ = text;
    const QRect lyrics = box_.adjusted(0, kBarHeight, 0, 0);
    for (OverlayWindow *w : std::as_const(windows_))
        w->refresh(lyrics);
}

QSize OverlayHub::lyricsSize() const {
    return QSize(box_.width(), std::max(1, box_.height() - kBarHeight));
}

qreal OverlayHub::devicePixelRatio() const {
    const OverlayWindow *w = homeWindow();
    if (w && w->isExposed())
        return w->devicePixelRatio();
    return home_ ? home_->devicePixelRatio() : 1.0;
}

void OverlayHub::setNowPlaying(const QString &title, bool playing) {
    if (title == title_ && playing == playing_)
        return;
    title_ = title;
    playing_ = playing;
    if (!clickThrough_)
        updateAll(box_);
}

void OverlayHub::flash(const QString &text) {
    flash_ = text;
    flashTimer_.start();
    updateAll(box_);
}

void OverlayHub::hoverChanged(OverlayWindow *w, bool in) {
    if (in ? hovered_.contains(w) : !hovered_.remove(w))
        return;
    if (in) {
        hovered_.insert(w);
        lingerTimer_.stop();
        lockLinger_ = false;
    } else if (hovered_.isEmpty() && clickThrough_) {
        lockLinger_ = true;
        lingerTimer_.start();
    }
    if (clickThrough_)
        updateAll(box_);
}

bool OverlayHub::lockVisible() const {
    return !clickThrough_ || hovered() || lockLinger_;
}

void OverlayHub::beginDrag() {
    dragging_ = true;
    syncWindows(); // 其它屏的 surface 先映射好, 框一过界就能画出来
}

void OverlayHub::endDrag() {
    dragging_ = false;
    // 控制器在 rectFinished 里定主屏并把框放进屏内, 之后 syncWindows 会取消映射不再压着的屏
}

} // namespace hxdl
