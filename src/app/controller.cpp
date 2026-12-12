#include "app/controller.h"

#include <QGuiApplication>
#include <QScreen>
#include <algorithm>

namespace hxdl {

Controller::Controller(OverlayConfig cfg, QObject *parent) : QObject(parent), cfg_(std::move(cfg)) {
    window_.setClickThrough(cfg_.locked);
    connect(&window_, &OverlayWindow::rectChanging, this, &Controller::setRect);
    connect(&window_, &OverlayWindow::rectFinished, this, &Controller::finishRect);
    connect(&window_, &OverlayWindow::dropped, this, &Controller::dropAt);
}

void Controller::start() {
    connect(qGuiApp, &QGuiApplication::screenAdded, this, [this](QScreen *s) {
        qInfo("[ctl] screenAdded %s", qPrintable(s->name()));
        reconcile("screenAdded");
    });
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this](QScreen *s) {
        qInfo("[ctl] screenRemoved %s", qPrintable(s->name()));
        // 先放下 surface, 避免 Qt 把窗口挪到别的屏
        if (s->name() == current_) {
            window_.park();
            current_.clear();
        }
        reconcile("screenRemoved");
    });
    reconcile("start");
}

// 旧配置按九宫格锚点与边距存; 统一换算成相对输出左上角的矩形 (锚左上), 第一次挪动后按新格式写盘
WindowPlacement Controller::placementFor(QScreen *s) {
    WindowPlacement p;
    p.screen = s;
    p.overlayLayer = cfg_.overlayLayer;
    const QSize avail = s->geometry().size();
    PinnedPlacement pin = cfg_.pinned.value_or(PinnedPlacement{});
    QSize size = QSize(pin.width, pin.height).boundedTo(avail).expandedTo(OverlayWindow::kMinSize);
    int x = pin.marginX;
    int y = pin.marginY;
    const Anchor9 a = pin.anchor;
    const bool left = a == Anchor9::TopLeft || a == Anchor9::Left || a == Anchor9::BottomLeft;
    const bool right = a == Anchor9::TopRight || a == Anchor9::Right || a == Anchor9::BottomRight;
    const bool top = a == Anchor9::TopLeft || a == Anchor9::Top || a == Anchor9::TopRight;
    const bool bottom = a == Anchor9::BottomLeft || a == Anchor9::Bottom || a == Anchor9::BottomRight;
    if (!left)
        x = right ? avail.width() - size.width() - pin.marginX : (avail.width() - size.width()) / 2;
    if (!top)
        y = bottom ? avail.height() - size.height() - pin.marginY : (avail.height() - size.height()) / 2;
    // 换了分辨率或缩放比后不让浮层跑出屏幕
    x = std::clamp(x, 0, std::max(0, avail.width() - size.width()));
    y = std::clamp(y, 0, std::max(0, avail.height() - size.height()));
    p.rect = QRect(QPoint(x, y), size);
    return p;
}

QSize Controller::outputSize() const {
    QScreen *s = screenByConnector(current_);
    return s ? s->geometry().size() : QSize();
}

void Controller::reconcile(const char *why) {
    QScreen *target = nullptr;
    int score = 0;
    if (!cfg_.shown) {
        if (window_.isVisible())
            window_.park();
        current_.clear();
        qInfo("[ctl] reconcile(%s): hidden by user", why);
        emit stateChanged();
        return;
    }
    if (cfg_.pinned) {
        target = findScreen(cfg_.pinned->output, &score);
    } else {
        target = QGuiApplication::primaryScreen();
        score = -1;
    }
    const QString name = target ? target->name() : QString();
    qInfo("[ctl] reconcile(%s): pinned=%s target=%s score=%d", why,
          cfg_.pinned ? qPrintable(cfg_.pinned->output.connector) : "(none, primary)",
          target ? qPrintable(name) : "(absent)", score);
    if (!target) {
        if (!current_.isEmpty() || window_.isVisible())
            window_.park();
        current_.clear();
        emit stateChanged();
        return;
    }
    if (name == current_ && window_.isVisible())
        return;
    if (name != current_ && beforeFullscreen_) {
        beforeFullscreen_.reset();
        window_.setFullscreenState(false);
    }
    window_.place(placementFor(target));
    current_ = name;
    refreshLines();
    emit stateChanged();
}

void Controller::refreshLines() {
    if (current_.isEmpty())
        return;
    const QString info = QStringLiteral("%1 · %2 · %3")
                             .arg(current_)
                             .arg(cfg_.overlayLayer ? QStringLiteral("overlay") : QStringLiteral("top"))
                             .arg(cfg_.locked ? QStringLiteral("locked") : QStringLiteral("unlocked"));
    window_.setInfo(info);
}

void Controller::setLocked(bool locked) {
    cfg_.locked = locked;
    window_.setClickThrough(locked);
    refreshLines();
    saveConfig(cfg_);
    emit stateChanged();
}

