// 居中的模态浮层: 深色圆角底, 背后压暗, 出现时淡入并略微放大; 关于, 文件夹选择, 新建, 发布都用它
import QtQuick
import QtQuick.Controls.Basic

Popup {
    modal: true
    anchors.centerIn: Overlay.overlay
    padding: 24
    background: Rectangle { radius: Theme.radiusLg; color: Theme.surface0; border.color: Theme.border }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.5) }
    enter: Transition {
        ParallelAnimation {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.dur }
            NumberAnimation { property: "scale"; from: 0.96; to: 1; duration: Theme.durMed; easing.type: Easing.OutCubic }
        }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.dur } }
}
