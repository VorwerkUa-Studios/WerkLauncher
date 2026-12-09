import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Qt5Compat.GraphicalEffects

Item {
    id: root

    required property var instanceData
    required property var controller
    required property bool bright
    required property string accentColor
    required property color accentTextColor
    required property int iconVersion
    required property bool selected

    signal selectRequested(int instanceIndex, string instanceId)
    signal contextMenuRequested(real x, real y)

    readonly property bool isRunning: instanceData && instanceData.isRunning ? true : false
    readonly property string gameVer: instanceData && instanceData.gameVersion ? instanceData.gameVersion : ""
    readonly property string modLoader: instanceData && instanceData.loader ? instanceData.loader : ""
    readonly property string coverUrl: instanceData && instanceData.screenshot ? instanceData.screenshot : ""

    scale: cardMouse.pressed ? 0.985 : (cardHover.hovered ? 1.015 : 1.0)
    Behavior on scale {
        NumberAnimation { duration: 140; easing.type: Easing.OutCubic }
    }

    Rectangle {
        id: card
        anchors.fill: parent
        anchors.margins: 4
        radius: Theme.radiusLg
        clip: true

        color: selected
               ? Theme.bgCardSelected
               : (cardHover.hovered ? Theme.bgCardHover : Theme.bgCard)

        border.color: selected
                      ? Theme.accent
                      : (cardHover.hovered ? Theme.borderHover : Theme.borderSubtle)
        border.width: selected ? 1.5 : 1

        Behavior on color { ColorAnimation { duration: Theme.animFast } }
        Behavior on border.color { ColorAnimation { duration: Theme.animFast } }

        // --- HERO COVER BACKGROUND (if instance has screenshot) ---
        Item {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 64
            visible: root.coverUrl !== ""
            clip: true

            Image {
                anchors.fill: parent
                source: root.coverUrl
                fillMode: Image.PreserveAspectCrop
                opacity: cardHover.hovered ? 0.5 : 0.32
                Behavior on opacity { NumberAnimation { duration: Theme.animNormal } }
            }

            Rectangle {
                anchors.fill: parent
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "transparent" }
                    GradientStop { position: 0.65; color: Theme.alpha(card.color, 0.65) }
                    GradientStop { position: 1.0; color: card.color }
                }
            }
        }

        HoverHandler {
            id: cardHover
        }

        MouseArea {
            id: cardMouse
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            cursorShape: Qt.PointingHandCursor

            onClicked: (mouse) => {
                root.selectRequested(root.instanceData.modelIndex, root.instanceData.instanceId)
                if (mouse.button === Qt.RightButton && root.controller) {
                    root.contextMenuRequested(mouse.x, mouse.y)
                }
            }

            onDoubleClicked: {
                root.selectRequested(root.instanceData.modelIndex, root.instanceData.instanceId)
                if (root.controller) root.controller.on_actionLaunchInstance_triggered()
            }
        }

        // --- MAIN CONTENT ---
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 10
            spacing: 5

            // Icon Container
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 66
                Layout.alignment: Qt.AlignHCenter

                Rectangle {
                    id: iconBg
                    anchors.centerIn: parent
                    width: 64
                    height: 64
                    radius: Theme.radiusMd
                    color: root.bright ? "#f4f4f5" : "#14171d"
                    border.color: root.selected ? Theme.accent : Theme.borderSubtle
                    border.width: 1

                    Behavior on border.color { ColorAnimation { duration: Theme.animFast } }

                    Image {
                        id: instanceIcon
                        anchors.centerIn: parent
                        source: root.instanceData.iconKey === "default" || root.instanceData.iconKey === "logo"
                                ? "image://themedicon/logo?v=" + root.iconVersion
                                : (root.instanceData.iconKey
                                   ? "image://themedicon/" + root.instanceData.iconKey + "?v=" + root.iconVersion
                                   : "")
                        width: 50
                        height: 50
                        fillMode: Image.PreserveAspectFit
                        sourceSize.width: 112
                        sourceSize.height: 112
                        smooth: true
                    }

                    // Subtle live status dot when instance is running
                    Rectangle {
                        width: 11
                        height: 11
                        radius: 6
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.rightMargin: -2
                        anchors.bottomMargin: -2
                        color: Theme.statusRunning
                        border.color: card.color
                        border.width: 2
                        visible: root.isRunning

                        SequentialAnimation on opacity {
                            running: root.isRunning
                            loops: Animation.Infinite
                            NumberAnimation { from: 1.0; to: 0.45; duration: 900; easing.type: Easing.InOutQuad }
                            NumberAnimation { from: 0.45; to: 1.0; duration: 900; easing.type: Easing.InOutQuad }
                        }
                    }
                }
            }

            // Instance Name
            Text {
                Layout.fillWidth: true
                Layout.preferredHeight: 26
                text: root.instanceData.display || ""
                color: Theme.textPrimary
                font.pixelSize: 13
                font.family: Theme.fontFamily
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                wrapMode: Text.WordWrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }

            // Subtitle Pill (Version / Loader) — skip if vanilla instance is named identically to its version
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 4
                visible: root.gameVer !== "" && !(root.modLoader === "" && root.gameVer === (root.instanceData.display || "").trim())

                // Loader / Version Badge
                Rectangle {
                    Layout.preferredHeight: 18
                    implicitWidth: verText.implicitWidth + 12
                    radius: Theme.radiusPill
                    color: Theme.bgPill
                    border.color: Theme.borderSubtle

                    Text {
                        id: verText
                        anchors.centerIn: parent
                        text: (root.modLoader ? root.modLoader + " " : "") + root.gameVer
                        color: Theme.textSecondary
                        font.pixelSize: 10
                        font.family: Theme.fontFamily
                        font.weight: Font.Medium
                    }
                }
            }

            Item { Layout.fillHeight: true }

            // Action Buttons Overlay
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 28
                spacing: 5
                opacity: cardHover.hovered || root.selected ? 1 : 0
                enabled: cardHover.hovered || root.selected

                Behavior on opacity { NumberAnimation { duration: Theme.animFast } }

                // Launch Button
                Button {
                    id: playButton
                    Layout.fillWidth: true
                    Layout.preferredHeight: 28
                    padding: 0
                    leftPadding: 8
                    rightPadding: 8
                    background: Rectangle {
                        color: playButton.hovered
                               ? Theme.accent
                               : (root.bright ? "#e5e7eb" : "#252933")
                        radius: Theme.radiusSm
                        border.color: playButton.hovered ? Theme.accent : Theme.borderSubtle
                        Behavior on color { ColorAnimation { duration: 100 } }
                    }
                    contentItem: RowLayout {
                        spacing: 5
                        Item { Layout.fillWidth: true }
                        Image {
                            id: playImage
                            Layout.preferredWidth: 12
                            Layout.preferredHeight: 12
                            sourceSize: Qt.size(24, 24)
                            smooth: true
                            source: root.controller ? root.controller.getThemedIconUrl("status-running") + "?v=" + root.iconVersion : ""
                            visible: false
                        }
                        ColorOverlay {
                            Layout.preferredWidth: 12
                            Layout.preferredHeight: 12
                            source: playImage
                            color: playButton.hovered ? Theme.textOnAccent : Theme.textPrimary
                        }
                        Text {
                            text: qsTranslate("MainWindow", "Play")
                            color: playButton.hovered ? Theme.textOnAccent : Theme.textPrimary
                            font.pixelSize: 11
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                        Item { Layout.fillWidth: true }
                    }
                    onClicked: {
                        root.selectRequested(root.instanceData.modelIndex, root.instanceData.instanceId)
                        if (root.controller) root.controller.on_actionLaunchInstance_triggered()
                    }
                }

                // Edit Button
                Button {
                    id: settingsButton
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    background: Rectangle {
                        color: settingsButton.hovered ? (root.bright ? "#d1d5db" : "#323744") : (root.bright ? "#e5e7eb" : "#252933")
                        border.color: Theme.borderSubtle
                        radius: Theme.radiusSm
                        Behavior on color { ColorAnimation { duration: 100 } }
                    }
                    contentItem: Item {
                        Image {
                            id: settingsImage
                            anchors.centerIn: parent
                            source: root.controller ? root.controller.getThemedIconUrl("settings") + "?v=" + root.iconVersion : ""
                            width: 13
                            height: 13
                            sourceSize: Qt.size(24, 24)
                            smooth: true
                            visible: false
                        }
                        ColorOverlay {
                            anchors.fill: settingsImage
                            source: settingsImage
                            color: Theme.textSecondary
                        }
                    }
                    onClicked: {
                        root.selectRequested(root.instanceData.modelIndex, root.instanceData.instanceId)
                        if (root.controller) root.controller.on_actionEditInstance_triggered()
                    }
                    ToolTip {
                        id: settingsToolTip
                        visible: settingsButton.hovered
                        delay: 350
                        text: qsTranslate("MainWindow", "Edit Instance")
                        contentItem: Text {
                            text: settingsToolTip.text
                            font.family: Theme.fontFamily
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            color: "#111827"
                        }
                        background: Rectangle {
                            color: Theme.accent
                            border.color: "#000000"
                            border.width: 1
                            radius: 6
                        }
                    }
                }

                // Folder Button
                Button {
                    id: folderButton
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    background: Rectangle {
                        color: folderButton.hovered ? (root.bright ? "#d1d5db" : "#323744") : (root.bright ? "#e5e7eb" : "#252933")
                        border.color: Theme.borderSubtle
                        radius: Theme.radiusSm
                        Behavior on color { ColorAnimation { duration: 100 } }
                    }
                    contentItem: Item {
                        Image {
                            id: folderImage
                            anchors.centerIn: parent
                            source: root.controller ? root.controller.getThemedIconUrl("viewfolder") + "?v=" + root.iconVersion : ""
                            width: 13
                            height: 13
                            sourceSize: Qt.size(24, 24)
                            smooth: true
                            visible: false
                        }
                        ColorOverlay {
                            anchors.fill: folderImage
                            source: folderImage
                            color: Theme.textSecondary
                        }
                    }
                    onClicked: {
                        root.selectRequested(root.instanceData.modelIndex, root.instanceData.instanceId)
                        if (root.controller) root.controller.on_actionViewSelectedMCFolder_triggered()
                    }
                    ToolTip {
                        id: folderToolTip
                        visible: folderButton.hovered
                        delay: 350
                        text: qsTranslate("MainWindow", "Folder")
                        contentItem: Text {
                            text: folderToolTip.text
                            font.family: Theme.fontFamily
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            color: "#111827"
                        }
                        background: Rectangle {
                            color: Theme.accent
                            border.color: "#000000"
                            border.width: 1
                            radius: 6
                        }
                    }
                }
            }
        }
    }
}
