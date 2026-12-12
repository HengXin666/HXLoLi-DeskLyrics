// 自绘的文件夹选择器: 常用位置, 路径面包屑, 子文件夹列表 (双击进入), 当前文件夹里有几首歌, "选这个文件夹"
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Qt.labs.folderlistmodel

Popup {
    id: picker
    signal picked(url folder)

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(720, Overlay.overlay ? Overlay.overlay.width - 80 : 720)
    height: Math.min(520, Overlay.overlay ? Overlay.overlay.height - 80 : 520)
    padding: 0
    background: Rectangle { radius: Theme.radiusLg; color: Theme.surface0; border.color: Theme.border }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.5) }
    enter: Transition {
        ParallelAnimation {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.dur }
            NumberAnimation { property: "scale"; from: 0.96; to: 1; duration: Theme.durMed; easing.type: Easing.OutCubic }
        }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.dur } }

    property url folder: "file://" + app.homeDir()
    readonly property string path: decodeURIComponent(folder.toString().replace(/^file:\/\//, ""))

    function go(p) { folder = "file://" + p; }
    function up() { const p = path.replace(/\/[^/]+\/?$/, ""); go(p === "" ? "/" : p); }
    function open(start) {
        if (start) go(start);
        visible = true;
    }

    FolderListModel {
        id: dirs
        folder: picker.folder
        showFiles: false
        showDotAndDotDot: false
        showHidden: false
        sortCaseSensitive: false
    }
    FolderListModel {
        id: songs
        folder: picker.folder
        showDirs: false
        nameFilters: ["*.mp3", "*.flac", "*.m4a", "*.ogg", "*.opus", "*.wav", "*.aac", "*.ape",
                      "*.MP3", "*.FLAC", "*.M4A"]
    }

    contentItem: RowLayout {
        spacing: 0
        // 常用位置
        Rectangle {
            Layout.preferredWidth: 190
            Layout.fillHeight: true
            color: Theme.surface1
            radius: Theme.radiusLg
            Rectangle { anchors.right: parent.right; width: parent.radius; height: parent.height; color: parent.color }
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                anchors.topMargin: 18
                spacing: 2
                Text { text: "常用位置"; color: Theme.textFaint; font.pixelSize: 11; Layout.leftMargin: 8; Layout.bottomMargin: 6 }
                Repeater {
                    model: app.musicPlaces()
                    delegate: NavItem {
                        required property var modelData
                        text: modelData.name
                        icon: modelData.music ? Theme.icon.library : Theme.icon.folder
                        selected: picker.path === modelData.path
                        onClicked: picker.go(modelData.path)
                    }
                }
                Item { Layout.fillHeight: true }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 18
            spacing: 10

            Text { text: "添加音乐文件夹"; color: Theme.text; font.pixelSize: 17; font.bold: true }

            // 面包屑
            RowLayout {
                Layout.fillWidth: true
                spacing: 4
                IconButton { size: 28; iconSize: 16; path: Theme.icon.prev; tip: "上一级"; enabled: picker.path !== "/"; onClicked: picker.up() }
                Flickable {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 28
                    contentWidth: crumbs.implicitWidth
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    onContentWidthChanged: contentX = Math.max(0, contentWidth - width)
                    Row {
                        id: crumbs
                        height: parent.height
                        spacing: 2
                        Repeater {
                            model: picker.path === "/" ? [""] : picker.path.split("/")
                            delegate: Row {
                                required property string modelData
                                required property int index
                                height: 28
                                Text { visible: index > 0; text: "›"; color: Theme.textFaint; font.pixelSize: 13; anchors.verticalCenter: parent.verticalCenter; rightPadding: 2 }
                                Rectangle {
                                    height: 24
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: crumb.implicitWidth + 12
                                    radius: 6
                                    color: crumbArea.containsMouse ? Theme.surface2 : "transparent"
                                    Behavior on color { ColorAnimation { duration: Theme.dur } }
                                    Text { id: crumb; anchors.centerIn: parent; text: index === 0 ? "/" : modelData; color: Theme.textDim; font.pixelSize: 12 }
                                    MouseArea {
                                        id: crumbArea
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: picker.go(index === 0 ? "/" : picker.path.split("/").slice(0, index + 1).join("/"))
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: Theme.radiusMd
                color: Theme.bg
                border.color: Theme.border
                ListView {
                    id: list
                    anchors.fill: parent
                    anchors.margins: 6
                    clip: true
                    model: dirs
                    spacing: 1
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar {}
                    delegate: Rectangle {
                        id: d
                        required property string fileName
                        required property string filePath
                        width: list.width - 8
                        height: 36
                        radius: 8
                        color: dArea.containsMouse ? Theme.surface1 : "transparent"
                        Behavior on color { ColorAnimation { duration: Theme.dur } }
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 10
                            IconButton { size: 20; iconSize: 18; path: Theme.icon.folder; enabled: false; active: dArea.containsMouse; opacity: 1 }
                            Text { Layout.fillWidth: true; text: d.fileName; color: Theme.text; font.pixelSize: 13; elide: Text.ElideRight }
                            Text { text: "›"; color: Theme.textFaint; font.pixelSize: 15; visible: dArea.containsMouse }
                        }
                        MouseArea {
                            id: dArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: picker.go(d.filePath) // 单击就进入, 选当前文件夹用下面的按钮
                        }
                    }
                    Text {
                        anchors.centerIn: parent
                        visible: list.count === 0
                        text: "没有子文件夹"
                        color: Theme.textFaint
                        font.pixelSize: 13
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Text {
                    Layout.fillWidth: true
                    text: songs.count > 0 ? "这个文件夹里有 " + songs.count + " 首歌 (子文件夹也会一起扫描)" : "这一层没有歌, 子文件夹里的也会扫描"
                    color: songs.count > 0 ? Theme.accent : Theme.textFaint
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
                Rectangle {
                    implicitWidth: 72; implicitHeight: 36; radius: 18
                    color: cancelArea.containsMouse ? Theme.surface2 : Theme.surface1
                    Behavior on color { ColorAnimation { duration: Theme.dur } }
                    Text { anchors.centerIn: parent; text: "取消"; color: Theme.textDim; font.pixelSize: 13 }
                    MouseArea { id: cancelArea; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: picker.close() }
                }
                Rectangle {
                    implicitWidth: okText.implicitWidth + 36; implicitHeight: 36; radius: 18
                    color: okArea.pressed ? Theme.accentDark : Theme.accent
                    scale: okArea.containsMouse ? 1.03 : 1
                    Behavior on scale { NumberAnimation { duration: Theme.dur } }
                    Text { id: okText; anchors.centerIn: parent; text: "选择这个文件夹"; color: "#17151a"; font.pixelSize: 13; font.bold: true }
                    MouseArea {
                        id: okArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: { picker.picked(picker.folder); picker.close(); }
                    }
                }
            }
        }
    }
}
