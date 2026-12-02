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

                    Text {
                        text: qsTranslate("JavaPage", "Memory")
                        color: palette.windowText
                        font.pixelSize: 17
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

                    Slider {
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

                    RowLayout {
                        Layout.fillWidth: true
                        Text { Layout.fillWidth: true; text: qsTranslate("JavaPage", "PermGen"); color: palette.windowText }
                        SpinBox {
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
                        TextField {
                            Layout.fillWidth: true
                            text: root.pageController.javaPath
                            onTextEdited: root.pageController.javaPath = text
                        }
                        Button {
                            text: qsTranslate("JavaPage", "...")
                            onClicked: root.pageController.browseJava()
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: qsTranslate("JavaPage", "JVM arguments"); color: palette.windowText }
                        TextField {
                            Layout.fillWidth: true
                            text: root.pageController.jvmArgs
                            onTextEdited: root.pageController.jvmArgs = text
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Item { Layout.fillWidth: true }
                        Button {
                            text: qsTranslate("JavaPage", "Auto-detect...")
                            onClicked: root.pageController.detectJava()
                        }
                        Button {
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
