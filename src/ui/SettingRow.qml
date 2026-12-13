// 设置的一行: 左边名称与说明, 右边放控件 (开关, 按钮, 输入框)
import QtQuick
import QtQuick.Layouts

RowLayout {
    id: row
    default property alias controls: right.data
    property string text
    property string hint
    property color hintColor: Theme.textFaint
    Layout.fillWidth: true
    spacing: 12
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 1
        Text { text: row.text; color: Theme.text; font.pixelSize: 13 }
        Text {
            Layout.fillWidth: true
            text: row.hint
            visible: text.length > 0
            color: row.hintColor
            font.pixelSize: 11
            wrapMode: Text.Wrap
        }
    }
    RowLayout { id: right; spacing: 4 }
}
