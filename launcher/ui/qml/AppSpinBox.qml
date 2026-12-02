import QtQuick
import QtQuick.Controls

SpinBox {
    id: control
    font.family: Theme.fontFamily
    font.pixelSize: 13
    implicitHeight: 34
    implicitWidth: 132

    contentItem: TextInput {
        text: control.textFromValue(control.value, control.locale)
        font: control.font
        color: Theme.textPrimary
        selectionColor: Theme.accent
        selectedTextColor: Theme.textOnAccent
        horizontalAlignment: Qt.AlignHCenter
        verticalAlignment: Qt.AlignVCenter
        readOnly: !control.editable
        validator: control.validator
        inputMethodHints: Qt.ImhFormattedNumbersOnly
    }

    up.indicator: Rectangle {
        x: control.mirrored ? 0 : parent.width - width
        height: parent.height
        width: 30
        radius: 5
        color: control.up.pressed ? (Theme.isBright ? "#d1d5db" : "#323846") : (control.up.hovered ? (Theme.isBright ? "#e5e7eb" : "#2c3240") : (Theme.isBright ? "#f3f4f6" : "#242935"))
        border.color: Theme.isBright ? "#d1d5db" : "#333846"
        border.width: 1
        Text {
            anchors.centerIn: parent
            text: "+"
            font.family: Theme.fontFamily
            font.pixelSize: 14
            font.bold: true
            color: control.up.hovered ? Theme.accent : Theme.textPrimary
        }
    }

    down.indicator: Rectangle {
        x: control.mirrored ? parent.width - width : 0
        height: parent.height
        width: 30
        radius: 5
        color: control.down.pressed ? (Theme.isBright ? "#d1d5db" : "#323846") : (control.down.hovered ? (Theme.isBright ? "#e5e7eb" : "#2c3240") : (Theme.isBright ? "#f3f4f6" : "#242935"))
        border.color: Theme.isBright ? "#d1d5db" : "#333846"
        border.width: 1
        Text {
            anchors.centerIn: parent
            text: "−"
            font.family: Theme.fontFamily
            font.pixelSize: 14
            font.bold: true
            color: control.down.hovered ? Theme.accent : Theme.textPrimary
        }
    }

    background: Rectangle {
        radius: 6
        color: Theme.isBright ? "#ffffff" : "#1d212b"
        border.color: control.activeFocus ? Theme.accent : (Theme.isBright ? "#d1d5db" : "#333846")
        border.width: 1
    }
}
