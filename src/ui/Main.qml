// 播放器主窗口: 左侧来源与分组, 中间曲目列表, 底部播放条; 关窗只是隐藏, 托盘里还在
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1120
    height: 720
    minimumWidth: 860
    minimumHeight: 540
    visible: false
    title: player.current >= 0 ? player.title + " · HXLoLi Music" : "HXLoLi Music"
    color: Theme.bg
    font.family: "Noto Sans CJK SC"

    function fmt(ms) {
        if (ms <= 0 || isNaN(ms)) return "0:00"
        const s = Math.floor(ms / 1000)
        return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0")
    }

    Shortcut { sequence: "Space"; onActivated: player.toggle() }
    Shortcut { sequence: "Ctrl+F"; onActivated: search.forceActiveFocus() }
    Shortcut { sequence: "Ctrl+Right"; onActivated: player.next() }
    Shortcut { sequence: "Ctrl+Left"; onActivated: player.prev() }

    FolderDialog {
        id: folderDialog
        title: "添加本地音乐目录"
        onAccepted: app.addMusicDir(selectedFolder)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // ---- 侧栏 ----
            Rectangle {
                Layout.preferredWidth: 232
                Layout.fillHeight: true
                color: Theme.surface0

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 6

                    RowLayout {
                        spacing: 10
                        Layout.bottomMargin: 14
                        Image {
                            source: "qrc:/icons/hx-desk-lyrics.png"
                            sourceSize: Qt.size(72, 72)
                            Layout.preferredWidth: 36
                            Layout.preferredHeight: 36
                            smooth: true
                        }
                        ColumnLayout {
                            spacing: 0
                            Text { text: "HXLoLi Music"; color: Theme.text; font.pixelSize: 16; font.bold: true }
                            Text { text: "v" + app.version; color: Theme.textFaint; font.pixelSize: 11 }
                        }
                    }

                    SectionLabel { text: "曲库" }
                    Repeater {
                        model: [{ t: "全部歌曲", o: 0 }, { t: "博客曲库", o: 1 }, { t: "本地音乐", o: 2 }]
                        delegate: NavItem {
                            required property var modelData
                            text: modelData.t
                            selected: tracks.origin === modelData.o && tracks.group === ""
                            onClicked: { tracks.origin = modelData.o; tracks.group = "" }
                        }
                    }

                    SectionLabel { text: "分组"; Layout.topMargin: 12 }
                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 2
                        model: tracks.groups
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                        delegate: NavItem {
                            required property string modelData
                            width: ListView.view.width
                            text: modelData
                            selected: tracks.group === modelData
                            onClicked: tracks.group = (tracks.group === modelData ? "" : modelData)
                        }
                    }

                    SectionLabel { text: "本地目录"; Layout.topMargin: 8 }
                    Repeater {
                        model: app.musicDirs
                        delegate: RowLayout {
                            required property string modelData
                            required property int index
                            Layout.fillWidth: true
                            Text {
                                Layout.fillWidth: true
                                text: modelData
                                color: Theme.textDim
                                font.pixelSize: 12
                                elide: Text.ElideMiddle
                            }
                            IconButton { size: 24; iconSize: 14; path: Theme.icon.close; tip: "移除"; onClicked: app.removeMusicDir(index) }
                        }
                    }
                    RowLayout {
                        spacing: 4
                        IconButton { path: Theme.icon.folderAdd; tip: "添加目录"; onClicked: folderDialog.open() }
                        IconButton { path: Theme.icon.refresh; tip: "刷新曲库"; onClicked: app.refreshLibrary() }
                    }
                }
                Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.border }
            }

            // ---- 曲目列表 ----
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                RowLayout {
                    Layout.fillWidth: true
                    Layout.margins: 18
                    spacing: 14

                    Rectangle {
                        Layout.preferredWidth: 320
                        Layout.preferredHeight: 38
                        radius: 19
                        color: Theme.surface1
                        border.color: search.activeFocus ? Theme.accent : Theme.border
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            IconButton { size: 20; iconSize: 18; path: Theme.icon.search; enabled: false; opacity: 0.6 }
                            TextField {
                                id: search
                                Layout.fillWidth: true
                                placeholderText: "搜索歌名, 歌手, 番剧"
                                placeholderTextColor: Theme.textFaint
                                color: Theme.text
                                font.pixelSize: 14
                                background: null
                                onTextChanged: tracks.query = text
                            }
                        }
                    }
                    Text {
                        text: (tracks.group !== "" ? tracks.group + " · " : "") + tracks.count + " 首"
                        color: Theme.textDim
                        font.pixelSize: 13
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: app.libraryStatus !== "" ? app.libraryStatus : player.status
                        color: Theme.gold
                        font.pixelSize: 12
                        visible: text.length > 0
                    }
                }

                ListView {
                    id: list
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.leftMargin: 10
                    Layout.rightMargin: 10
                    clip: true
                    model: tracks
                    spacing: 2
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    delegate: TrackRow {
                        width: list.width
                        onActivated: tracks.play(index)
                    }
                    Text {
                        anchors.centerIn: parent
                        visible: list.count === 0
                        text: tracks.origin === 2 ? "本地目录里还没有歌, 左下角添加目录" : "曲库加载中…"
                        color: Theme.textFaint
                        font.pixelSize: 14
                    }
                }
            }
        }

        // ---- 播放条 ----
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 92
            color: Theme.surface0
            Rectangle { width: parent.width; height: 1; color: Theme.border }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 18
                anchors.rightMargin: 18
                spacing: 18

                // 当前曲目
                RowLayout {
                    Layout.preferredWidth: 280
                    spacing: 12
                    Cover { source: player.cover; size: 56 }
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
                            text: player.artist
                            color: Theme.textDim
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }
                }

                // 控制与进度
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 10
                        IconButton {
                            path: [Theme.icon.repeat, Theme.icon.repeatOne, Theme.icon.shuffle][player.mode]
                            tip: ["列表循环", "单曲循环", "随机"][player.mode]
                            active: player.mode !== 0
                            onClicked: player.cycleMode()
                        }
                        IconButton { path: Theme.icon.prev; tip: "上一首"; onClicked: player.prev() }
                        IconButton {
                            size: 44
                            iconSize: 24
                            filled: true
                            path: player.playing ? Theme.icon.pause : Theme.icon.play
                            onClicked: player.toggle()
                        }
                        IconButton { path: Theme.icon.next; tip: "下一首"; onClicked: player.next() }
                        IconButton {
                            path: Theme.icon.lyrics
                            tip: player.lyricLabels.length > 1 ? "歌词: " + player.lyricLabels[player.lyricIndex] : "歌词"
                            enabled: player.lyricLabels.length > 1
                            onClicked: player.cycleLyric()
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text { text: win.fmt(seekBar.pressed ? seekBar.value : player.position); color: Theme.textFaint; font.pixelSize: 11 }
                        ThinSlider {
                            id: seekBar
                            Layout.fillWidth: true
                            from: 0
                            to: Math.max(1, player.duration)
                            buffer: player.buffering
                            onPressedChanged: if (!pressed) player.seek(value)
                            Binding on value { when: !seekBar.pressed; value: player.position }
                        }
                        Text { text: win.fmt(player.duration); color: Theme.textFaint; font.pixelSize: 11 }
                    }
                }

                // 歌词与音量
                RowLayout {
                    Layout.preferredWidth: 280
                    Layout.alignment: Qt.AlignRight
                    spacing: 6
                    Item { Layout.fillWidth: true }
                    Text {
                        visible: player.lyricLabels.length > 0
                        text: player.lyricIndex >= 0 ? player.lyricLabels[player.lyricIndex] : ""
                        color: Theme.textDim
                        font.pixelSize: 12
                        Layout.maximumWidth: 90
                        elide: Text.ElideRight
                    }
                    IconButton {
                        path: Theme.icon.desktop
                        tip: app.overlayShown ? "隐藏桌面歌词" : "显示桌面歌词"
                        active: app.overlayShown
                        onClicked: app.overlayShown = !app.overlayShown
                    }
                    IconButton {
                        path: Theme.icon.lock
                        tip: app.locked ? "桌面歌词已锁定 (点击穿透)" : "桌面歌词可拖动"
                        active: app.locked
                        enabled: app.overlayShown
                        onClicked: app.locked = !app.locked
                    }
                    IconButton { path: Theme.icon.volume; size: 30; iconSize: 18; enabled: false; opacity: 0.7 }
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
    }

    // 侧栏小标题
    component SectionLabel: Text {
        color: Theme.textFaint
        font.pixelSize: 11
        font.letterSpacing: 1
        Layout.leftMargin: 8
    }

    // 侧栏项
    component NavItem: Rectangle {
        id: nav
        property alias text: label.text
        property bool selected: false
        signal clicked()
        Layout.fillWidth: true
        height: 34
        radius: Theme.radiusSm
        color: selected ? Theme.accentSoft : (navArea.containsMouse ? Theme.surface1 : "transparent")
        Text {
            id: label
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 10
            anchors.rightMargin: 8
            color: nav.selected ? Theme.accent : Theme.textDim
            font.pixelSize: 13
            elide: Text.ElideRight
        }
        MouseArea { id: navArea; anchors.fill: parent; hoverEnabled: true; onClicked: nav.clicked() }
    }

    // 圆角封面, 没有时显示音符
    component Cover: Rectangle {
        property alias source: img.source
        property int size: 40
        Layout.preferredWidth: size
        Layout.preferredHeight: size
        width: size
        height: size
        radius: size > 48 ? Theme.radiusMd : Theme.radiusSm
        color: Theme.surface2
        clip: true
        Image {
            id: img
            anchors.fill: parent
            fillMode: Image.PreserveAspectCrop
            sourceSize: Qt.size(parent.size * 2, parent.size * 2)
            asynchronous: true
            cache: true
        }
        IconButton {
            anchors.centerIn: parent
            visible: img.status !== Image.Ready
            enabled: false
            opacity: 0.5
            path: Theme.icon.note
        }
    }

    // 曲目行
    component TrackRow: Rectangle {
        id: row
        required property int index
        required property string title
        required property string artist
        required property string group
        required property bool local
        required property url cover
        required property int lyricCount
        required property bool isCurrent
        signal activated()
        height: 58
        radius: Theme.radiusMd
        color: isCurrent ? Theme.accentSoft : (rowArea.containsMouse ? Theme.surface1 : "transparent")

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 16
            spacing: 12
            Text {
                Layout.preferredWidth: 28
                horizontalAlignment: Text.AlignRight
                text: row.isCurrent && player.playing ? "♪" : row.index + 1
                color: row.isCurrent ? Theme.accent : Theme.textFaint
                font.pixelSize: 12
            }
            Cover { source: row.cover; size: 40 }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: row.title
                    color: row.isCurrent ? Theme.accent : Theme.text
                    font.pixelSize: 14
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    text: row.artist
                    color: Theme.textDim
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
            }
            Text {
                Layout.preferredWidth: 180
                text: row.group
                color: Theme.textFaint
                font.pixelSize: 12
                elide: Text.ElideRight
            }
            Badge { visible: row.lyricCount > 0; text: row.lyricCount > 1 ? "ASS ×" + row.lyricCount : "ASS"; tint: Theme.accent }
            Badge { visible: row.local; text: "本地"; tint: Theme.imouto }
        }
        MouseArea {
            id: rowArea
            anchors.fill: parent
            hoverEnabled: true
            onDoubleClicked: row.activated()
        }
    }

    component Badge: Rectangle {
        property alias text: t.text
        property color tint: Theme.accent
        implicitWidth: t.implicitWidth + 14
        implicitHeight: 20
        radius: 10
        color: Qt.rgba(tint.r, tint.g, tint.b, 0.14)
        Text { id: t; anchors.centerIn: parent; color: parent.tint; font.pixelSize: 11 }
    }
}
