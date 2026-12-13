// 无边窗口的标题栏: 拖动移动, 双击最大化, 右侧最小化 / 最大化 / 关闭 (关闭只是收到托盘);
// 写作页收起侧栏后, 左边滑出程序图标与返回音乐, 中间换成写作页给的 tools (状态, 新建, 发布, 更多)
import QtQuick
import QtQuick.Layouts

Item {
    id: bar
    required property var window
    property bool writing: false
    property Component tools: null
    signal back()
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
        Row {
            id: back
            spacing: 10
            Layout.preferredWidth: bar.writing ? implicitWidth : 0
            Layout.rightMargin: bar.writing ? 10 : 0
            Behavior on Layout.preferredWidth { NumberAnimation { duration: Theme.durMed; easing.type: Easing.OutCubic } }
            clip: true
            opacity: bar.writing ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.durMed } }
            Image {
                anchors.verticalCenter: parent.verticalCenter
                source: "qrc:/icons/hxloli-studio.png"
                sourceSize: Qt.size(56, 56)
                width: 28
                height: 28
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: bar.window.openAbout() }
            }
            PillButton {
                anchors.verticalCenter: parent.verticalCenter
                size: 30
                icon: Theme.icon.chevronLeft
                text: "返回音乐"
                tip: "收起写作, 回到曲库"
                onClicked: bar.back()
            }
        }
        Loader {
            Layout.fillWidth: true
            visible: bar.writing
            active: bar.writing && !!bar.tools
            sourceComponent: bar.tools
        }
        Text {
            Layout.fillWidth: true
            visible: !bar.writing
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
