// 侧栏项: 可带封面或图标, 右侧数量; 悬停与选中带过渡
import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes

Rectangle {
    id: nav
    property string text
    property string icon: ""       // Theme.icon 里的路径
    property url cover: ""         // 有封面时画封面
    property bool showCover: false
    property int count: -1
    property bool selected: false
    signal clicked()

    Layout.fillWidth: true
    implicitHeight: showCover ? 44 : 36
    radius: Theme.radiusSm
    color: selected ? Theme.accentSoft : (area.containsMouse ? Theme.surface1 : "transparent")
    Behavior on color { ColorAnimation { duration: Theme.dur } }

    // 选中时左侧的主色竖条
    Rectangle {
        width: 3
        height: nav.selected ? parent.height * 0.5 : 0
        radius: 2
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.accent
        Behavior on height { NumberAnimation { duration: Theme.dur; easing.type: Easing.OutCubic } }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        spacing: 10
        Cover {
            visible: nav.showCover
            source: nav.cover
            size: 30
        }
        Shape {
            visible: !nav.showCover && nav.icon !== ""
            Layout.preferredWidth: 18
            Layout.preferredHeight: 18
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeWidth: -1
                fillColor: nav.selected ? Theme.accent : Theme.textDim
                scale: Qt.size(18 / 24, 18 / 24)
                PathSvg { path: nav.icon }
            }
        }
        Text {
            id: label
            Layout.fillWidth: true
            text: nav.text
            color: nav.selected ? Theme.accent : (area.containsMouse ? Theme.text : Theme.textDim)
            font.pixelSize: 13
            elide: Text.ElideRight
            Behavior on color { ColorAnimation { duration: Theme.dur } }
        }
        Text {
            visible: nav.count >= 0
            text: nav.count
            color: Theme.textFaint
            font.pixelSize: 11
        }
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: nav.clicked()
    }
    ToolTipLite { text: nav.text; shown: area.containsMouse && label.truncated }
}
