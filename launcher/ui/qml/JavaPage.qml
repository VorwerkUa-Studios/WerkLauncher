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
        id: scrollView
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth
        ScrollBar.vertical.policy: ScrollBar.AsNeeded

        ColumnLayout {
            width: Math.max(0, Math.min(820, parent.width - 32))
            x: (parent.width - width) / 2
            spacing: 12

            Item { Layout.fillWidth: true; Layout.preferredHeight: 6 }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: memoryContent.implicitHeight + 24
                radius: 10
                color: palette.base
                border.color: palette.mid

                ColumnLayout {
                    id: memoryContent
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8

                    Text {
                        text: qsTranslate("JavaPage", "Memory")
                        color: Theme.textPrimary
                        font.pixelSize: 15
                        font.bold: true
                    }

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
                        id: ramSlider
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
                            color: Theme.textSecondary
                            font.pixelSize: 11
                        }
                        Item { Layout.fillWidth: true }
                        Text {
                            text: Math.max(1024, root.pageController.memoryMaximum) + " MiB (" + (Math.max(1024, root.pageController.memoryMaximum) / 1024).toFixed(1) + " GiB)"
                            color: Theme.textSecondary
                            font.pixelSize: 11
                        }
                    }

                    Rectangle {
                        readonly property double ramRatio: root.pageController.memoryMaximum > 0 ? root.pageController.maxMemory / root.pageController.memoryMaximum : 0
                        Layout.fillWidth: true
                        visible: ramRatio >= 0.75
                        implicitHeight: ramWarnText.implicitHeight + 12
                        radius: 6
                        color: ramRatio >= 0.90 ? "rgba(239, 68, 68, 0.12)" : "rgba(245, 158, 11, 0.12)"
                        border.color: ramRatio >= 0.90 ? "rgba(239, 68, 68, 0.45)" : "rgba(245, 158, 11, 0.45)"
                        border.width: 1

                        Text {
                            id: ramWarnText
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

                    RowLayout {
                        Layout.fillWidth: true
                        Text { Layout.fillWidth: true; text: qsTranslate("JavaPage", "PermGen"); color: palette.windowText }
                        AppSpinBox {
                            from: 64
                            to: root.pageController.memoryMaximum
                            stepSize: 8
                            editable: true
                            value: root.pageController.permGen
                            onValueModified: root.pageController.permGen = value
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: runtimeContent.implicitHeight + 32
                radius: 10
                color: palette.base
                border.color: palette.mid

                ColumnLayout {
                    id: runtimeContent
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 10

                    Text {
                        text: qsTranslate("JavaPage", "Java Runtime")
                        color: palette.windowText
                        font.pixelSize: 17
                        font.bold: true
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: qsTranslate("JavaPage", "Java path"); color: palette.windowText }
                        AppTextField {
                            Layout.fillWidth: true
                            text: root.pageController.javaPath
                            onTextEdited: root.pageController.javaPath = text
                        }
                        AppButton {
                            text: qsTranslate("JavaPage", "...")
                            onClicked: root.pageController.browseJava()
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: qsTranslate("JavaPage", "JVM arguments"); color: palette.windowText }
                        AppTextField {
                            Layout.fillWidth: true
                            text: root.pageController.jvmArgs
                            onTextEdited: root.pageController.jvmArgs = text
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Item { Layout.fillWidth: true }
                        AppButton {
                            text: qsTranslate("JavaPage", "Auto-detect...")
                            onClicked: root.pageController.detectJava()
                        }
                        AppButton {
                            text: qsTranslate("JavaPage", "Test")
                            onClicked: root.pageController.testJava()
                        }
                    }
                }
            }

            Item { Layout.fillWidth: true; Layout.preferredHeight: 8 }
        }
    }
}
