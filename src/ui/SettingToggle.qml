// 带开关的设置行
import QtQuick

SettingRow {
    id: row
    property bool checked
    signal toggled(bool on)
    ToggleSwitch { checked: row.checked; onToggled: on => row.toggled(on) }
}
