// 设置与性能: 打开时才采样 (perf.active), 看实时与近 30 秒的 CPU, 内存与歌词渲染耗时; 下面是常用设置与更新
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Flickable {
    id: page
    contentHeight: col.implicitHeight + 40
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    component Card: Rectangle {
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
    component Metric: ColumnLayout {
        property string label
        property string value
        property color tint: Theme.text
        spacing: 0
        Text { text: parent.value; color: parent.tint; font.pixelSize: 22; font.bold: true }
        Text { text: parent.label; color: Theme.textFaint; font.pixelSize: 11 }
    }
    component Toggle: RowLayout {
        property string text
        property string hint
        property bool checked
        signal toggled(bool on)
        Layout.fillWidth: true
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Text { text: parent.parent.text; color: Theme.text; font.pixelSize: 13 }
            Text { text: parent.parent.hint; color: Theme.textFaint; font.pixelSize: 11; visible: text.length > 0 }
        }
        Rectangle {
            id: sw
            implicitWidth: 40
            implicitHeight: 22
            radius: 11
            color: parent.checked ? Theme.accent : Theme.surface2
            Behavior on color { ColorAnimation { duration: Theme.dur } }
            Rectangle {
                width: 16; height: 16; radius: 8; y: 3
                x: sw.parent.checked ? sw.width - width - 3 : 3
                color: sw.parent.checked ? "#17151a" : Theme.textDim
                Behavior on x { NumberAnimation { duration: Theme.dur; easing.type: Easing.OutCubic } }
            }
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: sw.parent.toggled(!sw.parent.checked) }
        }
    }

    ColumnLayout {
        id: col
        x: 20
        y: 20
        width: page.width - 40
        spacing: 14

        Text { text: "性能"; color: Theme.text; font.pixelSize: 18; font.bold: true }
        Text {
            text: "只在这一页打开时采样, 每秒一次, 保留近 30 秒. CPU 按占单核的百分比算."
            color: Theme.textFaint
            font.pixelSize: 12
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 14
            Card {
                title: "CPU (本进程)"
                RowLayout {
                    spacing: 24
                    Metric { label: "当前"; value: perf.cpu.toFixed(1) + "%"; tint: Theme.accent }
                    Metric { label: "30 秒平均"; value: perf.cpuAvg.toFixed(1) + "%" }
                }
                Sparkline { Layout.fillWidth: true; values: perf.cpuHistory; stroke: Theme.accent; maxValue: 20 }
            }
            Card {
                title: "歌词渲染 (每帧)"
                RowLayout {
                    spacing: 24
                    Metric { label: "libass + 混合"; value: perf.blendMs.toFixed(2) + " ms"; tint: Theme.imouto }
                    Metric { label: "裁剪缩放"; value: perf.composeMs.toFixed(2) + " ms" }
                    Metric { label: "帧率"; value: perf.fps.toFixed(1) }
                }
                Sparkline { Layout.fillWidth: true; values: perf.frameHistory; stroke: Theme.imouto; maxValue: 8 }
            }
        }
        Card {
            title: "细节"
            GridLayout {
                columns: 4
                columnSpacing: 32
                rowSpacing: 10
                Metric { label: "内存 (RSS)"; value: perf.rssMb.toFixed(0) + " MB" }
                Metric { label: "线程"; value: perf.threads }
                Metric { label: "画布倍数"; value: "×" + perf.canvasScale.toFixed(2) }
                Metric { label: "歌词输出 (物理像素)"; value: perf.outSize }
                Metric { label: "时钟平均偏差"; value: perf.driftMs.toFixed(1) + " ms" }
                Metric { label: "歌词来源"; value: perf.owner }
                Metric { label: "桌面歌词"; value: app.lyricsPhase }
                Metric { label: "所在屏幕"; value: app.overlayScreen || "-" }
            }
        }

        Card {
            title: "本地缓存  ·  " + cache.human(cache.total) + (cache.busy ? "  ·  统计中…" : "")
            Repeater {
                model: cache.entries
                delegate: RowLayout {
                    id: ce
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text { text: ce.modelData.name; color: Theme.text; font.pixelSize: 13 }
                        Text { text: ce.modelData.hint; color: Theme.textFaint; font.pixelSize: 11; Layout.fillWidth: true; elide: Text.ElideRight }
                    }
                    Text {
                        text: cache.human(ce.modelData.bytes) + "  ·  " + ce.modelData.files + " 个文件"
                        color: Theme.textDim
                        font.pixelSize: 12
                        font.features: { "tnum": 1 }
                    }
                    IconButton {
                        size: 30
                        iconSize: 18
                        path: Theme.icon.trash
                        tip: "清理" + ce.modelData.name
                        enabled: !cache.busy && ce.modelData.bytes > 0
                        onClicked: cache.clear(ce.modelData.key)
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: cache.root; color: Theme.textFaint; font.pixelSize: 11; Layout.fillWidth: true; elide: Text.ElideMiddle }
                IconButton { size: 28; iconSize: 16; path: Theme.icon.refresh; tip: "重新统计"; enabled: !cache.busy; onClicked: cache.refresh() }
            }
        }
        // 打开本页时统计一次缓存, 不常驻
        Connections {
            target: perf
            function onActiveChanged() { if (perf.active) cache.refresh() }
        }

        Text { text: "设置"; color: Theme.text; font.pixelSize: 18; font.bold: true; Layout.topMargin: 10 }
        Card {
            title: "播放"
            Toggle {
                text: "无损优先"
                hint: "博客曲库里有网页版副本时也下载原文件 (更大)"
                checked: player.lossless
                onToggled: on => player.lossless = on
            }
            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    Text { text: "歌词偏移"; color: Theme.text; font.pixelSize: 13 }
                    Text { text: "歌词时间 = 播放位置 + 偏移; 浮窗上的 ‹ › 也改这里"; color: Theme.textFaint; font.pixelSize: 11 }
                }
                IconButton { size: 28; iconSize: 14; path: Theme.icon.prev; tip: "-0.1 s"; onClicked: player.addLyricOffset(-100) }
                Text { text: (player.lyricOffset / 1000).toFixed(1) + " s"; color: Theme.text; font.pixelSize: 13; Layout.preferredWidth: 52; horizontalAlignment: Text.AlignHCenter }
                IconButton { size: 28; iconSize: 14; path: Theme.icon.next; tip: "+0.1 s"; onClicked: player.addLyricOffset(100) }
                IconButton { size: 28; iconSize: 14; path: Theme.icon.refresh; tip: "清零"; onClicked: player.addLyricOffset(0) }
            }
        }
        Card {
            title: "桌面歌词"
            Toggle { text: "显示桌面歌词"; checked: app.overlayShown; onToggled: on => app.overlayShown = on }
            Toggle { text: "锁定 (点击穿透)"; hint: "锁定后只有浮窗上的锁按钮能点"; checked: app.locked; onToggled: on => app.locked = on }
            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1
                    Text { text: "歌词清晰度"; color: Theme.text; font.pixelSize: 13 }
                    Text {
                        text: ["画布与博客同大, CPU 最低; 浮窗很大时略糊", "浮窗变大时画布最多放大 1.5 倍", "最多放大 3 倍, 最锐利, CPU 约为省电的数倍"][app.renderQuality]
                        color: Theme.textFaint; font.pixelSize: 11
                    }
                }
                Row {
                    spacing: 4
                    Repeater {
                        model: ["省电", "均衡", "清晰"]
                        delegate: Rectangle {
                            id: q
                            required property string modelData
                            required property int index
                            width: 52; height: 28; radius: 14
                            color: app.renderQuality === index ? Theme.accentSoft : qa.containsMouse ? Theme.surface2 : Theme.surface1
                            border.color: app.renderQuality === index ? Theme.accent : Theme.border
                            Text { anchors.centerIn: parent; text: q.modelData; color: app.renderQuality === q.index ? Theme.accent : Theme.textDim; font.pixelSize: 12 }
                            MouseArea { id: qa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: app.renderQuality = q.index }
                        }
                    }
                }
            }
            Toggle { text: "盖住全屏窗口"; hint: "放到 Overlay 层, 全屏视频与游戏上也能看到"; checked: app.overlayLayer; onToggled: on => app.overlayLayer = on }
        }
        Card {
            title: "系统"
            Toggle { text: "登录后自动启动"; hint: "只开托盘与桌面歌词, 不弹主窗口"; checked: app.autostart; onToggled: on => app.autostart = on }
        }
        Card {
            title: "更新"
            Toggle {
                visible: updater.supported
                text: "启动时检查更新"
                hint: "一天最多查一次 GitHub Release"
                checked: updater.autoCheck
                onToggled: on => updater.autoCheck = on
            }
            Toggle {
                visible: updater.supported
                text: "自动下载并安装"
                hint: "关闭时只提示; 校验通过才替换, 旧版本留在同目录的 .old/, 重启后生效"
                checked: updater.autoInstall
                onToggled: on => updater.autoInstall = on
            }
            UpdateStatus {}
        }
    }
}
