#include "app/tray.h"

#include "app/app_names.h"

#include "app/app.h"
#include "app/controller.h"
#include "player/player.h"
#include "update/updater.h"

#include <KStatusNotifierItem>
#include <QActionGroup>
#include <QGuiApplication>
#include <QIcon>
#include <QMenu>
#include <QScreen>

namespace hxdl {

Tray::Tray(App *app, QObject *parent)
    : QObject(parent), app_(app), sni_(new KStatusNotifierItem(kAppId, this)), menu_(new QMenu) {
    sni_->setTitle(kDisplayName);
    sni_->setIconByPixmap(QIcon(kAppIcon));
    sni_->setCategory(KStatusNotifierItem::ApplicationStatus);
    sni_->setStatus(KStatusNotifierItem::Active);
    sni_->setStandardActionsEnabled(false);
    sni_->setContextMenu(menu_);
    connect(sni_, &KStatusNotifierItem::activateRequested, app_, [this](bool, const QPoint &) { app_->showMain(); });
    // 菜单项的信号里会改状态, 排队重建以免删掉正在发信号的 QAction
    Controller *ctl = app_->controller();
    Player *player = app_->player();
    connect(ctl, &Controller::stateChanged, this, &Tray::rebuildMenu, Qt::QueuedConnection);
    connect(player, &Player::playingChanged, this, &Tray::rebuildMenu, Qt::QueuedConnection);
    connect(player, &Player::trackChanged, this, &Tray::rebuildMenu, Qt::QueuedConnection);
    connect(app_->updater(), &Updater::changed, this, &Tray::onUpdate, Qt::QueuedConnection);
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &Tray::rebuildMenu);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &Tray::rebuildMenu, Qt::QueuedConnection);
    rebuildMenu();
}

void Tray::rebuildMenu() {
    menu_->clear();
    Controller *ctl = app_->controller();
    Player *player = app_->player();
    const auto &cfg = ctl->config();

    menu_->addAction(QIcon::fromTheme(QStringLiteral("window")), QStringLiteral("打开播放器"), app_, &App::showMain);
    menu_->addAction(QIcon::fromTheme(QStringLiteral("document-edit")), QStringLiteral("写作"), app_, &App::openWriter);
    menu_->addAction(QIcon::fromTheme(player->playing() ? QStringLiteral("media-playback-pause")
                                                        : QStringLiteral("media-playback-start")),
                     player->playing() ? QStringLiteral("暂停") : QStringLiteral("播放"), player, &Player::toggle);
    menu_->addAction(QIcon::fromTheme(QStringLiteral("media-skip-backward")), QStringLiteral("上一首"), player,
                     &Player::prev);
    menu_->addAction(QIcon::fromTheme(QStringLiteral("media-skip-forward")), QStringLiteral("下一首"), player,
                     &Player::next);
    menu_->addSeparator();

    QAction *shown = menu_->addAction(QStringLiteral("显示桌面歌词"));
    shown->setCheckable(true);
    shown->setChecked(cfg.shown);
    connect(shown, &QAction::toggled, app_, &App::setOverlayShown);

    QAction *lock = menu_->addAction(QStringLiteral("锁定 (点击穿透)"));
    lock->setCheckable(true);
    lock->setChecked(cfg.locked);
    connect(lock, &QAction::toggled, app_, &App::setLocked);

    QAction *overlay = menu_->addAction(QStringLiteral("盖住全屏窗口 (Overlay 层)"));
    overlay->setCheckable(true);
    overlay->setChecked(cfg.overlayLayer);
    connect(overlay, &QAction::toggled, ctl, &Controller::setOverlayLayer);

    QMenu *screens = menu_->addMenu(QStringLiteral("显示在"));
    auto *group = new QActionGroup(screens);
    for (QScreen *s : QGuiApplication::screens()) {
        const QString name = s->name();
        QAction *a = screens->addAction(QStringLiteral("%1 (%2)").arg(name, identityOf(s).model));
        a->setCheckable(true);
        a->setChecked(name == ctl->currentConnector());
        group->addAction(a);
        connect(a, &QAction::triggered, ctl, [ctl, name] { ctl->moveTo(name); });
    }

    QAction *autostart = menu_->addAction(QStringLiteral("登录后自动启动"));
    autostart->setCheckable(true);
    autostart->setChecked(app_->autostart());
    connect(autostart, &QAction::toggled, app_, &App::setAutostart);

    Updater *up = app_->updater();
    if (up->stateValue() == Updater::State::Ready)
        menu_->addAction(QIcon::fromTheme(QStringLiteral("system-reboot")),
                         QStringLiteral("重启以使用 %1").arg(up->latest()), up, &Updater::restart);
    else if (up->stateValue() == Updater::State::Available)
        menu_->addAction(QIcon::fromTheme(QStringLiteral("download")), QStringLiteral("更新到 %1").arg(up->latest()),
                         up, &Updater::install);
    else if (up->supported())
        menu_->addAction(QIcon::fromTheme(QStringLiteral("view-refresh")), QStringLiteral("检查更新"), up,
                         &Updater::check);

    menu_->addSeparator();
    QAction *quit = menu_->addAction(QIcon::fromTheme(QStringLiteral("application-exit")), QStringLiteral("退出"));
    connect(quit, &QAction::triggered, app_, &App::quit);

    QString where = !cfg.shown                          ? QStringLiteral("桌面歌词已隐藏")
                    : ctl->currentConnector().isEmpty() ? QStringLiteral("钉住的显示器不在, 已隐藏")
                                                        : QStringLiteral("歌词在 ") + ctl->currentConnector();
    const QString now = player->current() >= 0 ? player->title() + QStringLiteral("\n") : QString();
    sni_->setToolTip(QIcon(kAppIcon), kDisplayName, now + where);
}

void Tray::onUpdate() {
    rebuildMenu();
    Updater *up = app_->updater();
    const auto st = up->stateValue();
    // 只在结果出来时提示一次; 手动检查时界面上已经能看到
    if (st == Updater::State::Available || st == Updater::State::Ready)
        sni_->showMessage(kDisplayName, up->message(), QStringLiteral("system-software-update"));
}

} // namespace hxdl
