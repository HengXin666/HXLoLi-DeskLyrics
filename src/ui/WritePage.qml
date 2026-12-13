// 写作页: 页头 (新建, 视图开关, VSCode, 专注, 发布), 左边文件树, 中间标签栏与编辑区 (WriteView, 第一次显示时才建), 底部状态;
// 专注模式由主窗口收起侧栏, 标题栏与播放条, 这里再收起页头, 文件树与标签栏
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Shapes

Item {
    id: page
    property bool shown: false          // 当前是写作页
    property bool focusMode: false
    property bool showTree: true
    property bool showPreview: true
    property bool exactOn: false
    signal toggleFocus()
    signal openSettings()
    signal pickRepo()

    readonly property var doc: writer.doc
    readonly property bool hasDoc: !!doc.active
    // 第一次切到写作页后才建 WebEngineView
    property bool started: false
    onShownChanged: if (shown) started = true

    function newDaily() {
        const k = writer.kinds.find(x => !x.askTitle);
        if (k) writer.create(k.id, "");
        else newDlg.ask("");
    }
    function newArticle(kind) { newDlg.ask(kind || ""); }
    function togglePreview() {
        showPreview = !showPreview;
        if (!showPreview) exactOn = false;
        writer.command({ type: "preview", on: showPreview });
    }
    function toggleExact() {
        exactOn = !exactOn;
        if (exactOn) showPreview = true;
        writer.command({ type: "exact", on: exactOn });
    }
    function openPublish() {
        writer.command({ type: "save" });
        publishDlg.open();
    }
    function run(name) {
        switch (name) {
        case "daily": newDaily(); break;
        case "new": newArticle(); break;
        case "vscode": writer.command({ type: "vscode" }); break;
        case "publish": openPublish(); break;
        case "tree": showTree = !showTree; break;
        case "preview": togglePreview(); break;
        case "focus": toggleFocus(); break;
        case "escape": if (focusMode) toggleFocus(); break;
        }
    }

    onFocusModeChanged: writer.command({ type: "focus", on: focusMode })

    Connections {
        target: writer
        function onShortcutPressed(name) { if (page.shown) page.run(name); }
        function onAskTitle(kind) { page.newArticle(kind); }
    }
    // 编辑器没焦点时 (点了文件树, 按钮) 快捷键走这里; 有焦点时网页把按键交回 writer.shortcut
    Shortcut { enabled: page.shown; sequence: "Ctrl+Alt+D"; onActivated: page.run("daily") }
    Shortcut { enabled: page.shown; sequence: "Ctrl+Alt+N"; onActivated: page.run("new") }
    Shortcut { enabled: page.shown; sequence: "Ctrl+Alt+O"; onActivated: page.run("vscode") }
    Shortcut { enabled: page.shown; sequence: "Ctrl+Alt+P"; onActivated: page.run("publish") }
    Shortcut { enabled: page.shown; sequence: "Ctrl+B"; onActivated: page.run("tree") }
    Shortcut { enabled: page.shown; sequence: "Ctrl+Shift+V"; onActivated: page.run("preview") }
    Shortcut { enabled: page.shown; sequence: "F11"; onActivated: page.run("focus") }

    NewPostDialog { id: newDlg }
    PublishDialog { id: publishDlg }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // ---- 页头, 同曲库页 ----
        RowLayout {
            visible: !page.focusMode
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            Layout.bottomMargin: 10
            spacing: 8
            ColumnLayout {
                spacing: 2
                Layout.rightMargin: 6
                Text { text: "写作"; color: Theme.text; font.pixelSize: 22; font.bold: true }
                Text {
                    text: writer.profileName + (page.doc.saved ? "  ·  " + page.doc.saved : "")
                    color: (page.doc.saved || "").startsWith("外部") ? Theme.gold : Theme.textFaint
                    font.pixelSize: 12
                }
            }
            Item { Layout.fillWidth: true }
            PillButton { kind: "tint"; icon: Theme.icon.today; text: "新建日报"; tip: "用今天的日期新建或打开日报 (Ctrl+Alt+D)"; onClicked: page.newDaily() }
            PillButton { icon: Theme.icon.noteAdd; text: "新建文章"; tip: "Ctrl+Alt+N"; onClicked: page.newArticle() }
            Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 20; Layout.leftMargin: 6; Layout.rightMargin: 6; color: Theme.border }
            IconButton { path: Theme.icon.sidebar; active: page.showTree; tip: "文件树 (Ctrl+B)"; onClicked: page.run("tree") }
            IconButton { path: Theme.icon.preview; active: page.showPreview; tip: "预览 (Ctrl+Shift+V)"; onClicked: page.togglePreview() }
            IconButton { visible: writer.hasExact; path: Theme.icon.globe; active: page.exactOn; tip: page.exactOn ? "回到快速预览" : "精确预览: 在博客 dev server 里看真实页面"; onClicked: page.toggleExact() }
            IconButton { path: Theme.icon.code; enabled: page.hasDoc; tip: "在 VSCode 中打开 (Ctrl+Alt+O)"; onClicked: page.run("vscode") }
            IconButton { path: Theme.icon.focus; tip: "专注模式 (F11)"; onClicked: page.toggleFocus() }
            IconButton { path: Theme.icon.settings; tip: "写作设置"; onClicked: page.openSettings() }
            PillButton { Layout.leftMargin: 6; kind: "accent"; icon: Theme.icon.publish; text: "发布"; enabled: page.hasDoc; tip: "Ctrl+Alt+P"; onClicked: page.openPublish() }
        }
        Rectangle { visible: !page.focusMode; Layout.fillWidth: true; Layout.leftMargin: 20; Layout.rightMargin: 20; height: 1; color: Theme.border }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // ---- 文件树 ----
            // 底色沿用 VSCode 主题的 sideBar.background, 没有时透明, 同主窗口
            Rectangle {
                visible: page.showTree && !page.focusMode
                Layout.preferredWidth: 246
                Layout.fillHeight: true
                color: writer.look.colors && writer.look.colors["sideBar.background"] ? writer.look.colors["sideBar.background"] : "transparent"
                WriteTree {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.topMargin: 8
                    active: page.doc.active || ""
                    onOpenFile: rel => writer.command({ type: "open", rel: rel })
                }
            }
            Rectangle { visible: page.showTree && !page.focusMode; Layout.preferredWidth: 1; Layout.fillHeight: true; color: Theme.border }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // ---- 标签栏 ----
                ListView {
                    id: tabs
                    visible: !page.focusMode && count > 0
                    Layout.fillWidth: true
                    Layout.preferredHeight: 44
                    Layout.leftMargin: 10
                    Layout.rightMargin: 10
                    orientation: ListView.Horizontal
                    spacing: 4
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    model: writer.tabs
                    delegate: Rectangle {
                        id: tab
                        required property var modelData
                        readonly property bool on: modelData.rel === page.doc.active
                        y: (ListView.view.height - height) / 2
                        width: Math.min(tabRow.implicitWidth + 20, 240)
                        height: 32
                        radius: Theme.radiusSm
                        color: on ? Theme.accentSoft : (tabHover.hovered ? Theme.surface1 : "transparent")
                        Behavior on color { ColorAnimation { duration: Theme.dur } }
                        // 当前标签底部的主色横条, 同侧栏的竖条
                        Rectangle {
                            width: tab.on ? parent.width * 0.4 : 0
                            height: 2
                            radius: 1
                            anchors.bottom: parent.bottom
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: Theme.accent
                            Behavior on width { NumberAnimation { duration: Theme.dur; easing.type: Easing.OutCubic } }
                        }
                        HoverHandler { id: tabHover }
                        MouseArea {
                            id: tabArea
                            anchors.fill: parent
                            acceptedButtons: Qt.LeftButton | Qt.MiddleButton
                            cursorShape: Qt.PointingHandCursor
                            onClicked: e => writer.command({ type: e.button === Qt.MiddleButton ? "close" : "activate", rel: tab.modelData.rel })
                        }
                        RowLayout {
                            id: tabRow
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 4
                            spacing: 6
                            Shape {
                                Layout.preferredWidth: 14
                                Layout.preferredHeight: 14
                                preferredRendererType: Shape.CurveRenderer
                                ShapePath {
                                    strokeWidth: -1
                                    fillColor: tab.on ? Theme.accent : Theme.textFaint
                                    scale: Qt.size(14 / 24, 14 / 24)
                                    PathSvg { path: Theme.icon.doc }
                                }
                            }
                            Text {
                                Layout.fillWidth: true
                                text: tab.modelData.name
                                color: tab.on || tabHover.hovered ? Theme.text : Theme.textDim
                                font.pixelSize: 12
                                elide: Text.ElideMiddle
                            }
                            // 未保存时是金色圆点, 悬停变成关闭
                            Item {
                                Layout.preferredWidth: 22
                                Layout.preferredHeight: 22
                                Rectangle {
                                    visible: tab.modelData.dirty && !tabHover.hovered
                                    anchors.centerIn: parent
                                    width: 8; height: 8; radius: 4
                                    color: Theme.gold
                                }
                                IconButton {
                                    anchors.centerIn: parent
                                    visible: !tab.modelData.dirty || tabHover.hovered
                                    opacity: tab.on || tabHover.hovered ? 1 : 0.5
                                    size: 22
                                    iconSize: 12
                                    path: Theme.icon.close
                                    tip: "关闭 (Ctrl+W)"
                                    onClicked: writer.command({ type: "close", rel: tab.modelData.rel })
                                }
                            }
                        }
                    }
                }

                // ---- 外部改动 ----
                Rectangle {
                    visible: !!page.doc.conflict
                    Layout.fillWidth: true
                    Layout.leftMargin: 10
                    Layout.rightMargin: 10
                    Layout.bottomMargin: 6
                    implicitHeight: 40
                    radius: Theme.radiusMd
                    color: Qt.rgba(1, 196 / 255, 64 / 255, 0.1)
                    border.color: Qt.rgba(1, 196 / 255, 64 / 255, 0.35)
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 6
                        spacing: 8
                        Shape {
                            Layout.preferredWidth: 16
                            Layout.preferredHeight: 16
                            preferredRendererType: Shape.CurveRenderer
                            ShapePath { strokeWidth: -1; fillColor: Theme.gold; scale: Qt.size(16 / 24, 16 / 24); PathSvg { path: Theme.icon.warning } }
                        }
                        Text { Layout.fillWidth: true; text: "文件在外部被修改过"; color: Theme.gold; font.pixelSize: 13 }
                        PillButton { size: 28; text: "载入磁盘上的版本"; onClicked: writer.command({ type: "reload" }) }
                        PillButton { size: 28; kind: "tint"; text: "用这里的覆盖"; onClicked: writer.command({ type: "overwrite" }) }
                    }
                }

                // ---- 编辑区 ----
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Loader {
                        id: view
                        anchors.fill: parent
                        active: page.started && writer.webDir !== ""
                        asynchronous: true
                        source: "WriteView.qml"
                        // 不在写作页时不画, 也不占合成
                        visible: page.shown
                    }
                    // 没有打开的文档 / 没选仓库 / 还在载入
                    Rectangle {
                        anchors.fill: parent
                        color: Theme.bg
                        visible: !page.hasDoc || !page.doc.ready
                        ColumnLayout {
                            anchors.centerIn: parent
                            spacing: 12
                            visible: writer.webDir === "" || page.doc.ready || !writer.hasRepo
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: writer.webDir === "" ? "这个版本没有编译写作编辑器" : writer.hasRepo ? "写点什么吧" : "先选博客仓库"
                                color: Theme.text
                                font.pixelSize: 22
                                font.bold: true
                            }
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                visible: writer.webDir !== ""
                                text: writer.hasRepo ? "Ctrl+Alt+D 新建今天的日报  ·  Ctrl+Alt+N 新建文章  ·  左边的文件树里打开已有的"
                                                     : "选一个博客的 git 仓库, 文件树, 新建与发布都在它里面"
                                color: Theme.textFaint
                                font.pixelSize: 12
                            }
                            RowLayout {
                                Layout.alignment: Qt.AlignHCenter
                                Layout.topMargin: 6
                                visible: writer.webDir !== ""
                                spacing: 10
                                PillButton { visible: writer.hasRepo; kind: "accent"; icon: Theme.icon.today; text: "新建日报"; onClicked: page.newDaily() }
                                PillButton { visible: writer.hasRepo; icon: Theme.icon.noteAdd; text: "新建文章"; onClicked: page.newArticle() }
                                PillButton { visible: !writer.hasRepo; kind: "accent"; icon: Theme.icon.folder; text: "选择博客仓库"; onClicked: page.pickRepo() }
                            }
                        }
                    }
                }

                // ---- 状态 ----
                Rectangle { visible: !page.focusMode; Layout.fillWidth: true; height: 1; color: Theme.border }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 28
                    Layout.leftMargin: 14
                    Layout.rightMargin: 14
                    spacing: 16
                    opacity: page.focusMode && !statusHover.hovered ? 0.5 : 1
                    Behavior on opacity { NumberAnimation { duration: Theme.dur } }
                    HoverHandler { id: statusHover }
                    Text { Layout.fillWidth: true; text: page.doc.active || ""; color: Theme.textFaint; font.pixelSize: 11; elide: Text.ElideMiddle }
                    Text {
                        visible: page.exactOn
                        readonly property var st: writer.exact
                        text: st.phase === "starting" ? "精确预览启动中…" : st.phase === "failed" ? "精确预览失败: " + (st.log || "").split("\n").filter(x => x).slice(-1)[0] : st.phase === "ready" ? "精确预览 " + st.url : ""
                        color: st.phase === "failed" ? Theme.danger : Theme.textFaint
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        Layout.maximumWidth: 360
                    }
                    FocusTimer { visible: page.focusMode && writer.timer; running: visible }
                    Text { visible: page.hasDoc && page.doc.words >= 0; text: page.doc.words + " 字"; color: Theme.textDim; font.pixelSize: 11 }
                    Text { visible: page.hasDoc && !!page.doc.line; text: "行 " + page.doc.line + ", 列 " + page.doc.column; color: Theme.textFaint; font.pixelSize: 11; font.features: { "tnum": 1 } }
                }
            }
        }
    }

    // 专注计时: 进入专注模式时从 0 起
    component FocusTimer: RowLayout {
        id: ft
        property bool running: false
        property int secs: 0
        spacing: 4
        onRunningChanged: secs = 0
        Timer { running: ft.running; interval: 1000; repeat: true; onTriggered: ft.secs += 1 }
        Shape {
            Layout.preferredWidth: 14
            Layout.preferredHeight: 14
            preferredRendererType: Shape.CurveRenderer
            ShapePath { strokeWidth: -1; fillColor: Theme.accent; scale: Qt.size(14 / 24, 14 / 24); PathSvg { path: Theme.icon.timer } }
        }
        Text {
            text: String(Math.floor(ft.secs / 60)).padStart(2, "0") + ":" + String(ft.secs % 60).padStart(2, "0")
            color: Theme.accent
            font.pixelSize: 11
            font.features: { "tnum": 1 }
        }
    }
}
