import QtQuick
import QtQuick.Controls

TextField {
    id: control
    font.family: Theme.fontFamily
    font.pixelSize: 13
    color: Theme.textPrimary
    placeholderTextColor: Theme.textMuted
    selectionColor: Theme.accent
    selectedTextColor: Theme.textOnAccent
    implicitHeight: 34
    leftPadding: 10
    rightPadding: 10
    verticalAlignment: TextInput.AlignVCenter

    background: Rectangle {
        radius: 6
        color: Theme.isBright ? "#ffffff" : "#1e1e22"
        border.color: control.activeFocus ? Theme.accent : (control.hovered ? (Theme.isBright ? "#9ca3af" : "#505058") : (Theme.isBright ? "#d1d5db" : "#3a3a40"))
        border.width: 1
    }
}
