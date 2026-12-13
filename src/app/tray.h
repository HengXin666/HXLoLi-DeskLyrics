// 托盘图标: 左键打开播放器; 菜单里有写作窗口, 播放控制, 桌面歌词的显示, 锁定, 层级, 显示器, 自启, 更新与退出
#pragma once

#include <QObject>

class KStatusNotifierItem;
class QMenu;

namespace hxdl {

class App;

class Tray : public QObject {
    Q_OBJECT
public:
    explicit Tray(App *app, QObject *parent = nullptr);

private:
    void rebuildMenu();
    void onUpdate();

    App *app_;
    KStatusNotifierItem *sni_;
    QMenu *menu_;
};

} // namespace hxdl
