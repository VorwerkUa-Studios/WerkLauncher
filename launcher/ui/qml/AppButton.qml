import QtQuick
import QtQuick.Controls

Button {
    id: control
    property string size: "md" // "sm" (28), "md" (34), "lg" (38)
    font.family: Theme.fontFamily
    font.pixelSize: size === "sm" ? 12 : 13
    font.weight: highlighted ? Font.DemiBold : Font.Medium
    implicitHeight: size === "sm" ? Theme.controlHeightSm : (size === "lg" ? Theme.controlHeightLg : Theme.controlHeightMd)
    leftPadding: size === "sm" ? 10 : Theme.controlPaddingX
    rightPadding: size === "sm" ? 10 : Theme.controlPaddingX

    contentItem: Text {
        text: control.text
        font: control.font
        color: !control.enabled ? Theme.textMuted : (control.highlighted ? Theme.textOnAccent : Theme.textPrimary)
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: 6
        color: {
            if (!control.enabled) return Theme.isBright ? "#e5e7eb" : "#1c1c1f"
            if (control.highlighted) return control.down ? Qt.darker(Theme.accent, 1.15) : (control.hovered ? Qt.lighter(Theme.accent, 1.08) : Theme.accent)
            if (control.down) return Theme.isBright ? "#d1d5db" : "#3a3a40"
            if (control.hovered) return Theme.isBright ? "#e5e7eb" : "#303034"
            return Theme.isBright ? "#f3f4f6" : "#262629"
        }
        border.color: control.hovered || control.activeFocus ? Theme.accent : (Theme.isBright ? "#d1d5db" : "#3d3d44")
        border.width: 1
        Behavior on color { ColorAnimation { duration: 100 } }
    }
}
