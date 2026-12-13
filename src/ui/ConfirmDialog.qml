// 确认框: 标题, 一句说明, 取消与确认; 危险操作的确认按钮用红色
import QtQuick
import QtQuick.Layouts

HxPopup {
    id: dlg
    width: 400
    property string title
    property string text
    property string confirmText: "确定"
    property bool danger: false
    signal confirmed()

    contentItem: ColumnLayout {
        spacing: 14
        Text { text: dlg.title; color: Theme.text; font.pixelSize: 17; font.bold: true }
        Text {
            Layout.fillWidth: true
            text: dlg.text
            color: Theme.textDim
            font.pixelSize: 13
            wrapMode: Text.WrapAnywhere
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 10
            Item { Layout.fillWidth: true }
            PillButton { text: "取消"; onClicked: dlg.close() }
            PillButton {
                text: dlg.confirmText
                kind: dlg.danger ? "danger" : "accent"
                onClicked: { dlg.close(); dlg.confirmed(); }
            }
        }
    }
}
