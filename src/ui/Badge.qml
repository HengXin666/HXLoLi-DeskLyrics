// 小标签: 浅色底 + 同色字
import QtQuick

Rectangle {
    property alias text: t.text
    property color tint: Theme.accent
    implicitWidth: t.implicitWidth + 14
    implicitHeight: 20
    radius: 10
    color: Qt.rgba(tint.r, tint.g, tint.b, 0.14)
    Text { id: t; anchors.centerIn: parent; color: parent.tint; font.pixelSize: 11 }
}
