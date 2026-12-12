// 底部播放条: 当前曲目 | 播放控制与进度 | 歌词版本, 桌面歌词, 锁, 音量
import QtQuick
import QtQuick.Layouts

Item {
    id: pb
    implicitHeight: 88

    function fmt(ms) {
        if (ms <= 0 || isNaN(ms)) return "0:00";
        const s = Math.floor(ms / 1000);
        return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0");
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 18
        anchors.rightMargin: 18
        spacing: 18

        RowLayout {
            Layout.preferredWidth: 280
            spacing: 12
            Cover {
                source: player.cover
                size: 56
                // 播放时封面轻微呼吸
                SequentialAnimation on scale {
                    running: player.playing
                    loops: Animation.Infinite
                    NumberAnimation { to: 1.04; duration: 1600; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 1.0; duration: 1600; easing.type: Easing.InOutSine }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: player.title
                    color: Theme.text
                    font.pixelSize: 15
                    font.bold: true
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    text: player.status !== "" ? player.status : player.artist
                    color: player.status !== "" ? Theme.gold : Theme.textDim
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 10
                IconButton {
                    path: [Theme.icon.repeat, Theme.icon.repeatOne, Theme.icon.shuffle][player.mode]
                    tip: ["列表循环", "单曲循环", "随机播放"][player.mode]
                    active: player.mode !== 0
                    onClicked: player.cycleMode()
                }
                IconButton { path: Theme.icon.prev; tip: "上一首"; onClicked: player.prev() }
                IconButton {
                    size: 46
                    iconSize: 24
                    filled: true
                    path: player.playing ? Theme.icon.pause : Theme.icon.play
                    tip: player.playing ? "暂停" : "播放"
                    onClicked: player.toggle()
                }
                IconButton { path: Theme.icon.next; tip: "下一首"; onClicked: player.next() }
                IconButton {
                    path: Theme.icon.lyrics
                    tip: player.lyricLabels.length > 1 ? "切换歌词: " + player.lyricLabels[player.lyricIndex] : "只有一份歌词"
                    enabled: player.lyricLabels.length > 1
                    onClicked: player.cycleLyric()
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Text { text: pb.fmt(seek.pressed ? seek.value : player.position); color: Theme.textFaint; font.pixelSize: 11 }
                ThinSlider {
                    id: seek
                    Layout.fillWidth: true
                    from: 0
                    to: Math.max(1, player.duration)
                    buffer: player.buffering
                    onPressedChanged: if (!pressed) player.seek(value)
                    Binding on value { when: !seek.pressed; value: player.position }
                }
                Text { text: pb.fmt(player.duration); color: Theme.textFaint; font.pixelSize: 11 }
            }
        }

        RowLayout {
            Layout.preferredWidth: 280
            spacing: 4
            Item { Layout.fillWidth: true }
            Badge {
                visible: player.lyricIndex >= 0
                text: player.lyricIndex >= 0 ? player.lyricLabels[player.lyricIndex] : ""
                tint: Theme.textDim
            }
            IconButton {
                path: Theme.icon.desktop
                tip: app.overlayShown ? "隐藏桌面歌词" : "显示桌面歌词"
                active: app.overlayShown
                onClicked: app.overlayShown = !app.overlayShown
            }
            IconButton {
                path: Theme.icon.lock
                tip: app.locked ? "桌面歌词已锁定, 点击解锁" : "锁定桌面歌词 (点击穿透)"
                active: app.locked
                enabled: app.overlayShown
                onClicked: app.locked = !app.locked
            }
            IconButton { path: Theme.icon.volume; size: 30; iconSize: 18; tip: Math.round(player.volume * 100) + "%"; onClicked: player.volume = player.volume > 0 ? 0 : 0.8 }
            ThinSlider {
                Layout.preferredWidth: 90
                from: 0
                to: 1
                value: player.volume
                fill: Theme.textDim
                onMoved: player.volume = value
            }
        }
    }
}
