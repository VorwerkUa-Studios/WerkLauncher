import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtQuick.Layouts

Window {
    id: win
    width: 640
    height: 460
    visible: true
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"
    title: t("Встановлення WerkLauncher", "WerkLauncher Setup")

    // Palette matching WerkLauncher Theme.qml
    readonly property color bgRoot: "#0e1015"
    readonly property color bgTitleBar: "#13161d"
    readonly property color bgCard: "#171b24"
    readonly property color bgInput: "#11141b"
    readonly property color borderSubtle: "#252a36"
    readonly property color borderHover: "#3a4254"
    readonly property color accent: "#f59e0b"
    readonly property color accentHover: "#fbbf24"
    readonly property color textOnAccent: "#111827"
    readonly property color textPrimary: "#f3f4f6"
    readonly property color textSecondary: "#9ca3af"
    readonly property color textMuted: "#6b7280"
    readonly property color statusGreen: "#10b981"
    readonly property color statusRed: "#ef4444"

    readonly property string fontBody: "Inter"
    readonly property string fontDisplay: "Unbounded"

    // 0: Welcome / Uninstall confirm, 1: License, 2: Options, 3: Progress, 4: Done
    property int currentStep: 0
    property bool licenseAccepted: false

    function t(uk, en) {
        return installer.language === "uk" ? uk : en
    }

    Connections {
        target: installer
        function onIsFinishedChanged() {
            if (installer.isFinished) {
                win.currentStep = 4
            }
        }
    }

    Rectangle {
        id: frame
        anchors.fill: parent
        radius: 14
        color: win.bgRoot
        border.color: win.borderSubtle
        border.width: 1
        clip: true

        // Subtle ambient top-right glow
        Rectangle {
            width: 340
            height: 340
            radius: 170
            x: parent.width - 170
            y: -140
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(0.96, 0.62, 0.04, 0.12) }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // ================= CUSTOM TITLE BAR =================
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 46
                color: win.bgTitleBar

                // Bottom separator
                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: win.borderSubtle
                }

                // Drag area for moving frameless window
                MouseArea {
                    anchors.fill: parent
                    onPressed: win.startSystemMove()
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 10
                    spacing: 10

                    Image {
                        source: "qrc:/installer/logo.svg"
                        Layout.preferredWidth: 20
                        Layout.preferredHeight: 20
                        sourceSize: Qt.size(40, 40)
                        smooth: true
                    }

                    Text {
                        text: "WerkLauncher"
                        color: win.textPrimary
                        font.family: win.fontDisplay
                        font.pixelSize: 13
                        font.bold: true
                    }

                    Rectangle {
                        height: 20
                        implicitWidth: verLabel.implicitWidth + 14
                        radius: 10
                        color: Qt.rgba(0.96, 0.62, 0.04, 0.14)
                        border.color: Qt.rgba(0.96, 0.62, 0.04, 0.45)
                        border.width: 1

                        Text {
                            id: verLabel
                            anchors.centerIn: parent
                            text: installer.isUninstalling
                                  ? t("Видалення", "Uninstall")
                                  : "v" + installer.version
                            color: win.accent
                            font.family: win.fontBody
                            font.pixelSize: 10
                            font.bold: true
                        }
                    }

                    Item { Layout.fillWidth: true }

                    // Language switcher pill (UK / EN)
                    Rectangle {
                        height: 26
                        width: 60
                        radius: 6
                        color: langMouse.containsMouse ? "#232834" : "#1a1e28"
                        border.color: win.borderSubtle
                        border.width: 1

                        Text {
                            anchors.centerIn: parent
                            text: installer.language === "uk" ? "UK  \u2194  EN" : "EN  \u2194  UK"
                            color: win.textSecondary
                            font.family: win.fontBody
                            font.pixelSize: 10
                            font.bold: true
                        }

                        MouseArea {
                            id: langMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: installer.language = (installer.language === "uk" ? "en" : "uk")
                        }
                    }

                    // Minimize button
                    Rectangle {
                        width: 30
                        height: 28
                        radius: 6
                        color: minMouse.containsMouse ? "#252b38" : "transparent"

                        Text {
                            anchors.centerIn: parent
                            text: "\u2014"
                            color: win.textSecondary
                            font.pixelSize: 11
                            font.bold: true
                        }

                        MouseArea {
                            id: minMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: win.showMinimized()
                        }
                    }

                    // Close button
                    Rectangle {
                        width: 30
                        height: 28
                        radius: 6
                        enabled: !installer.isInstalling
                        opacity: enabled ? 1.0 : 0.4
                        color: closeMouse.containsMouse && enabled ? win.statusRed : "transparent"

                        Text {
                            anchors.centerIn: parent
                            text: "\u2715"
                            color: closeMouse.containsMouse && enabled ? "#ffffff" : win.textSecondary
                            font.pixelSize: 12
                            font.bold: true
                        }

                        MouseArea {
                            id: closeMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                            onClicked: {
                                if (!installer.isInstalling) {
                                    Qt.quit()
                                }
                            }
                        }
                    }
                }
            }

            // ================= STEP INDICATOR BAR =================
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 4
                color: "#151922"

                Rectangle {
                    height: parent.height
                    color: win.currentStep === 4 ? win.statusGreen : win.accent
                    width: parent.width * ((win.currentStep + 1) / 5.0)
                    Behavior on width { NumberAnimation { duration: 280; easing.type: Easing.OutCubic } }
                    Behavior on color { ColorAnimation { duration: 220 } }
                }
            }

            // ================= BODY CONTENT =================
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                // ----- STEP 0: WELCOME / UNINSTALL CONFIRM -----
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 28
                    spacing: 18
                    visible: win.currentStep === 0

                    Item { Layout.fillHeight: true }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 22

                        Rectangle {
                            width: 84
                            height: 84
                            radius: 20
                            color: win.bgCard
                            border.color: installer.isUninstalling ? win.statusRed : win.accent
                            border.width: 1.5

                            Image {
                                anchors.centerIn: parent
                                source: "qrc:/installer/logo.svg"
                                width: 54
                                height: 54
                                sourceSize: Qt.size(108, 108)
                                smooth: true
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                Layout.fillWidth: true
                                text: installer.isUninstalling
                                      ? win.t("Видалення WerkLauncher", "Uninstall WerkLauncher")
                                      : win.t("Ласкаво просимо до WerkLauncher", "Welcome to WerkLauncher")
                                color: win.textPrimary
                                font.family: win.fontDisplay
                                font.pixelSize: 20
                                font.bold: true
                                wrapMode: Text.WordWrap
                            }

                            Text {
                                Layout.fillWidth: true
                                text: installer.isUninstalling
                                      ? win.t("Програма видалить WerkLauncher та всі ярлики з вашого комп'ютера. Ваші інстанси та світи залишаться неушкодженими.",
                                              "This will remove WerkLauncher and its shortcuts from your computer. Your instances and worlds will remain untouched.")
                                      : win.t("Швидкий та захищений лаунчер Minecraft із сучасним QML-інтерфейсом, підтримкою модпаків та вбудованим Co-op тунелем для гри з друзями.",
                                              "Fast and secure Minecraft launcher with a modern QML interface, modpack support, and built-in Co-op tunnel for playing with friends.")
                                color: win.textSecondary
                                font.family: win.fontBody
                                font.pixelSize: 13
                                lineHeight: 1.4
                                wrapMode: Text.WordWrap
                            }
                        }
                    }

                    // Language selector cards (Install mode)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        visible: !installer.isUninstalling

                        Repeater {
                            model: [
                                { code: "uk", label: "UK  \u0423\u043a\u0440\u0430\u0457\u043d\u0441\u044c\u043a\u0430" },
                                { code: "en", label: "EN  English" }
                            ]

                            delegate: Rectangle {
                                required property var modelData
                                readonly property bool active: installer.language === modelData.code
                                Layout.fillWidth: true
                                height: 40
                                radius: 9
                                color: active ? Qt.rgba(0.96, 0.62, 0.04, 0.14) : win.bgCard
                                border.color: active ? win.accent : (langCardMouse.containsMouse ? win.borderHover : win.borderSubtle)
                                border.width: active ? 1.5 : 1

                                Text {
                                    anchors.centerIn: parent
                                    text: modelData.label
                                    color: active ? win.textPrimary : win.textSecondary
                                    font.family: win.fontBody
                                    font.pixelSize: 12
                                    font.bold: active
                                }

                                MouseArea {
                                    id: langCardMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: installer.language = modelData.code
                                }
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }

                    RowLayout {
                        Layout.fillWidth: true

                        Text {
                            text: "Vorwerkua Studio"
                            color: win.textMuted
                            font.family: win.fontBody
                            font.pixelSize: 11
                        }

                        Item { Layout.fillWidth: true }

                        PrimaryButton {
                            visible: !installer.isUninstalling
                            text: win.t("Далі  \u2192", "Next  \u2192")
                            onClicked: win.currentStep = 1
                        }

                        PrimaryButton {
                            visible: installer.isUninstalling
                            danger: true
                            text: win.t("Видалити WerkLauncher", "Uninstall WerkLauncher")
                            onClicked: {
                                win.currentStep = 3
                                installer.startUninstall()
                            }
                        }
                    }
                }

                // ----- STEP 1: LICENSE AGREEMENT -----
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 28
                    spacing: 14
                    visible: win.currentStep === 1

                    Text {
                        text: win.t("Ліцензійна угода", "License Agreement")
                        color: win.textPrimary
                        font.family: win.fontDisplay
                        font.pixelSize: 18
                        font.bold: true
                    }

                    Text {
                        Layout.fillWidth: true
                        text: win.t("Будь ласка, ознайомтеся з умовами ліцензії перед продовженням встановлення.",
                                    "Please review the license terms before continuing installation.")
                        color: win.textSecondary
                        font.family: win.fontBody
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 10
                        color: win.bgInput
                        border.color: win.borderSubtle
                        border.width: 1
                        clip: true

                        ScrollView {
                            anchors.fill: parent
                            anchors.margins: 10
                            clip: true

                            TextArea {
                                readOnly: true
                                wrapMode: TextEdit.WordWrap
                                text: installer.licenseText
                                color: win.textSecondary
                                font.family: win.fontBody
                                font.pixelSize: 11
                                background: null
                                selectByMouse: true
                            }
                        }
                    }

                    StyledCheckBox {
                        text: win.t("Я приймаю умови ліцензійної угоди", "I accept the terms of the License Agreement")
                        checked: win.licenseAccepted
                        onToggled: win.licenseAccepted = checked
                    }

                    RowLayout {
                        Layout.fillWidth: true

                        SecondaryButton {
                            text: win.t("\u2190 Назад", "\u2190 Back")
                            onClicked: win.currentStep = 0
                        }

                        Item { Layout.fillWidth: true }

                        PrimaryButton {
                            enabled: win.licenseAccepted
                            opacity: enabled ? 1.0 : 0.45
                            text: win.t("Далі  \u2192", "Next  \u2192")
                            onClicked: win.currentStep = 2
                        }
                    }
                }

                // ----- STEP 2: OPTIONS -----
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 28
                    spacing: 16
                    visible: win.currentStep === 2

                    Text {
                        text: win.t("Параметри встановлення", "Installation Options")
                        color: win.textPrimary
                        font.family: win.fontDisplay
                        font.pixelSize: 18
                        font.bold: true
                    }

                    // Folder card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: folderCol.implicitHeight + 28
                        radius: 10
                        color: win.bgCard
                        border.color: win.borderSubtle
                        border.width: 1

                        ColumnLayout {
                            id: folderCol
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 10

                            Text {
                                text: win.t("Тека встановлення", "Destination Folder")
                                color: win.textPrimary
                                font.family: win.fontBody
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                TextField {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 36
                                    text: installer.installPath
                                    onTextEdited: installer.installPath = text
                                    color: win.textPrimary
                                    font.family: win.fontBody
                                    font.pixelSize: 12
                                    selectByMouse: true
                                    leftPadding: 10
                                    rightPadding: 10
                                    background: Rectangle {
                                        color: win.bgInput
                                        radius: 7
                                        border.color: parent.activeFocus ? win.accent : win.borderSubtle
                                        border.width: 1
                                    }
                                }

                                SecondaryButton {
                                    Layout.preferredHeight: 36
                                    text: win.t("Огляд...", "Browse...")
                                    onClicked: installer.browseInstallPath()
                                }
                            }

                            Text {
                                text: installer.availableSpaceText
                                color: win.textMuted
                                font.family: win.fontBody
                                font.pixelSize: 11
                            }
                        }
                    }

                    // Shortcuts card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: shortcutsCol.implicitHeight + 24
                        radius: 10
                        color: win.bgCard
                        border.color: win.borderSubtle
                        border.width: 1

                        ColumnLayout {
                            id: shortcutsCol
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 10

                            StyledCheckBox {
                                text: win.t("Створити ярлик на робочому столі", "Create Desktop shortcut")
                                checked: installer.createDesktopShortcut
                                onToggled: installer.createDesktopShortcut = checked
                            }

                            StyledCheckBox {
                                text: win.t("Створити ярлик у меню «Пуск»", "Create Start Menu shortcut")
                                checked: installer.createStartMenuShortcut
                                onToggled: installer.createStartMenuShortcut = checked
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }

                    RowLayout {
                        Layout.fillWidth: true

                        SecondaryButton {
                            text: win.t("\u2190 Назад", "\u2190 Back")
                            onClicked: win.currentStep = 1
                        }

                        Item { Layout.fillWidth: true }

                        PrimaryButton {
                            text: win.t("Встановити", "Install")
                            onClicked: {
                                win.currentStep = 3
                                installer.startInstall()
                            }
                        }
                    }
                }

                // ----- STEP 3: PROGRESS -----
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 28
                    spacing: 18
                    visible: win.currentStep === 3

                    Item { Layout.fillHeight: true }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        Text {
                            text: installer.isUninstalling
                                  ? win.t("Видалення WerkLauncher...", "Uninstalling WerkLauncher...")
                                  : win.t("Встановлення WerkLauncher...", "Installing WerkLauncher...")
                            color: win.textPrimary
                            font.family: win.fontDisplay
                            font.pixelSize: 18
                            font.bold: true
                        }

                        RowLayout {
                            Layout.fillWidth: true

                            Text {
                                Layout.fillWidth: true
                                text: installer.errorText !== "" ? installer.errorText : installer.statusText
                                color: installer.errorText !== "" ? win.statusRed : win.textSecondary
                                font.family: win.fontBody
                                font.pixelSize: 12
                                elide: Text.ElideMiddle
                            }

                            Text {
                                text: Math.round(installer.progress * 100) + "%"
                                color: win.accent
                                font.family: win.fontBody
                                font.pixelSize: 12
                                font.bold: true
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 10
                            radius: 5
                            color: win.bgCard
                            border.color: win.borderSubtle
                            border.width: 1
                            clip: true

                            Rectangle {
                                height: parent.height
                                width: parent.width * Math.max(0.0, Math.min(1.0, installer.progress))
                                radius: 5
                                color: installer.errorText !== "" ? win.statusRed : win.accent
                                Behavior on width { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }

                    RowLayout {
                        Layout.fillWidth: true
                        visible: installer.errorText !== ""

                        Item { Layout.fillWidth: true }

                        SecondaryButton {
                            text: win.t("Назад", "Back")
                            onClicked: win.currentStep = installer.isUninstalling ? 0 : 2
                        }
                    }
                }

                // ----- STEP 4: FINISHED -----
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 28
                    spacing: 18
                    visible: win.currentStep === 4

                    Item { Layout.fillHeight: true }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 20

                        Rectangle {
                            width: 64
                            height: 64
                            radius: 32
                            color: Qt.rgba(0.06, 0.72, 0.50, 0.16)
                            border.color: win.statusGreen
                            border.width: 2

                            Text {
                                anchors.centerIn: parent
                                text: "\u2713"
                                color: win.statusGreen
                                font.pixelSize: 28
                                font.bold: true
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Text {
                                Layout.fillWidth: true
                                text: installer.isUninstalling
                                      ? win.t("Видалення завершено!", "Uninstall Complete!")
                                      : win.t("Встановлення завершено!", "Installation Complete!")
                                color: win.textPrimary
                                font.family: win.fontDisplay
                                font.pixelSize: 19
                                font.bold: true
                                wrapMode: Text.WordWrap
                            }

                            Text {
                                Layout.fillWidth: true
                                text: installer.isUninstalling
                                      ? win.t("WerkLauncher успішно видалено з вашого комп'ютера.",
                                              "WerkLauncher has been successfully removed from your computer.")
                                      : win.t("WerkLauncher готовий до роботи. Приємної гри!",
                                              "WerkLauncher is ready to launch. Have fun!")
                                color: win.textSecondary
                                font.family: win.fontBody
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                            }
                        }
                    }

                    StyledCheckBox {
                        visible: !installer.isUninstalling
                        text: win.t("Запустити WerkLauncher зараз", "Launch WerkLauncher now")
                        checked: installer.launchAfterInstall
                        onToggled: installer.launchAfterInstall = checked
                    }

                    Item { Layout.fillHeight: true }

                    RowLayout {
                        Layout.fillWidth: true

                        Item { Layout.fillWidth: true }

                        PrimaryButton {
                            text: win.t("Готово", "Finish")
                            onClicked: installer.finishAndLaunch()
                        }
                    }
                }
            }
        }
    }

    // ================= CUSTOM REUSABLE CONTROLS =================
    component PrimaryButton: Button {
        id: pBtn
        property bool danger: false
        implicitHeight: 38
        leftPadding: 20
        rightPadding: 20
        background: Rectangle {
            radius: 8
            color: pBtn.danger
                   ? (pBtn.hovered ? "#f87171" : win.statusRed)
                   : (pBtn.hovered ? win.accentHover : win.accent)
            Behavior on color { ColorAnimation { duration: 120 } }
        }
        contentItem: Text {
            text: pBtn.text
            color: pBtn.danger ? "#ffffff" : win.textOnAccent
            font.family: win.fontBody
            font.pixelSize: 13
            font.bold: true
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }

    component SecondaryButton: Button {
        id: sBtn
        implicitHeight: 38
        leftPadding: 16
        rightPadding: 16
        background: Rectangle {
            radius: 8
            color: sBtn.hovered ? "#252b38" : "#1b202b"
            border.color: sBtn.hovered ? win.borderHover : win.borderSubtle
            border.width: 1
            Behavior on color { ColorAnimation { duration: 120 } }
        }
        contentItem: Text {
            text: sBtn.text
            color: win.textPrimary
            font.family: win.fontBody
            font.pixelSize: 12
            font.weight: Font.Medium
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }

    component StyledCheckBox: CheckBox {
        id: cb
        spacing: 10
        indicator: Rectangle {
            implicitWidth: 18
            implicitHeight: 18
            x: cb.leftPadding
            y: parent.height / 2 - height / 2
            radius: 5
            color: cb.checked ? win.accent : win.bgInput
            border.color: cb.checked ? win.accent : win.borderHover
            border.width: 1

            Text {
                anchors.centerIn: parent
                text: "\u2713"
                visible: cb.checked
                color: win.textOnAccent
                font.pixelSize: 11
                font.bold: true
            }
        }
        contentItem: Text {
            text: cb.text
            color: win.textPrimary
            font.family: win.fontBody
            font.pixelSize: 12
            verticalAlignment: Text.AlignVCenter
            leftPadding: cb.indicator.width + cb.spacing
        }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }
}
