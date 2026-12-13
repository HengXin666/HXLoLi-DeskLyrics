// 写作页左侧的文件树: 配置里的目录, 展开时才列子项 (writer.list), 打开的文档跟着展开并高亮
import QtQuick
import QtQuick.Controls.Basic

ListView {
    id: tree
    property string active: ""
    signal openFile(string rel)

    clip: true
    spacing: 1
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
    model: ListModel { id: rows }

    function indexOf(rel) {
        for (let i = 0; i < rows.count; ++i)
            if (rows.get(i).rel === rel)
                return i;
        return -1;
    }
    function reload() {
        rows.clear();
        for (const it of writer.list(""))
            rows.append({ name: it.name, rel: it.rel, dir: it.dir, depth: 0, open: false });
    }
    function expand(i) {
        const r = rows.get(i);
        if (!r.dir || r.open)
            return;
        r.open = true;
        let at = i + 1;
        for (const it of writer.list(r.rel))
            rows.insert(at++, { name: it.name, rel: it.rel, dir: it.dir, depth: r.depth + 1, open: false });
    }
    function collapse(i) {
        const r = rows.get(i);
        r.open = false;
        let n = 0;
        while (i + 1 + n < rows.count && rows.get(i + 1 + n).depth > r.depth)
            ++n;
        if (n)
            rows.remove(i + 1, n);
    }
    // 展开到 rel 所在的目录
    function reveal(rel) {
        const parts = rel.split("/");
        for (let k = 1; k < parts.length; ++k) {
            const i = indexOf(parts.slice(0, k).join("/"));
            if (i >= 0)
                expand(i);
        }
        const at = indexOf(rel);
        if (at >= 0)
            positionViewAtIndex(at, ListView.Contain);
    }

    Component.onCompleted: reload()
    onActiveChanged: if (active !== "") reveal(active)
    Connections {
        target: writer
        function onConfigChanged() { tree.reload(); if (tree.active !== "") tree.reveal(tree.active); }
    }

    delegate: NavItem {
        required property int index
        required property string name
        required property string rel
        required property bool dir
        required property int depth
        required property bool open
        width: ListView.view.width - 10
        dense: true
        indent: depth * 14
        text: name
        icon: dir ? (open ? Theme.icon.folderOpen : Theme.icon.folder) : Theme.icon.doc
        selected: !dir && rel === tree.active
        onClicked: {
            if (!dir)
                tree.openFile(rel);
            else if (open)
                tree.collapse(index);
            else
                tree.expand(index);
        }
    }

    Text {
        anchors.centerIn: parent
        visible: tree.count === 0
        text: writer.hasRepo ? "这里没有文档" : "还没选博客仓库"
        color: Theme.textFaint
        font.pixelSize: 12
    }
}
