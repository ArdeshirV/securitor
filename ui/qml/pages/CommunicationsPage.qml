import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "../components"

Page {
    id: page
    title: "Communications"
    padding: 12

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        Label {
            text: "Secure Communications"
            font.bold: true
            font.pixelSize: app.fontSize + 4
        }
        Label {
            text: "Transport: " + app.secnetStatus + ". " + app.secnetDetail
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
            font.pixelSize: Math.max(10, app.fontSize - 2)
        }
        Label {
            text: "Message content encryption requires BENC (" + app.bencStatus + "). Transport TLS is not content encryption."
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
            font.pixelSize: Math.max(10, app.fontSize - 2)
        }

        GroupBox {
            Layout.fillWidth: true
            title: "Direct Peer Connection (libsecnet)"
            ColumnLayout {
                anchors.fill: parent
                spacing: 6

                Label { text: "State: " + app.peerState; font.bold: true }
                Label {
                    visible: app.peerFingerprint.length > 0
                    text: "Peer SHA-256: " + app.peerFingerprint
                    wrapMode: Text.WrapAnywhere
                    Layout.fillWidth: true
                }
                Label {
                    visible: app.pairingCode().length > 0
                    text: "Pairing code: " + app.pairingCode()
                    wrapMode: Text.WrapAnywhere
                    Layout.fillWidth: true
                    font.family: "monospace"
                }
                Label {
                    visible: app.peerTrust.length > 0
                    text: "Trust: " + app.peerTrust
                    font.bold: app.peerTrust === "mismatch"
                    color: app.peerTrust === "mismatch" ? "#c0392b" : (app.peerTrust === "verified" ? "#1e8449" : "")
                    Layout.fillWidth: true
                }
                RowLayout {
                    spacing: 6
                    TextField {
                        id: expectedFpField
                        Layout.fillWidth: true
                        placeholderText: "Expected peer fingerprint (SHA-256)"
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Verify Fingerprint"
                        enabled: app.peerFingerprint.length > 0
                        onClicked: app.verifyPeerFingerprint(expectedFpField.text)
                    }
                    AppButton {
                        text: "Connect & Pin"
                        enabled: app.peerAvailable
                        onClicked: app.peerConnectPinned(hostField.text, parseInt(portField.text), caField.text, "localhost", expectedFpField.text)
                    }
                }
                Label {
                    visible: app.peerError.length > 0
                    text: app.peerError
                    color: "#c0392b"
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                TextField {
                    id: hostField
                    Layout.fillWidth: true
                    placeholderText: "Host (connect)"
                    text: "127.0.0.1"
                    font.pixelSize: app.fontSize
                }
                RowLayout {
                    spacing: 6
                    Label { text: "Port" }
                    TextField {
                        id: portField
                        Layout.preferredWidth: 90
                        text: "47830"
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Connect"
                        enabled: app.peerAvailable
                        onClicked: app.peerConnect(hostField.text, parseInt(portField.text), caField.text, "localhost")
                    }
                    AppButton {
                        text: "Listen"
                        enabled: app.peerAvailable
                        onClicked: app.peerStartListen(parseInt(portField.text), certField.text, keyField.text)
                    }
                }
                TextField {
                    id: caField
                    Layout.fillWidth: true
                    placeholderText: "CA certificate file (client)"
                    font.pixelSize: app.fontSize
                }
                TextField {
                    id: certField
                    Layout.fillWidth: true
                    placeholderText: "Server certificate file (listen)"
                    font.pixelSize: app.fontSize
                }
                TextField {
                    id: keyField
                    Layout.fillWidth: true
                    placeholderText: "Server private key file (listen)"
                    font.pixelSize: app.fontSize
                }
                TextField {
                    id: msgField
                    Layout.fillWidth: true
                    placeholderText: "Message to send"
                    font.pixelSize: app.fontSize
                }
                RowLayout {
                    spacing: 6
                    AppButton {
                        text: "Send"
                        enabled: app.peerState === "Connected"
                        onClicked: { if (app.peerSend(msgField.text)) msgField.text = "" }
                    }
                    AppButton {
                        text: "Receive One"
                        enabled: app.peerState === "Connected"
                        onClicked: app.peerReceiveMessage()
                    }
                    AppButton { text: "Reconnect"; enabled: app.peerState !== "Connected"; onClicked: app.reconnectToLastPeer() }
                    AppButton { text: "Disconnect"; onClicked: app.peerDisconnect() }
                    AppButton { text: "Stop"; onClicked: app.peerStop() }
                }
                RowLayout {
                    spacing: 6
                    TextField {
                        id: filePathField
                        Layout.fillWidth: true
                        placeholderText: "File path to send"
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Send File"
                        enabled: app.peerState === "Connected" && !app.peerTransferActive
                        onClicked: app.peerSendFileAsync(filePathField.text)
                    }
                    TextField {
                        id: recvDirField
                        Layout.preferredWidth: 160
                        placeholderText: "Receive dir"
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Recv File"
                        enabled: app.peerState === "Connected" && !app.peerTransferActive
                        onClicked: app.peerReceiveFileAsync(recvDirField.text)
                    }
                }
                RowLayout {
                    spacing: 6
                    visible: app.peerTransferActive || app.peerTransferState.length > 0
                    Label {
                        text: "Transfer: " + (app.peerTransferState.length > 0 ? app.peerTransferState : "Idle")
                              + " " + Math.round(app.peerTransferProgress * 100) + "%"
                        font.pixelSize: app.fontSize
                    }
                    ProgressBar {
                        Layout.fillWidth: true
                        from: 0; to: 1
                        value: app.peerTransferProgress
                    }
                    AppButton {
                        text: "Pause"
                        enabled: app.peerTransferActive && app.peerTransferState === "Active"
                        onClicked: app.peerPauseTransfer()
                    }
                    AppButton {
                        text: "Resume"
                        enabled: app.peerTransferActive && app.peerTransferState === "Paused"
                        onClicked: app.peerResumeTransfer()
                    }
                    AppButton {
                        text: "Cancel"
                        enabled: app.peerTransferActive
                        onClicked: app.peerCancelTransfer()
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 140
                    clip: true
                    model: app.peerMessages
                    delegate: Label {
                        width: ListView.view.width
                        text: "[" + modelData.type + "] " + modelData.text
                        wrapMode: Text.WrapAnywhere
                        font.pixelSize: app.fontSize
                    }
                }
            }
        }

        GroupBox {
            Layout.fillWidth: true
            title: "Device Pairing (QR / one-time token)"
            ColumnLayout {
                anchors.fill: parent
                spacing: 6
                Label {
                    text: "State: " + app.pairingState + (app.pairingError.length > 0 ? " — " + app.pairingError : "")
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        id: pairPortField
                        Layout.preferredWidth: 90
                        placeholderText: "Port"
                        font.pixelSize: app.fontSize
                    }
                    TextField {
                        id: pairHostField
                        Layout.fillWidth: true
                        placeholderText: "Advertised host (e.g. 192.168.1.20)"
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Create Pairing Offer"
                        onClicked: app.pairingStartOffer(parseInt(pairPortField.text), pairHostField.text)
                    }
                    AppButton { text: "Cancel"; onClicked: app.pairingCancelOffer() }
                }
                Label {
                    visible: app.pairingOfferPayload.length > 0
                    text: app.pairingOfferPayload
                    wrapMode: Text.WrapAnywhere
                    font.family: "monospace"
                    font.pixelSize: Math.max(9, app.fontSize - 2)
                    Layout.fillWidth: true
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        id: pairQrPathField
                        Layout.fillWidth: true
                        placeholderText: "QR image path (.png)"
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Save QR"
                        enabled: app.pairingOfferPayload.length > 0 && app.qrAvailable
                        onClicked: app.pairingSaveQr(pairQrPathField.text)
                    }
                    AppButton {
                        text: "Import QR"
                        enabled: app.qrAvailable
                        onClicked: app.pairingImportQr(pairQrPathField.text)
                    }
                }
                Label {
                    visible: !app.qrAvailable
                    text: "QR image encode/decode unavailable (OpenCV not built in); paste the pairing payload below instead."
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                TextField {
                    id: pairPayloadField
                    Layout.fillWidth: true
                    placeholderText: "Paste scanned pairing payload (SECURITOR-PAIR|v1|...)"
                    font.pixelSize: app.fontSize
                }
                RowLayout {
                    spacing: 6
                    AppButton {
                        text: "Use Payload"
                        enabled: pairPayloadField.text.length > 0
                        onClicked: app.pairingAcceptPayload(pairPayloadField.text)
                    }
                    AppButton {
                        text: "Send Pairing Hello"
                        enabled: app.pairingState === "Imported" && app.peerState === "Connected"
                        onClicked: app.pairingSendHello()
                    }
                }
                Label { text: "Paired devices"; font.bold: true }
                ListView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 90
                    clip: true
                    model: app.pairedDevices
                    delegate: RowLayout {
                        width: ListView.view.width
                        spacing: 6
                        Label {
                            Layout.fillWidth: true
                            text: modelData.endpoint + "  " + modelData.fingerprint
                            elide: Text.ElideMiddle
                            font.pixelSize: app.fontSize
                        }
                        AppButton {
                            text: "Revoke"
                            onClicked: app.revokePairedDevice(modelData.id)
                        }
                    }
                }
            }
        }

        GroupBox {
            Layout.fillWidth: true
            title: "SMS Payload (.bct, BENC text container)"
            ColumnLayout {
                anchors.fill: parent
                spacing: 6
                Label {
                    text: "Encrypts text through BENC into a text container and splits it into <=160-char fragments (SC1). Always confirm before sending.\n" + app.smsTransportReason
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        id: smsPlainField
                        Layout.fillWidth: true
                        placeholderText: "Plaintext to encrypt"
                        font.pixelSize: app.fontSize
                    }
                    TextField {
                        id: smsPasswordField
                        Layout.preferredWidth: 160
                        echoMode: TextInput.Password
                        placeholderText: "Password"
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Encrypt to Fragments"
                        enabled: app.bencStatus === "Available" && smsPlainField.text.length > 0
                        onClicked: {
                            var f = app.smsEncryptToFragments(smsPlainField.text, smsPasswordField.text)
                            smsPasswordField.text = ""
                            smsFragmentsView.text = f.join("\n")
                        }
                    }
                }
                ScrollView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 90
                    TextArea {
                        id: smsFragmentsView
                        placeholderText: "Fragments (one per line) — paste received fragments here"
                        font.pixelSize: app.fontSize
                    }
                }
                RowLayout {
                    spacing: 6
                    AppButton {
                        text: "Reassemble & Decrypt"
                        enabled: app.bencStatus === "Available" && smsFragmentsView.text.length > 0
                        onClicked: {
                            var lines = smsFragmentsView.text.split("\n").filter(function(l) { return l.length > 0 })
                            var out = app.smsDecryptFragments(lines, smsPasswordField.text)
                            smsPasswordField.text = ""
                            smsPlainField.text = out
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: app.statusMessage
                        elide: Text.ElideRight
                        font.pixelSize: Math.max(9, app.fontSize - 2)
                    }
                }
            }
        }

        GroupBox {
            Layout.fillWidth: true
            title: "LAN Discovery (libsecnet SNPD, not authentication)"
            ColumnLayout {
                anchors.fill: parent
                spacing: 6
                RowLayout {
                    spacing: 6
                    TextField {
                        id: discPortField
                        Layout.preferredWidth: 110
                        placeholderText: "Discovery port"
                        text: "47820"
                        font.pixelSize: app.fontSize
                    }
                    TextField {
                        id: svcPortField
                        Layout.preferredWidth: 110
                        placeholderText: "Service port"
                        text: "47830"
                        font.pixelSize: app.fontSize
                    }
                    TextField {
                        id: peerIdField
                        Layout.fillWidth: true
                        placeholderText: "Local peer id"
                        text: "securitor-peer"
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Discover"
                        enabled: app.peerAvailable
                        onClicked: app.peerStartDiscovery(parseInt(discPortField.text), parseInt(svcPortField.text), peerIdField.text)
                    }
                    AppButton { text: "Stop"; onClicked: app.peerStopDiscovery() }
                }
                Label {
                    text: "Status: " + (app.discoveryStatus.length > 0 ? app.discoveryStatus : "Idle")
                    font.pixelSize: Math.max(10, app.fontSize - 2)
                }
                Repeater {
                    model: app.discoveredPeers
                    RowLayout {
                        spacing: 6
                        Label {
                            Layout.fillWidth: true
                            text: modelData.peerId + "  " + modelData.host + ":" + modelData.port
                            font.pixelSize: app.fontSize
                        }
                        AppButton {
                            text: "Use"
                            onClicked: {
                                hostField.text = modelData.host
                                portField.text = modelData.port
                            }
                        }
                    }
                }
            }
        }

        GroupBox {
            Layout.fillWidth: true
            title: "Relay (opaque forwarding; TLS stays end-to-end)"
            ColumnLayout {
                anchors.fill: parent
                spacing: 6
                RowLayout {
                    spacing: 6
                    TextField {
                        id: relayPortField
                        Layout.preferredWidth: 110
                        placeholderText: "Relay port"
                        text: "47900"
                        font.pixelSize: app.fontSize
                    }
                    ComboBox {
                        id: relaySecretField
                        editable: true
                        Layout.fillWidth: true
                        model: []
                        editText: ""
                        displayText: editText.length > 0 ? editText : "Relay secret (optional)"
                    }
                    AppButton {
                        text: "Start Relay"
                        enabled: app.peerAvailable
                        onClicked: app.peerStartRelay(parseInt(relayPortField.text), relaySecretField.editText)
                    }
                    AppButton { text: "Stop Relay"; onClicked: app.peerStopRelay() }
                }
                RowLayout {
                    spacing: 6
                    TextField {
                        id: relayRoomField
                        Layout.fillWidth: true
                        placeholderText: "Room"
                        text: "room1"
                        font.pixelSize: app.fontSize
                    }
                    CheckBox {
                        id: relayServerRole
                        text: "TLS server role"
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Connect via Relay"
                        enabled: app.peerAvailable
                        onClicked: app.peerConnectRelay(hostField.text, parseInt(portField.text), relayRoomField.text, caField.text, certField.text, keyField.text, relayServerRole.checked, relaySecretField.editText)
                    }
                }
            }
        }

        GroupBox {
            Layout.fillWidth: true
            title: "Identities & Messages (local application model)"
            ColumnLayout {
                anchors.fill: parent
                spacing: 6
                RowLayout {
                    spacing: 6
                    TextField {
                        id: identityName
                        Layout.fillWidth: true
                        placeholderText: "Display name"
                        font.pixelSize: app.fontSize
                    }
                    TextField {
                        id: identityFp
                        Layout.preferredWidth: 160
                        placeholderText: "Fingerprint"
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Create Identity"
                        onClicked: {
                            if (app.commCreateIdentity(identityName.text, identityFp.text).length > 0) identityName.text = ""
                        }
                    }
                }
                Repeater {
                    model: app.identities
                    Label {
                        text: "[id] " + modelData.name + "  " + modelData.fingerprint +
                              (modelData.verified ? "  (verified)" : "  (unverified)")
                        font.pixelSize: app.fontSize
                    }
                }
                RowLayout {
                    spacing: 6
                    TextField {
                        id: contactName
                        Layout.fillWidth: true
                        placeholderText: "Contact name"
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Create Contact"
                        onClicked: {
                            if (app.commCreateContact(contactName.text, "", "").length > 0) contactName.text = ""
                        }
                    }
                }
                Repeater {
                    model: app.contacts
                    RowLayout {
                        spacing: 6
                        Label {
                            Layout.fillWidth: true
                            text: modelData.name + (modelData.trusted ? " (trusted)" : "")
                            font.pixelSize: app.fontSize
                        }
                        AppButton {
                            text: "Open Chat"
                            onClicked: app.commOpenConversation(modelData.id)
                        }
                    }
                }
                Label {
                    visible: app.commActiveConversation.length > 0
                    text: "Active conversation: " + app.commActiveConversation
                    font.pixelSize: Math.max(10, app.fontSize - 2)
                    opacity: 0.8
                }
                RowLayout {
                    spacing: 6
                    TextField {
                        id: chatBody
                        Layout.fillWidth: true
                        placeholderText: app.commActiveConversation.length > 0
                                          ? "Message body" : "Open a chat first"
                        enabled: app.commActiveConversation.length > 0
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Add"
                        enabled: app.commActiveConversation.length > 0
                        onClicked: {
                            if (app.commActiveConversation.length > 0 && chatBody.text.length > 0) {
                                app.commSendMessage(app.commActiveConversation, chatBody.text)
                                chatBody.text = ""
                            }
                        }
                    }
                }
                Repeater {
                    model: app.commMessages
                    RowLayout {
                        spacing: 6
                        function stateText(s) {
                            switch (s) {
                            case 1: return "queued"
                            case 2: return "sending"
                            case 3: return "sent"
                            case 4: return "delivered"
                            case 5: return "read"
                            case 6: return "failed"
                            default: return "draft"
                            }
                        }
                        Label {
                            text: (modelData.outgoing ? "> " : "< ") + modelData.body
                            font.pixelSize: app.fontSize
                        }
                        Label {
                            text: stateText(modelData.state)
                                + (modelData.retryCount > 0 ? " (retry " + modelData.retryCount + "/5)" : "")
                            opacity: 0.6
                            font.pixelSize: Math.max(9, app.fontSize - 2)
                        }
                        AppButton {
                            visible: modelData.outgoing && (modelData.state === 6 || modelData.state === 1)
                            text: "Retry"
                            onClicked: app.commRetryMessage(app.commActiveConversation, modelData.id)
                        }
                    }
                }
            }
        }
        Item { Layout.fillHeight: true }
    }
}
