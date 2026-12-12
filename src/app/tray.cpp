#include "app/tray.h"

#include "app/controller.h"

#include <KStatusNotifierItem>
#include <QActionGroup>
#include <QGuiApplication>
#include <QMenu>
#include <QScreen>

namespace hxdl {

Tray::Tray(Controller *ctl, QObject *parent)
    : QObject(parent), ctl_(ctl), sni_(new KStatusNotifierItem(QStringLiteral("hx-desk-lyrics"), this)),
      menu_(new QMenu) {
    sni_->setTitle(QStringLiteral("HXLoLi 桌面歌词"));
    sni_->setIconByName(QStringLiteral("view-media-lyrics"));
    sni_->setCategory(KStatusNotifierItem::ApplicationStatus);
    sni_->setStatus(KStatusNotifierItem::Active);
    sni_->setStandardActionsEnabled(false);
    sni_->setContextMenu(menu_);
    // 菜单项的信号里会改状态, 排队重建以免删掉正在发信号的 QAction
    connect(ctl_, &Controller::stateChanged, this, &Tray::rebuildMenu, Qt::QueuedConnection);
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &Tray::rebuildMenu);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &Tray::rebuildMenu, Qt::QueuedConnection);
    rebuildMenu();
}

void Tray::rebuildMenu() {
    menu_->clear();
    const auto &cfg = ctl_->config();

    QAction *lock = menu_->addAction(QStringLiteral("锁定 (点击穿透)"));
    lock->setCheckable(true);
    lock->setChecked(cfg.locked);
    connect(lock, &QAction::toggled, ctl_, &Controller::setLocked);

    QAction *overlay = menu_->addAction(QStringLiteral("盖住全屏窗口 (Overlay 层)"));
    overlay->setCheckable(true);
    overlay->setChecked(cfg.overlayLayer);
    connect(overlay, &QAction::toggled, ctl_, &Controller::setOverlayLayer);

    QMenu *screens = menu_->addMenu(QStringLiteral("显示在"));
    auto *group = new QActionGroup(screens);
    for (QScreen *s : QGuiApplication::screens()) {
        const QString name = s->name();
        QAction *a = screens->addAction(QStringLiteral("%1 (%2)").arg(name, identityOf(s).model));
        a->setCheckable(true);
        a->setChecked(name == ctl_->currentConnector());
        group->addAction(a);
        connect(a, &QAction::triggered, ctl_, [this, name] { ctl_->moveTo(name); });
    }

    menu_->addSeparator();
    QAction *quit = menu_->addAction(QIcon::fromTheme(QStringLiteral("application-exit")), QStringLiteral("退出"));
    connect(quit, &QAction::triggered, qGuiApp, &QGuiApplication::quit);

    const QString where = ctl_->currentConnector().isEmpty() ? QStringLiteral("钉住的显示器不在, 已隐藏")
                                                             : QStringLiteral("在 ") + ctl_->currentConnector();
    sni_->setToolTip(QStringLiteral("view-media-lyrics"), QStringLiteral("HXLoLi 桌面歌词"), where);
}

} // namespace hxdl
