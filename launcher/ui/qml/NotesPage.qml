import QtQuick
import QtQuick.Controls

Item {
    id: root
    required property var pageController

    SystemPalette {
        id: palette
        colorGroup: SystemPalette.Active
    }

    Rectangle {
        anchors.fill: parent
        color: palette.window
    }

    TextArea {
        anchors.fill: parent
        anchors.margins: 20
        padding: 14
        text: root.pageController.noteText
        onTextChanged: {
            if (text !== root.pageController.noteText)
                root.pageController.noteText = text
        }
        textFormat: TextEdit.PlainText
        wrapMode: TextEdit.Wrap
        selectByMouse: true
        color: palette.text
        font.family: Theme.fontFamily
        font.pixelSize: 13
        background: Rectangle {
            radius: 8
            color: palette.base
            border.color: palette.mid
        }
    }
}
