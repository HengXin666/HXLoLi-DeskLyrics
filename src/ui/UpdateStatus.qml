// 设置页的更新一行: 当前版本与状态, 下载进度, 按状态给出 检查 / 安装 / 重启 按钮
import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root
    Layout.fillWidth: true
    spacing: 8

    readonly property string st: updater.state
    readonly property var action: st === "available" ? { t: "下载并安装", f: () => updater.install() }
        : st === "ready" ? { t: "立即重启", f: () => updater.restart() }
        : st === "error" && updater.latest !== "" ? { t: "重试", f: () => updater.install() }
        : st === "checking" || st === "downloading" || st === "unsupported" ? null
        : { t: "检查更新", f: () => updater.check() }

    RowLayout {
        Layout.fillWidth: true
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Text { text: "当前版本 " + app.version; color: Theme.text; font.pixelSize: 13 }
            Text {
                Layout.fillWidth: true
                text: updater.message
                visible: text.length > 0
                wrapMode: Text.Wrap
                color: root.st === "error" ? "#ff8a8a" : root.st === "available" || root.st === "ready" ? Theme.accent : Theme.textFaint
                font.pixelSize: 11
            }
        }
        Text {
            visible: updater.notesUrl !== "" && (root.st === "available" || root.st === "ready")
            text: "更新说明"
            color: notesArea.containsMouse ? Theme.accent : Theme.textDim
            font.pixelSize: 12
            MouseArea { id: notesArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: Qt.openUrlExternally(updater.notesUrl) }
        }
        Rectangle {
            visible: root.action !== null
            implicitWidth: label.implicitWidth + 28
            implicitHeight: 28
            radius: 14
            color: btnArea.containsMouse ? Theme.accentDark : Theme.accent
            Behavior on color { ColorAnimation { duration: Theme.dur } }
            Text { id: label; anchors.centerIn: parent; text: root.action ? root.action.t : ""; color: "#17151a"; font.pixelSize: 12; font.bold: true }
            MouseArea { id: btnArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.action.f() }
        }
    }
    Rectangle {
        visible: root.st === "downloading"
        Layout.fillWidth: true
        implicitHeight: 4
        radius: 2
        color: Theme.surface2
        Rectangle { width: parent.width * updater.progress; height: parent.height; radius: 2; color: Theme.accent }
    }
}
