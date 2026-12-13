// 设置页与性能页的分组卡片: 左上角小标题, 内容竖排
import QtQuick
import QtQuick.Layouts

Rectangle {
    default property alias content: inner.data
    property string title
    Layout.fillWidth: true
    implicitHeight: inner.implicitHeight + 44
    radius: Theme.radiusLg
    color: Theme.surface1
    border.color: Theme.border
    Text { x: 16; y: 12; text: parent.title; color: Theme.textFaint; font.pixelSize: 11; font.letterSpacing: 1 }
    ColumnLayout { id: inner; x: 16; y: 34; width: parent.width - 32; spacing: 8 }
}
