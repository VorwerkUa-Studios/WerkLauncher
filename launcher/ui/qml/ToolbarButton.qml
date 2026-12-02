import QtQuick
import QtQuick.Controls

Item {
    id: control

    implicitWidth: 44
    implicitHeight: 44
    activeFocusOnTab: true

    property bool bright: false
    property string accentColor: Theme.accent
    property color accentForeground: Theme.textOnAccent
    property int iconVersion: 0
    property string iconSource: ""
    property string tooltip: ""
    property int iconSize: 22

    signal clicked()

    Accessible.name: tooltip
    Accessible.role: Accessible.Button

    Keys.onReturnPressed: clicked()
    Keys.onSpacePressed: clicked()

    scale: buttonMouseArea.pressed ? 0.94 : (buttonMouseArea.containsMouse ? 1.05 : 1.0)
    Behavior on scale {
        NumberAnimation { duration: 120; easing.type: Easing.OutQuad }
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: 3
        radius: Theme.radiusMd
        color: control.activeFocus || buttonMouseArea.containsMouse
               ? Theme.alpha(Theme.accent, control.bright ? 0.12 : 0.18)
               : "transparent"
        border.color: control.activeFocus || buttonMouseArea.containsMouse
                      ? Theme.alpha(Theme.accent, 0.45)
                      : "transparent"
        border.width: 1

        Behavior on color { ColorAnimation { duration: Theme.animFast } }
        Behavior on border.color { ColorAnimation { duration: Theme.animFast } }

        Image {
            anchors.centerIn: parent
            source: {
                if (!control.iconSource) {
                    return ""
                }
                return control.iconSource.indexOf("data:") === 0
                        ? control.iconSource
                        : control.iconSource + "?v=" + control.iconVersion
            }
            width: control.iconSize
            height: control.iconSize
            sourceSize: Qt.size(control.iconSize * 3, control.iconSize * 3)
            smooth: true
            mipmap: true
            fillMode: Image.PreserveAspectFit
            opacity: control.enabled ? (buttonMouseArea.containsMouse ? 1.0 : 0.85) : 0.4
            Behavior on opacity { NumberAnimation { duration: Theme.animFast } }
        }
    }

    MouseArea {
        id: buttonMouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: control.clicked()
        onEntered: {
            if (control.tooltip !== "" && launcherController) {
                var p = control.mapToGlobal(control.width + 8, control.height / 2)
                launcherController.showToolTip(control.tooltip, p.x, p.y)
            }
        }
        onExited: {
            if (launcherController) {
                launcherController.hideToolTip()
            }
        }
    }
}
