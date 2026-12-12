// 排序下拉: 自绘深色圆角浮层, 当前项粉色带勾, 悬停高亮; 替掉 Basic 风格的白底 Menu
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Popup {
    id: menu
    property var options: []
    property int current: 0
    signal picked(int index)

    padding: 6
    width: 168
    // 不透明底 + 一圈阴影, 浮在列表上方不透出下面的歌
    background: Item {
        Rectangle {
            anchors.fill: parent
            anchors.margins: -1
            anchors.topMargin: 2
            anchors.bottomMargin: -5
            radius: Theme.radiusMd + 2
            color: Qt.rgba(0, 0, 0, 0.45)
        }
        Rectangle {
            anchors.fill: parent
            radius: Theme.radiusMd
            color: "#211e26"
            border.color: Theme.borderStrong
        }
    }
    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.dur }
        NumberAnimation { property: "scale"; from: 0.96; to: 1; duration: Theme.dur; easing.type: Easing.OutCubic }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.dur } }

    contentItem: ColumnLayout {
        spacing: 2
        Repeater {
            model: menu.options
            delegate: Rectangle {
                id: item
                required property string modelData
                required property int index
                readonly property bool on: index === menu.current
                Layout.fillWidth: true
                implicitHeight: 34
                radius: 8
                color: area.containsMouse ? "#2e2934" : item.on ? "#28232d" : "#211e26"
                Behavior on color { ColorAnimation { duration: Theme.dur } }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 10
                    Text {
                        Layout.fillWidth: true
                        text: item.modelData
                        color: item.on ? Theme.accent : Theme.text
                        font.pixelSize: 13
                    }
                    Text {
                        visible: item.on
                        text: "✓"
                        color: Theme.accent
                        font.pixelSize: 13
                    }
                }
                MouseArea {
                    id: area
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        menu.picked(item.index);
                        menu.close();
                    }
                }
            }
        }
    }
}
