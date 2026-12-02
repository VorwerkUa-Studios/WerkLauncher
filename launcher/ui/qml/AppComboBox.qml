import QtQuick
import QtQuick.Controls

ComboBox {
    id: control
    font.family: Theme.fontFamily
    font.pixelSize: 13
    implicitHeight: 34

    delegate: ItemDelegate {
        width: control.width
        height: 32
        highlighted: control.highlightedIndex === index
        contentItem: Text {
            text: control.textRole ? (Array.isArray(control.model) ? modelData[control.textRole] : (model[control.textRole] !== undefined ? model[control.textRole] : modelData)) : modelData
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: 13
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: 5
            color: highlighted ? (Theme.isBright ? "#e5e7eb" : "#2f3542") : (hovered ? (Theme.isBright ? "#f3f4f6" : "#262a34") : "transparent")
        }
    }

    contentItem: Text {
        leftPadding: 10
        rightPadding: 28
        text: control.displayText
        font: control.font
        color: Theme.textPrimary
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: 6
        color: control.hovered ? (Theme.isBright ? "#f3f4f6" : "#2c3240") : (Theme.isBright ? "#ffffff" : "#242935")
        border.color: control.activeFocus || control.popup.visible ? Theme.accent : (Theme.isBright ? "#d1d5db" : "#353b4a")
        border.width: 1
    }

    popup: Popup {
        y: control.height + 4
        width: control.width
        implicitHeight: Math.min(contentItem.implicitHeight + 8, 240)
        padding: 4
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
        }
        background: Rectangle {
            radius: 6
            color: Theme.isBright ? "#ffffff" : "#1c2029"
            border.color: Theme.isBright ? "#d1d5db" : "#353b4a"
            border.width: 1
        }
    }
}
