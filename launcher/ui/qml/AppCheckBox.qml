import QtQuick
import QtQuick.Controls

CheckBox {
    id: control
    font.family: Theme.fontFamily
    font.pixelSize: 13
    spacing: 10
    implicitHeight: Math.max(28, contentItem.implicitHeight + 6)

    indicator: Rectangle {
        implicitWidth: 18
        implicitHeight: 18
        x: control.leftPadding
        y: parent.height / 2 - height / 2
        radius: 5
        color: control.checked ? Theme.accent : (control.hovered ? "#303034" : "#262629")
        border.color: control.checked ? Theme.accent : (control.hovered ? "#55555e" : "#44444c")
        border.width: 1

        Text {
            anchors.centerIn: parent
            visible: control.checked
            text: "✓"
            font.family: Theme.fontFamily
            font.pixelSize: 12
            font.bold: true
            color: Theme.textOnAccent
        }
    }

    contentItem: Text {
        text: control.text
        font: control.font
        color: control.enabled ? Theme.textPrimary : Theme.textMuted
        verticalAlignment: Text.AlignVCenter
        leftPadding: control.indicator.width + control.spacing
        wrapMode: Text.WordWrap
    }
}
