// 侧栏项, 也是写作页文件树的行: 可带封面或图标, 右侧数量; 悬停与选中带过渡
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
    property int indent: 0         // 文件树的层级缩进
    property bool dense: false     // 文件树用的矮行
    signal clicked()

    Layout.fillWidth: true
    implicitHeight: showCover ? 44 : dense ? 30 : 36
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
        anchors.leftMargin: 10 + nav.indent
        anchors.rightMargin: 10
        spacing: nav.dense ? 8 : 10
        Cover {
            visible: nav.showCover
            source: nav.cover
            size: 30
        }
        Shape {
            id: navIcon
            visible: !nav.showCover && nav.icon !== ""
            readonly property int px: nav.dense ? 16 : 18
            Layout.preferredWidth: px
            Layout.preferredHeight: px
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeWidth: -1
                fillColor: nav.selected ? Theme.accent : Theme.textDim
                scale: Qt.size(navIcon.px / 24, navIcon.px / 24)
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
