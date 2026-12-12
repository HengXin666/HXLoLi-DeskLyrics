// 托盘图标: 锁定 (点击穿透), 置顶层, 选择显示器, 退出
#pragma once

#include <QObject>

class KStatusNotifierItem;
class QMenu;

namespace hxdl {

class Controller;

class Tray : public QObject {
    Q_OBJECT
public:
    explicit Tray(Controller *ctl, QObject *parent = nullptr);

private:
    void rebuildMenu();

    Controller *ctl_;
    KStatusNotifierItem *sni_;
    QMenu *menu_;
};

} // namespace hxdl
