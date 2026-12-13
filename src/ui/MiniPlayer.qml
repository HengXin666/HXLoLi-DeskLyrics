// 写作页左下角的迷你播放器: 顶边进度, 封面与歌名, 时间与上一首 / 播放 / 下一首; 可展开回完整播放条或隐藏
import QtQuick
import QtQuick.Layouts

Item {
    id: mp
    signal expand()
    signal hide()
    implicitHeight: 104

    Rectangle { width: parent.width; height: 1; color: Theme.border }

    ThinSlider {
        id: seek
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: -9
        implicitHeight: 22
        from: 0
        to: Math.max(1, player.duration)
        onPressedChanged: if (!pressed) player.seek(value)
        Binding on value { when: !seek.pressed; value: player.position }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 8
        anchors.topMargin: 14
        anchors.bottomMargin: 8
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Cover { source: player.cover; size: 40 }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                MarqueeText {
                    Layout.fillWidth: true
                    text: player.current >= 0 ? player.title : "没有在放"
                    color: Theme.text
                    font.pixelSize: 13
                    font.bold: true
                    running: titleHover.hovered
                    HoverHandler { id: titleHover }
                }
                Text {
                    Layout.fillWidth: true
                    text: player.artist
                    color: Theme.textDim
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }
            }
            IconButton { size: 24; iconSize: 16; rotation: 180; path: Theme.icon.expand; tip: "展开成完整播放条"; onClicked: mp.expand() }
            IconButton { size: 24; iconSize: 12; path: Theme.icon.close; tip: "隐藏播放器 (更多菜单里可恢复)"; onClicked: mp.hide() }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Text {
                Layout.fillWidth: true
                text: fmt(seek.pressed ? seek.value : player.position) + " / " + fmt(player.duration)
                color: Theme.textFaint
                font.pixelSize: 11
                font.features: { "tnum": 1 }
                function fmt(ms) {
                    if (ms <= 0 || isNaN(ms)) return "0:00";
                    const s = Math.floor(ms / 1000);
                    return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0");
                }
            }
            IconButton { size: 30; iconSize: 18; path: Theme.icon.prev; tip: "上一首"; onClicked: player.prev() }
            IconButton {
                size: 34
                iconSize: 18
                filled: true
                path: player.playing ? Theme.icon.pause : Theme.icon.play
                tip: player.playing ? "暂停" : "播放"
                onClicked: player.toggle()
            }
            IconButton { size: 30; iconSize: 18; path: Theme.icon.next; tip: "下一首"; onClicked: player.next() }
        }
    }
}
