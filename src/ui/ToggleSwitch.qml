// 开关: 打开为主色; 点击只发 toggled, 由使用方改 checked
import QtQuick

Rectangle {
    id: sw
    property bool checked
    signal toggled(bool on)

    implicitWidth: 40
    implicitHeight: 22
    radius: 11
    opacity: enabled ? 1 : 0.4
    color: checked ? Theme.accent : Theme.surface2
    Behavior on color { ColorAnimation { duration: Theme.dur } }
    Rectangle {
        width: 16; height: 16; radius: 8; y: 3
        x: sw.checked ? sw.width - width - 3 : 3
        color: sw.checked ? Theme.inkOnAccent : Theme.textDim
        Behavior on x { NumberAnimation { duration: Theme.dur; easing.type: Easing.OutCubic } }
    }
    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: sw.toggled(!sw.checked) }
}
