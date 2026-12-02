import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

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

    ScrollView {
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth

        ColumnLayout {
            width: Math.max(0, Math.min(860, parent.width - 40))
            x: (parent.width - width) / 2
            spacing: 16

            Item { Layout.fillWidth: true; Layout.preferredHeight: 8 }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: memoryContent.implicitHeight + 32
                radius: 10
                color: palette.base
                border.color: palette.mid

                ColumnLayout {
                    id: memoryContent
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 10

                    AppCheckBox {
                        text: qsTranslate("InstanceJavaPage", "Override memory settings")
                        checked: root.pageController.overrideMemory
                        onToggled: root.pageController.overrideMemory = checked
                    }

                    ColumnLayout {
                        Layout.leftMargin: 28
                        Layout.fillWidth: true
                        enabled: root.pageController.overrideMemory
                        opacity: enabled ? 1 : 0.55
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                Layout.fillWidth: true
                                text: qsTranslate("JavaPage", "Allocated RAM")
                                color: palette.windowText
                            }
                            Text {
                                text: root.pageController.maxMemory + " MiB (" + (root.pageController.maxMemory / 1024).toFixed(1) + " GiB)"
                                color: palette.highlight
                                font.bold: true
                            }
                        }
                        AppSlider {
                            Layout.fillWidth: true
                            from: 512
                            to: Math.max(1024, root.pageController.memoryMaximum)
                            stepSize: 256
                            snapMode: Slider.SnapAlways
                            value: root.pageController.maxMemory
                            onMoved: {
                                const val = Math.round(value / 256) * 256
                                root.pageController.maxMemory = val
                                root.pageController.minMemory = Math.min(val, Math.max(512, Math.round(val / 4 / 128) * 128))
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "512 MiB"
                                color: palette.placeholderText
                                font.pixelSize: 11
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: Math.max(1024, root.pageController.memoryMaximum) + " MiB (" + (Math.max(1024, root.pageController.memoryMaximum) / 1024).toFixed(1) + " GiB)"
                                color: palette.placeholderText
                                font.pixelSize: 11
                            }
                        }
                        Rectangle {
                            readonly property double ramRatio: root.pageController.memoryMaximum > 0 ? root.pageController.maxMemory / root.pageController.memoryMaximum : 0
                            Layout.fillWidth: true
                            visible: ramRatio >= 0.75
                            implicitHeight: instRamWarnText.implicitHeight + 12
                            radius: 6
                            color: ramRatio >= 0.90 ? "rgba(239, 68, 68, 0.12)" : "rgba(245, 158, 11, 0.12)"
                            border.color: ramRatio >= 0.90 ? "rgba(239, 68, 68, 0.45)" : "rgba(245, 158, 11, 0.45)"
                            border.width: 1

                            Text {
                                id: instRamWarnText
                                anchors.fill: parent
                                anchors.margins: 6
                                wrapMode: Text.WordWrap
                                font.family: Theme.fontFamily
                                font.pixelSize: 12
                                color: parent.ramRatio >= 0.90 ? "#ef4444" : "#f59e0b"
                                text: parent.ramRatio >= 0.90
                                      ? qsTranslate("JavaPage", "Warning: Over 90% of system RAM allocated. The system or game may freeze or crash.")
                                      : qsTranslate("JavaPage", "Notice: Over 75% of system RAM allocated. Leave enough memory for the OS and background apps.")
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: javaContent.implicitHeight + 32
                radius: 10
                color: palette.base
                border.color: palette.mid

                ColumnLayout {
                    id: javaContent
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 10

                    AppCheckBox {
                        text: qsTranslate("InstanceJavaPage", "Override Java installation")
                        checked: root.pageController.overrideJavaLocation
                        onToggled: root.pageController.overrideJavaLocation = checked
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 28
                        enabled: root.pageController.overrideJavaLocation
                        opacity: enabled ? 1 : 0.55
                        Text { text: qsTranslate("InstanceJavaPage", "Java path"); color: palette.windowText }
                        AppTextField {
                            Layout.fillWidth: true
                            text: root.pageController.javaPath
                            onTextEdited: root.pageController.javaPath = text
                        }
                        AppButton {
                            text: qsTranslate("InstanceJavaPage", "...")
                            onClicked: root.pageController.browseJava()
                        }
                    }

                    AppCheckBox {
                        text: qsTranslate("InstanceJavaPage", "Override JVM arguments")
                        checked: root.pageController.overrideJvmArgs
                        onToggled: root.pageController.overrideJvmArgs = checked
                    }

                    AppTextField {
                        Layout.fillWidth: true
                        Layout.leftMargin: 28
                        enabled: root.pageController.overrideJvmArgs
                        opacity: enabled ? 1 : 0.55
                        text: root.pageController.jvmArgs
                        onTextEdited: root.pageController.jvmArgs = text
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Item { Layout.fillWidth: true }
                        AppButton {
                            text: qsTranslate("InstanceJavaPage", "Auto-detect...")
                            onClicked: root.pageController.detectJava()
                        }
                        AppButton {
                            text: qsTranslate("InstanceJavaPage", "Test")
                            onClicked: root.pageController.testJava()
                        }
                    }
                }
            }

            Item { Layout.fillWidth: true; Layout.preferredHeight: 8 }
        }
    }
}
