#include "app/controller.h"

#include <QGuiApplication>
#include <QScreen>

namespace hxdl {

Controller::Controller(OverlayConfig cfg, QObject *parent) : QObject(parent), cfg_(std::move(cfg)) {
    window_.setClickThrough(cfg_.locked);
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

WindowPlacement Controller::placementFor(QScreen *s) const {
    WindowPlacement p;
    p.screen = s;
    p.overlayLayer = cfg_.overlayLayer;
    if (cfg_.pinned) {
        p.anchor = cfg_.pinned->anchor;
        p.margin = {cfg_.pinned->marginX, cfg_.pinned->marginY};
        p.size = {cfg_.pinned->width, cfg_.pinned->height};
    }
    // 输出比浮层小时收窄, 不让 surface 超出输出
    const QSize avail = s->geometry().size();
    p.size = p.size.boundedTo(avail);
    return p;
}

void Controller::reconcile(const char *why) {
    QScreen *target = nullptr;
    int score = 0;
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
    window_.setLines(QStringLiteral("君の声が聞こえる ♪ HXLoLi 桌面歌词测试行"), info);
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

} // namespace hxdl
