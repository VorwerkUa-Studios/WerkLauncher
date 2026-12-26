import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    required property var dialogController
    color: Theme.bgRoot

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // Top Co-op Tunnel Card
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: coopCol.implicitHeight + 24
            radius: Theme.radiusMd
            color: Theme.bgCard
            border.color: Theme.borderSubtle
            border.width: 1

            ColumnLayout {
                id: coopCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Rectangle {
                        width: 10
                        height: 10
                        radius: 5
                        color: {
                            if (!dialogController || !dialogController.hasCredentials) return Theme.textMuted
                            return dialogController.isConnected ? Theme.statusRunning : Theme.statusWarning
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeBody
                        font.weight: Font.DemiBold
                        color: Theme.textPrimary
                        elide: Text.ElideRight
                        text: {
                            if (!dialogController || !dialogController.hasCredentials)
                                return qsTranslate("FriendsDialog", "Log in with an Oracle account to use Friends & Co-op")
                            if (dialogController.isConnected)
                                return qsTranslate("FriendsDialog", "Online as %1").arg(dialogController.currentUsername)
                            return qsTranslate("FriendsDialog", "Connecting to Oracle social server...")
                        }
                    }

                    Rectangle {
                        visible: dialogController && dialogController.isHosting
                        radius: Theme.radiusPill
                        color: Theme.alpha(Theme.statusRunning, 0.16)
                        border.color: Theme.statusRunning
                        border.width: 1
                        implicitHeight: 24
                        implicitWidth: hostBadgeTxt.implicitWidth + 16
                        Text {
                            id: hostBadgeTxt
                            anchors.centerIn: parent
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeCaption
                            font.weight: Font.DemiBold
                            color: Theme.statusRunning
                            text: dialogController
                                  ? qsTranslate("FriendsDialog", "Hosting • %1 guests").arg(dialogController.hostGuestCount)
                                  : ""
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        text: qsTranslate("FriendsDialog", "LAN Port:")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                        color: Theme.textSecondary
                    }

                    AppSpinBox {
                        id: lanPortSpin
                        from: 1024
                        to: 65535
                        value: 25565
                        editable: true
                        enabled: dialogController && dialogController.hasCredentials && !dialogController.isHosting
                    }

                    Text {
                        text: qsTranslate("FriendsDialog", "Max:")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                        color: Theme.textSecondary
                    }

                    AppSpinBox {
                        id: maxPlayersSpin
                        from: 1
                        to: 50
                        value: 10
                        editable: true
                        enabled: dialogController && dialogController.hasCredentials && !dialogController.isHosting
                    }

                    AppTextField {
                        id: worldNameField
                        Layout.fillWidth: true
                        placeholderText: qsTranslate("FriendsDialog", "World name (optional)")
                        text: qsTranslate("FriendsDialog", "My Minecraft World")
                        enabled: dialogController && dialogController.hasCredentials && !dialogController.isHosting
                    }

                    AppButton {
                        size: "sm"
                        highlighted: !(dialogController && dialogController.isHosting)
                        enabled: dialogController && dialogController.hasCredentials
                        text: (dialogController && dialogController.isHosting)
                              ? qsTranslate("FriendsDialog", "Stop Hosting")
                              : qsTranslate("FriendsDialog", "Open World to Friends")
                        onClicked: dialogController.toggleHost(lanPortSpin.value, worldNameField.text, maxPlayersSpin.value)
                    }
                }

                // Active Client Tunnel Banner
                Rectangle {
                    visible: dialogController && dialogController.isClientActive
                    Layout.fillWidth: true
                    implicitHeight: 38
                    radius: Theme.radiusSm
                    color: Theme.alpha(Theme.statusRunning, 0.12)
                    border.color: Theme.statusRunning
                    border.width: 1

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 8
                        spacing: 8

                        Text {
                            Layout.fillWidth: true
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                            color: Theme.textPrimary
                            text: dialogController
                                  ? qsTranslate("FriendsDialog", "Tunnel active • Direct Connect: %1").arg(dialogController.clientLocalAddress)
                                  : ""
                        }

                        AppButton {
                            size: "sm"
                            text: qsTranslate("FriendsDialog", "Copy IP")
                            onClicked: dialogController.copyText(dialogController.clientLocalAddress)
                        }

                        AppButton {
                            size: "sm"
                            text: qsTranslate("FriendsDialog", "Disconnect")
                            onClicked: dialogController.stopClientTunnel()
                        }
                    }
                }

                // Status Notice Banner
                Text {
                    visible: dialogController && dialogController.statusNotice !== ""
                    Layout.fillWidth: true
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                    color: (dialogController && dialogController.statusNoticeError) ? Theme.statusError : Theme.accent
                    text: dialogController ? dialogController.statusNotice : ""
                    wrapMode: Text.WordWrap
                }
            }
        }

        // Main Body: Friends Sidebar + Chat Area
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            // Left: Friends & Requests
            Rectangle {
                Layout.preferredWidth: 290
                Layout.fillHeight: true
                radius: Theme.radiusMd
                color: Theme.bgCard
                border.color: Theme.borderSubtle
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        AppTextField {
                            id: addFriendField
                            Layout.fillWidth: true
                            placeholderText: qsTranslate("FriendsDialog", "Friend's nickname...")
                            enabled: dialogController && dialogController.hasCredentials
                            onAccepted: {
                                if (text.trim() !== "") {
                                    dialogController.sendFriendRequest(text)
                                    text = ""
                                }
                            }
                        }

                        AppButton {
                            size: "sm"
                            highlighted: true
                            enabled: dialogController && dialogController.hasCredentials && addFriendField.text.trim() !== ""
                            text: qsTranslate("FriendsDialog", "Add")
                            onClicked: {
                                dialogController.sendFriendRequest(addFriendField.text)
                                addFriendField.text = ""
                            }
                        }
                    }

                    // Incoming requests
                    Text {
                        visible: dialogController && dialogController.requestsList.length > 0
                        text: qsTranslate("FriendsDialog", "Friend Requests")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                        font.weight: Font.DemiBold
                        color: Theme.textSecondary
                    }

                    ListView {
                        visible: dialogController && dialogController.requestsList.length > 0
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(110, contentHeight)
                        clip: true
                        spacing: 4
                        model: dialogController ? dialogController.requestsList : []
                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 36
                            radius: Theme.radiusSm
                            color: Theme.bgInput
                            border.color: Theme.borderSubtle
                            border.width: 1

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 6
                                spacing: 4
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.username
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSizeSmall
                                    color: Theme.textPrimary
                                    elide: Text.ElideRight
                                }
                                AppButton {
                                    size: "sm"
                                    highlighted: true
                                    text: qsTranslate("FriendsDialog", "Accept")
                                    onClicked: dialogController.respondFriendRequest(modelData.userId, "accept")
                                }
                                AppButton {
                                    size: "sm"
                                    text: qsTranslate("FriendsDialog", "Decline")
                                    onClicked: dialogController.respondFriendRequest(modelData.userId, "decline")
                                }
                            }
                        }
                    }

                    Text {
                        text: qsTranslate("FriendsDialog", "Friends")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                        font.weight: Font.DemiBold
                        color: Theme.textSecondary
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 6
                        model: dialogController ? dialogController.friendsList : []

                        Text {
                            anchors.centerIn: parent
                            visible: parent.count === 0
                            text: qsTranslate("FriendsDialog", "No friends yet")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                            color: Theme.textMuted
                        }

                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 52
                            radius: Theme.radiusSm
                            property bool isSelected: dialogController && dialogController.selectedPeerId === modelData.userId
                            color: isSelected ? Theme.bgCardSelected : (friendArea.containsMouse ? Theme.bgCardHover : Theme.bgInput)
                            border.color: isSelected ? Theme.accent : Theme.borderSubtle
                            border.width: 1

                            MouseArea {
                                id: friendArea
                                anchors.fill: parent
                                hoverEnabled: true
                                onClicked: dialogController.selectPeer(modelData.userId, modelData.username, modelData.coopRoomId || "")
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 8

                                Rectangle {
                                    width: 10
                                    height: 10
                                    radius: 5
                                    color: {
                                        if (!modelData.online) return Theme.textMuted
                                        if (modelData.coopRoomId) return Theme.accent
                                        return Theme.statusRunning
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1
                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.username
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSizeBody
                                        font.weight: Font.DemiBold
                                        color: Theme.textPrimary
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSizeCaption
                                        color: modelData.coopRoomId ? Theme.accent : Theme.textSecondary
                                        elide: Text.ElideRight
                                        text: {
                                            if (!modelData.online) return qsTranslate("FriendsDialog", "Offline")
                                            if (modelData.coopRoomId) return qsTranslate("FriendsDialog", "Hosting: %1").arg(modelData.instanceName || "")
                                            if (modelData.status === "playing" && modelData.instanceName) return qsTranslate("FriendsDialog", "Playing %1").arg(modelData.instanceName)
                                            return qsTranslate("FriendsDialog", "Online")
                                        }
                                    }
                                }

                                AppButton {
                                    visible: !!modelData.coopRoomId
                                    implicitHeight: 28
                                    highlighted: true
                                    text: qsTranslate("FriendsDialog", "Join")
                                    onClicked: dialogController.joinRoom(modelData.coopRoomId, modelData.username)
                                }
                            }
                        }
                    }
                }
            }

            // Right: Chat & Actions
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: Theme.radiusMd
                color: Theme.bgCard
                border.color: Theme.borderSubtle
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Text {
                            Layout.fillWidth: true
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSubheading
                            font.weight: Font.DemiBold
                            color: Theme.textPrimary
                            text: (dialogController && dialogController.selectedPeerName !== "")
                                  ? dialogController.selectedPeerName
                                  : qsTranslate("FriendsDialog", "Select a friend to chat or join")
                        }

                        AppButton {
                            visible: dialogController && dialogController.selectedPeerRoomId !== ""
                            highlighted: true
                            text: qsTranslate("FriendsDialog", "Join World")
                            onClicked: dialogController.joinRoom(dialogController.selectedPeerRoomId, dialogController.selectedPeerName)
                        }

                        AppButton {
                            visible: dialogController && dialogController.selectedPeerId !== "" && dialogController.isHosting
                            text: qsTranslate("FriendsDialog", "Invite to World")
                            onClicked: dialogController.inviteSelectedPeer(worldNameField.text)
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: Theme.borderSubtle
                    }

                    ListView {
                        id: chatList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 8
                        model: dialogController ? dialogController.messagesList : []
                        onCountChanged: Qt.callLater(positionViewAtEnd)

                        delegate: Item {
                            width: ListView.view.width
                            height: bubble.height

                            Rectangle {
                                id: bubble
                                width: Math.min(parent.width * 0.78, msgCol.implicitWidth + 20)
                                height: msgCol.implicitHeight + 14
                                anchors.right: modelData.isMe ? parent.right : undefined
                                anchors.left: modelData.isMe ? undefined : parent.left
                                radius: Theme.radiusMd
                                color: modelData.isMe ? Theme.alpha(Theme.accent, 0.20) : Theme.bgInput
                                border.color: modelData.isMe ? Theme.alpha(Theme.accent, 0.45) : Theme.borderSubtle
                                border.width: 1

                                ColumnLayout {
                                    id: msgCol
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 4

                                    Text {
                                        Layout.maximumWidth: chatList.width * 0.72
                                        text: modelData.body
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSizeBody
                                        color: Theme.textPrimary
                                        wrapMode: Text.WordWrap
                                    }

                                    RowLayout {
                                        spacing: 8
                                        Text {
                                            text: modelData.time
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontSizeCaption
                                            color: Theme.textMuted
                                        }
                                        AppButton {
                                            visible: modelData.msgType === "coop_invite" && !!modelData.roomId
                                            implicitHeight: 22
                                            highlighted: true
                                            text: qsTranslate("FriendsDialog", "Join")
                                            onClicked: dialogController.joinRoom(modelData.roomId, dialogController.selectedPeerName)
                                        }
                                    }
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        AppTextField {
                            id: chatInput
                            Layout.fillWidth: true
                            placeholderText: qsTranslate("FriendsDialog", "Write a message...")
                            enabled: dialogController && dialogController.selectedPeerId !== ""
                            onAccepted: {
                                if (text.trim() !== "") {
                                    dialogController.sendMessage(text)
                                    text = ""
                                }
                            }
                        }

                        AppButton {
                            highlighted: true
                            enabled: dialogController && dialogController.selectedPeerId !== "" && chatInput.text.trim() !== ""
                            text: qsTranslate("FriendsDialog", "Send")
                            onClicked: {
                                dialogController.sendMessage(chatInput.text)
                                chatInput.text = ""
                            }
                        }
                    }
                }
            }
        }
    }
}
