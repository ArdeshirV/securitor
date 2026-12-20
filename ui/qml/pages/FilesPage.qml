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
                    CheckBox {
                        id: overwriteCheck
                        text: "Allow overwrite"
                        font.pixelSize: app.fontSize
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
                else outputField.text = path
            }
        }
        Dialog {
            id: approveDialog
            title: "Confirm operation"
            modal: true
            standardButtons: Dialog.NoButton
            ColumnLayout {
                spacing: 4
                Repeater {
                    model: pendingLines
                    Label { text: modelData; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                }
                RowLayout {
                    spacing: 6
                    AppButton {
                        text: pendingKind === "encrypt" ? "Approve & Encrypt" : "Approve & Decrypt"
                        onClicked: {
                            var ok = false
                            if (pendingKind === "encrypt")
                                ok = app.encryptFileTo(inputField.text, outputField.text, passwordField.text, overwriteCheck.checked)
                            else
                                ok = app.decryptFileTo(inputField.text, outputField.text, passwordField.text, overwriteCheck.checked)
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
