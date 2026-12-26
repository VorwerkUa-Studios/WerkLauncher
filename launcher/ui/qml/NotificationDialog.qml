import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    required property var dialogController

    SystemPalette {
        id: palette
        colorGroup: SystemPalette.Active
    }

    Rectangle {
        anchors.fill: parent
        color: palette.window

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 16

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 16

                Rectangle {
                    Layout.preferredWidth: 40
                    Layout.preferredHeight: 40
                    radius: 20
                    color: root.dialogController.notificationType === "critical"
                           ? Qt.rgba(Theme.statusError.r, Theme.statusError.g, Theme.statusError.b, 0.16)
                           : (root.dialogController.notificationType === "warning"
                              ? Qt.rgba(Theme.statusWarning.r, Theme.statusWarning.g, Theme.statusWarning.b, 0.16)
                              : Qt.rgba(Theme.statusInfo.r, Theme.statusInfo.g, Theme.statusInfo.b, 0.16))
                    border.color: root.dialogController.notificationType === "critical"
                                  ? Theme.statusError
                                  : (root.dialogController.notificationType === "warning"
                                     ? Theme.statusWarning
                                     : Theme.statusInfo)
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: root.dialogController.notificationType === "critical" ? "!" : (root.dialogController.notificationType === "warning" ? "!" : "i")
                        font.pixelSize: 22
                        font.bold: true
                        font.family: Theme.fontFamily
                        color: root.dialogController.notificationType === "critical"
                               ? Theme.statusError
                               : (root.dialogController.notificationType === "warning"
                                  ? Theme.statusWarning
                                  : Theme.statusInfo)
                    }
                }

                Text {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    text: root.dialogController.message
                    color: palette.windowText
                    wrapMode: Text.WordWrap
                    font.pixelSize: 13
                    lineHeight: 1.3
                    verticalAlignment: Text.AlignVCenter
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                AppButton {
                    text: root.dialogController.dontShowAgainCountdown > 0 ? qsTranslate("NotificationDialog", "Don't show again") + " (" + root.dialogController.dontShowAgainCountdown + ")" : qsTranslate("NotificationDialog", "Don't show again")
                    enabled: root.dialogController.dontShowAgainCountdown === 0
                    onClicked: root.dialogController.dontShowAgain()
                }

                Item { Layout.fillWidth: true }

                AppButton {
                    text: root.dialogController.closeCountdown > 0 ? qsTranslate("NotificationDialog", "Close") + " (" + root.dialogController.closeCountdown + ")" : qsTranslate("NotificationDialog", "Close")
                    enabled: root.dialogController.closeCountdown === 0
                    highlighted: true
                    onClicked: root.dialogController.dismiss()
                }
            }
        }
    }
}
