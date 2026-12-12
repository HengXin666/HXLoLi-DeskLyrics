// 无边窗口的标题栏: 拖动移动, 双击最大化, 右侧最小化 / 最大化 / 关闭 (关闭只是收到托盘)
import QtQuick
import QtQuick.Layouts

Item {
    id: bar
    required property var window
    implicitHeight: 44

    DragHandler {
        target: null
        grabPermissions: PointerHandler.TakeOverForbidden
        onActiveChanged: if (active) bar.window.startSystemMove()
    }
    TapHandler {
        acceptedButtons: Qt.LeftButton
        onDoubleTapped: bar.window.toggleMaximized()
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 8
        spacing: 4
        Text {
            Layout.fillWidth: true
            text: player.current >= 0 ? player.title + (player.artist ? "  ·  " + player.artist : "") : ""
            color: Theme.textFaint
            font.pixelSize: 12
            elide: Text.ElideRight
            opacity: text.length ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.durMed } }
        }
        IconButton { size: 32; iconSize: 16; path: Theme.icon.info; tip: "关于"; onClicked: bar.window.openAbout() }
        IconButton { size: 32; iconSize: 16; path: Theme.icon.minimize; tip: "最小化"; onClicked: bar.window.showMinimized() }
        IconButton {
            size: 32
            iconSize: 14
            path: bar.window.visibility === Window.Maximized ? Theme.icon.restore : Theme.icon.maximize
            tip: bar.window.visibility === Window.Maximized ? "还原" : "最大化"
            onClicked: bar.window.toggleMaximized()
        }
        IconButton { size: 32; iconSize: 16; path: Theme.icon.close; tip: "关闭 (留在托盘)"; onClicked: bar.window.close() }
    }
}
