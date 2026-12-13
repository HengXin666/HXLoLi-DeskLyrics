// 设置页的写作一节: 博客仓库, 沿用 VSCode 编辑器设置, 默认字号与换行, 专注计时, snippets, write.json
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

SettingCard {
    title: "写作"

    SettingRow {
        text: "博客仓库"
        hint: writer.repo !== "" ? writer.repo.replace(/^\/home\/[^/]+/, "~") : "还没选"
        hintColor: writer.hasRepo ? Theme.textFaint : Theme.gold
        PillButton { size: 28; icon: Theme.icon.folder; text: "选择…"; onClicked: ApplicationWindow.window.pickRepo() }
    }
    SettingToggle {
        text: "沿用 VSCode 编辑器设置"
        hint: writer.vscodeStatus
        checked: writer.followVscode
        onToggled: on => writer.followVscode = on
    }
    SettingRow {
        visible: writer.followVscode
        text: "VSCode 设置文件"
        hint: "读 editor.fontFamily, fontSize, lineHeight, fontLigatures, tabSize, wordWrap, cursorStyle 等, 以及 [markdown] 里的覆盖"
        FieldBox {
            Layout.preferredWidth: 320
            implicitHeight: 30
            text: writer.vscodeSettings
            onEditingFinished: writer.vscodeSettings = text
        }
    }
    SettingRow {
        text: "默认字号"
        hint: "VSCode 设置里没写字号, 或没沿用时用这个"
        IconButton { size: 28; iconSize: 14; path: Theme.icon.dash; tip: "小一号"; onClicked: writer.fontSize = writer.fontSize - 1 }
        Text { text: writer.fontSize + " px"; color: Theme.text; font.pixelSize: 13; Layout.preferredWidth: 52; horizontalAlignment: Text.AlignHCenter }
        IconButton { size: 28; iconSize: 14; path: Theme.icon.add; tip: "大一号"; onClicked: writer.fontSize = writer.fontSize + 1 }
    }
    SettingToggle {
        text: "自动换行"
        hint: "VSCode 设置里没写 wordWrap, 或没沿用时用这个"
        checked: writer.wordWrap
        onToggled: on => writer.wordWrap = on
    }
    SettingToggle {
        text: "专注计时"
        hint: "专注模式里在底栏显示用时"
        checked: writer.timer
        onToggled: on => writer.timer = on
    }
    SettingToggle {
        text: "输入前缀时提示 snippets"
        checked: writer.snippetSuggest
        onToggled: on => writer.snippetSuggest = on
    }
    SettingToggle {
        text: "也读取 VSCode 的 snippets"
        hint: "VSCode 用户目录里的 markdown.json, mdx.json 与 *.code-snippets"
        checked: writer.snippetVscode
        onToggled: on => writer.snippetVscode = on
    }
    SettingRow {
        text: "高级配置"
        hint: "profile, 内容类型, 模板, 预览, 发布与外部编辑器在 " + writer.configFile.replace(/^\/home\/[^/]+/, "~") + ", 改完回到本窗口即生效"
        PillButton { size: 28; icon: Theme.icon.code; text: "打开 write.json"; onClicked: writer.openConfigFile() }
        PillButton { size: 28; icon: Theme.icon.refresh; text: "恢复默认"; tip: "保留仓库路径"; onClicked: writer.resetConfig() }
    }
}
