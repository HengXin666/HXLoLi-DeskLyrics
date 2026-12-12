// 线条图标按钮: path 为 24 格的 SVG 路径 (Material 图标), 悬停变主色
import QtQuick
import QtQuick.Shapes

Item {
    id: root
    property string path
    property int size: 36
    property int iconSize: 20
    property bool active: false        // 开关类按钮打开时为主色
    property bool filled: false        // 主色实心圆底 (播放键)
    property string tip: ""
    signal clicked()

    implicitWidth: size
    implicitHeight: size
    opacity: enabled ? 1 : 0.35

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: root.filled ? (area.pressed ? Theme.accentDark : Theme.accent)
                           : (area.containsMouse ? Theme.surface2 : "transparent")
        Behavior on color { ColorAnimation { duration: 120 } }
    }

    Shape {
        width: root.iconSize
        height: root.iconSize
        anchors.centerIn: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: -1
            fillColor: root.filled ? "#17151a"
                                   : (root.active || area.containsMouse ? Theme.accent : Theme.text)
            scale: Qt.size(root.iconSize / 24, root.iconSize / 24)
            PathSvg { path: root.path }
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }

    ToolTipLite { text: root.tip; shown: area.containsMouse && root.tip.length > 0 }
}