void Controller::setOverlayLayer(bool on) {
    cfg_.overlayLayer = on;
    window_.setOverlayLayer(on);
    refreshLines();
    saveConfig(cfg_);
    emit stateChanged();
}

void Controller::moveTo(const QString &connector) {
    QScreen *s = screenByConnector(connector);
    if (!s)
        return;
    PinnedPlacement pin = cfg_.pinned.value_or(PinnedPlacement{});
    pin.output = identityOf(s);
    cfg_.pinned = pin;
    saveConfig(cfg_);
    current_.clear();
    reconcile("moveTo");
}

void Controller::setShown(bool shown) {
    if (shown == cfg_.shown)
        return;
    cfg_.shown = shown;
    saveConfig(cfg_);
    reconcile(shown ? "show" : "hide");
}

// 拖动中允许歌词框伸出当前屏 (至少留 48 px 在屏内), 松手时按框的中心落在哪块屏决定去留
void Controller::setRect(const QRect &r) {
    const QSize avail = outputSize();
    QRect c = r;
    if (avail.isValid()) {
        constexpr int kKeep = 48;
        c.setSize(c.size().boundedTo(avail));
        c.moveLeft(std::clamp(c.left(), kKeep - c.width(), avail.width() - kKeep));
        c.moveTop(std::clamp(c.top(), kKeep - c.height(), avail.height() - kKeep));
    }
    window_.setRect(c);
}

// 框完整放回屏内
static QRect fitInside(QRect r, QSize avail) {
    r.setSize(r.size().boundedTo(avail));
    r.moveLeft(std::clamp(r.left(), 0, std::max(0, avail.width() - r.width())));
    r.moveTop(std::clamp(r.top(), 0, std::max(0, avail.height() - r.height())));
    return r;
}

void Controller::finishRect(const QRect &r) {
    if (beforeFullscreen_)
        return; // 铺满屏幕是临时状态, 不写盘
    PinnedPlacement pin = cfg_.pinned.value_or(PinnedPlacement{});
    if (!cfg_.pinned)
        if (QScreen *s = screenByConnector(current_))
            pin.output = identityOf(s);
    pin.anchor = Anchor9::TopLeft;
    pin.marginX = r.x();
    pin.marginY = r.y();
    pin.width = r.width();
    pin.height = r.height();
    cfg_.pinned = pin;
    saveConfig(cfg_);
    qInfo("[ctl] rect %d,%d %dx%d saved", r.x(), r.y(), r.width(), r.height());
}

void Controller::dropAt(QPoint pointer, QPoint grab) {
    Q_UNUSED(grab);
    QScreen *from = screenByConnector(current_);
    if (!from) {
        finishRect(window_.placedRect());
        return;
    }
    // 输出的逻辑几何就是 KDE 显示设置里的排布; 框的中心 (其次指针) 换算到全局后看落在哪块屏
    const QPoint origin = from->geometry().topLeft();
    const QRect box = window_.placedRect();
    const QPoint center = origin + box.center();
    QScreen *to = QGuiApplication::screenAt(center);
    if (!to)
        to = QGuiApplication::screenAt(origin + pointer);
    qInfo("[ctl] drop: pointer %d,%d center %d,%d -> %s", origin.x() + pointer.x(), origin.y() + pointer.y(),
          center.x(), center.y(), to ? qPrintable(to->name()) : "(none)");
    if (!to || to == from) {
        const QRect in = fitInside(box, from->geometry().size());
        window_.setRect(in);
        finishRect(in);
        return;
    }
    QRect r = box;
    r.moveCenter(center - to->geometry().topLeft());
    r = fitInside(r, to->geometry().size());
    qInfo("[ctl] dropped on %s at %d,%d", qPrintable(to->name()), r.x(), r.y());
    PinnedPlacement pin = cfg_.pinned.value_or(PinnedPlacement{});
    pin.output = identityOf(to);
    pin.anchor = Anchor9::TopLeft;
    pin.marginX = r.x();
    pin.marginY = r.y();
    pin.width = r.width();
    pin.height = r.height();
    cfg_.pinned = pin;
    beforeFullscreen_.reset();
    window_.setFullscreenState(false);
    saveConfig(cfg_);
    current_.clear();
    reconcile("dropped on another output");
}

void Controller::centerHorizontally() {
    const QSize avail = outputSize();
    if (!avail.isValid())
        return;
    QRect r = window_.placedRect();
    r.moveLeft((avail.width() - r.width()) / 2);
    window_.setRect(r);
    finishRect(r);
}

void Controller::toggleFullscreen() {
    const QSize avail = outputSize();
    if (!avail.isValid())
        return;
    if (beforeFullscreen_) {
        const QRect back = *beforeFullscreen_;
        beforeFullscreen_.reset();
        window_.setFullscreenState(false);
        window_.setRect(back);
        finishRect(back);
        return;
    }
    beforeFullscreen_ = window_.placedRect();
    window_.setFullscreenState(true);
    window_.setRect(QRect(QPoint(0, 0), avail));
}

} // namespace hxdl
