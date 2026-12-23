import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "../components"

Page {
    id: page
    title: "Files"
    padding: 12

    property string fileKind: "in"
    property string pendingKind: "encrypt"
    property var pendingLines: []

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        Label {
            text: "Secure File Management"
            font.bold: true
            font.pixelSize: app.fontSize + 4
        }
        Label {
            text: app.bencStatus === "Available"
                ? "Encrypt/decrypt via BENC. Inputs above 64 MiB are refused; existing outputs require explicit overwrite approval."
                : "Encryption unavailable: " + app.bencDetail
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        GroupBox {
            Layout.fillWidth: true
            title: "Encrypt / Decrypt File"
            ColumnLayout {
                anchors.fill: parent
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        id: inputField
                        Layout.fillWidth: true
                        placeholderText: "Input file path"
                        font.pixelSize: app.fontSize
                    }
                    AppButton { text: "Browse In"; onClicked: { fileKind = "in"; fileDialog.open() } }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        id: outputField
                        Layout.fillWidth: true
                        placeholderText: "Output file path"
                        font.pixelSize: app.fontSize
                    }
                    AppButton { text: "Browse Out"; onClicked: { fileKind = "out"; fileDialog.open() } }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        id: passwordField
                        Layout.fillWidth: true
                        echoMode: TextInput.Password
                        placeholderText: "Password"
                        font.pixelSize: app.fontSize
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        id: keyField
                        Layout.fillWidth: true
                        placeholderText: app.bencMlkemAvailable
                            ? "ML-KEM key file (public key for encrypt, secret key for decrypt)"
                            : "ML-KEM key file (unavailable: BENC 2.0.0 required)"
                        enabled: app.bencMlkemAvailable
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Browse Key"
                        enabled: app.bencMlkemAvailable
                        onClicked: { fileKind = "key"; fileDialog.open() }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    AppButton {
                        text: "Encrypt"
                        enabled: app.bencStatus === "Available"
                        onClicked: { pendingKind = "encrypt"; pendingLines = app.fileCryptoPreflight("encrypt", inputField.text, outputField.text, overwriteCheck.checked); approveDialog.open() }
                    }
                    AppButton {
                        text: "Decrypt"
                        enabled: app.bencStatus === "Available"
                        onClicked: { pendingKind = "decrypt"; pendingLines = app.fileCryptoPreflight("decrypt", inputField.text, outputField.text, overwriteCheck.checked); approveDialog.open() }
                    }
                    AppButton {
                        text: "Encrypt (PQ)"
                        enabled: app.bencStatus === "Available" && app.bencMlkemAvailable
                              && keyField.text.length > 0
                        onClicked: {
                            pendingKind = "encryptHybrid"
                            var lines = app.fileCryptoPreflight("encrypt", inputField.text, outputField.text, overwriteCheck.checked)
                            lines.push("Mode: password + FIPS 203 ML-KEM (BENC hybrid, container v7)")
                            lines.push("ML-KEM public key: " + keyField.text)
                            pendingLines = lines
                            approveDialog.open()
                        }
                    }
                    AppButton {
                        text: "Decrypt (PQ)"
                        enabled: app.bencStatus === "Available" && app.bencMlkemAvailable
                              && keyField.text.length > 0
                        onClicked: {
                            pendingKind = "decryptHybrid"
                            var lines = app.fileCryptoPreflight("decrypt", inputField.text, outputField.text, overwriteCheck.checked)
                            lines.push("Mode: password + FIPS 203 ML-KEM (BENC hybrid, container v7)")
                            lines.push("ML-KEM secret key: " + keyField.text)
                            pendingLines = lines
                            approveDialog.open()
                        }
                    }
                    CheckBox {
                        id: overwriteCheck
                        text: "Allow overwrite"
                        font.pixelSize: app.fontSize
                    }
                }
            }
        }

        GroupBox {
            Layout.fillWidth: true
            visible: app.fileOpActive || app.fileOpLabel.length > 0
            title: "File Operation"
            ColumnLayout {
                anchors.fill: parent
                spacing: 6
                Label {
                    Layout.fillWidth: true
                    text: (app.fileOpActive ? app.fileOpLabel : "Idle") + "  " + Math.round(app.fileOpProgress * 100) + "%"
                    font.pixelSize: app.fontSize
                }
                RowLayout {
                    spacing: 6
                    ProgressBar { Layout.fillWidth: true; from: 0; to: 1; value: app.fileOpProgress }
                    AppButton { text: "Cancel"; enabled: app.fileOpActive; onClicked: app.cancelFileOp() }
                }
            }
        }

        GroupBox {
            Layout.fillWidth: true
            title: "Post-Quantum Key Generation (ML-KEM)"
            ColumnLayout {
                anchors.fill: parent
                spacing: 6
                Label {
                    text: app.bencMlkemAvailable
                        ? "Generate a FIPS 203 ML-KEM key pair through BENC. Writes base64 key files with owner-only permissions; refuses to overwrite existing files."
                        : "ML-KEM key generation unavailable: " + app.bencDetail
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        id: pubKeyField
                        Layout.fillWidth: true
                        placeholderText: "Public key output path (share this)"
                        font.pixelSize: app.fontSize
                    }
                    TextField {
                        id: privKeyField
                        Layout.fillWidth: true
                        placeholderText: "Secret key output path (keep private)"
                        font.pixelSize: app.fontSize
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    ComboBox {
                        id: paramSetBox
                        model: ["ML-KEM-512", "ML-KEM-768", "ML-KEM-1024"]
                        currentIndex: 1
                    }
                    AppButton {
                        text: "Generate ML-KEM Keys"
                        enabled: app.bencMlkemAvailable
                        onClicked: {
                            var bits = paramSetBox.currentIndex === 0 ? 512
                                     : (paramSetBox.currentIndex === 2 ? 1024 : 768)
                            app.generateMlkemKeyFiles(pubKeyField.text, privKeyField.text, bits)
                        }
                    }
                }
            }
        }

        FileDialog {
            id: fileDialog
            title: "Select file"
            fileMode: FileDialog.OpenFile
        }
        Connections {
            target: fileDialog
            function onAccepted() {
                var path = fileDialog.selectedFile.toString().replace(/^file:\/\//, "")
                if (fileKind === "in") inputField.text = path
                else if (fileKind === "key") keyField.text = path
                else outputField.text = path
            }
        }
        Dialog {
            id: approveDialog
            title: "Confirm operation"
            modal: true
            standardButtons: Dialog.NoButton
            // Clear the password whenever the dialog closes, including Cancel/Esc.
            onClosed: passwordField.text = ""
            ColumnLayout {
                spacing: 4
                Repeater {
                    model: pendingLines
                    Label { text: modelData; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                }
                RowLayout {
                    spacing: 6
                    AppButton {
                        text: pendingKind === "encrypt" || pendingKind === "encryptHybrid"
                              ? "Approve & Encrypt" : "Approve & Decrypt"
                        onClicked: {
                            if (pendingKind === "encrypt")
                                app.encryptFileToAsync(inputField.text, outputField.text, passwordField.text, "", overwriteCheck.checked)
                            else if (pendingKind === "decrypt")
                                app.decryptFileToAsync(inputField.text, outputField.text, passwordField.text, "", overwriteCheck.checked)
                            else if (pendingKind === "encryptHybrid")
                                app.encryptFileToAsync(inputField.text, outputField.text, passwordField.text, keyField.text, overwriteCheck.checked)
                            else
                                app.decryptFileToAsync(inputField.text, outputField.text, passwordField.text, keyField.text, overwriteCheck.checked)
                            passwordField.text = ""
                            approveDialog.close()
                        }
                    }
                    AppButton { text: "Cancel"; onClicked: approveDialog.close() }
                }
            }
        }

        GroupBox {
            Layout.fillWidth: true
            title: "Recent Files"
            ColumnLayout {
                anchors.fill: parent
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true
                    TextField {
                        id: recentFilter
                        Layout.fillWidth: true
                        placeholderText: "Search recent files"
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Clear"
                        onClicked: app.clearRecentFiles()
                    }
                }

                ListView {
                    id: list
                    Layout.fillWidth: true
                    Layout.preferredHeight: 220
                    clip: true
                    model: recentFilter.text.length > 0 ? app.searchRecentFiles(recentFilter.text) : app.recentFiles
                    delegate: RowLayout {
                        width: list.width
                        spacing: 6
                        Label {
                            Layout.fillWidth: true
                            text: (modelData.pinned ? "★ " : "  ") + modelData.path + "  (" + modelData.type + ")"
                            elide: Text.ElideMiddle
                            font.pixelSize: app.fontSize
                        }
                        AppButton {
                            text: "Open"
                            onClicked: app.openDocument(modelData.path)
                        }
                        AppButton {
                            text: modelData.pinned ? "Unpin" : "Pin"
                            onClicked: app.togglePinRecentFile(modelData.path)
                        }
                        AppButton {
                            text: "Remove"
                            onClicked: app.removeRecentFile(modelData.path)
                        }
                    }
                }
            }
        }
        Item { Layout.fillHeight: true }
    }
}
