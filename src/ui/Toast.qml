// 窗口底部居中的短通知: show(text, isError), 几秒后淡出
import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes

Item {
    id: toast
    property string text
    property bool error: false
    function show(t, isError, ms) {
        text = t;
        error = !!isError;
        hide.interval = ms || (error ? 6000 : 3200);
        hide.restart();
        shown = true;
    }
    property bool shown: false

    anchors.horizontalCenter: parent.horizontalCenter
    width: Math.min(box.implicitWidth, parent.width - 80)
    height: box.implicitHeight
    z: 1000
    visible: opacity > 0
    opacity: shown ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: Theme.dur } }
    Timer { id: hide; onTriggered: toast.shown = false }

    Rectangle {
        anchors.fill: box
        anchors.topMargin: 3
        anchors.bottomMargin: -5
        radius: Theme.radiusMd + 2
        color: Qt.rgba(0, 0, 0, 0.45)
    }
    Rectangle {
        id: box
        width: parent.width
        implicitWidth: row.implicitWidth + 32
        implicitHeight: row.implicitHeight + 18
        radius: Theme.radiusMd
        color: Theme.popupBg
        border.color: toast.error ? Theme.danger : Theme.borderStrong
        RowLayout {
            id: row
            anchors.centerIn: parent
            width: Math.min(implicitWidth, box.width - 32)
            spacing: 8
            Shape {
                Layout.preferredWidth: 16
                Layout.preferredHeight: 16
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeWidth: -1
                    fillColor: toast.error ? Theme.danger : Theme.accent
                    scale: Qt.size(16 / 24, 16 / 24)
                    PathSvg { path: toast.error ? Theme.icon.error : Theme.icon.check }
                }
            }
            Text {
                Layout.fillWidth: true
                text: toast.text
                color: toast.error ? Theme.danger : Theme.text
                font.pixelSize: 13
                elide: Text.ElideRight
            }
        }
    }
}
