// 圆角胶囊按钮: accent 实心主色 (主要操作), tint 浅主色, plain 浅底; 可带左侧图标
import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes

Rectangle {
    id: root
    property string text
    property string icon: ""            // Theme.icon 里的路径
    property string kind: "plain"       // accent | tint | plain
    property int size: 36               // 高度; 设置页里用 28
    property string tip: ""
    signal clicked()

    readonly property bool hot: area.containsMouse && enabled
    readonly property color ink: kind === "accent" ? Theme.inkOnAccent : kind === "tint" ? Theme.accent : (hot ? Theme.text : Theme.textDim)

    implicitWidth: row.implicitWidth + (size >= 36 ? 36 : 24)
    implicitHeight: size
    radius: height / 2
    opacity: enabled ? 1 : 0.4
    color: kind === "accent" ? (area.pressed ? Theme.accentDark : Theme.accent)
         : kind === "tint" ? (hot ? Qt.rgba(1, 136 / 255, 1, 0.24) : Theme.accentSoft)
         : (hot ? Theme.surface2 : Theme.surface1)
    border.color: kind === "tint" ? Qt.rgba(1, 136 / 255, 1, 0.4) : kind === "plain" ? Theme.border : "transparent"
    scale: kind === "accent" && hot ? 1.03 : 1
    Behavior on color { ColorAnimation { duration: Theme.dur } }
    Behavior on scale { NumberAnimation { duration: Theme.dur } }

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 6
        Shape {
            visible: root.icon !== ""
            Layout.preferredWidth: 16
            Layout.preferredHeight: 16
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeWidth: -1
                fillColor: root.ink
                scale: Qt.size(16 / 24, 16 / 24)
                PathSvg { path: root.icon }
            }
        }
        Text {
            text: root.text
            color: root.ink
            font.pixelSize: root.size >= 36 ? 13 : 12
            font.bold: root.kind === "accent"
            Behavior on color { ColorAnimation { duration: Theme.dur } }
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
