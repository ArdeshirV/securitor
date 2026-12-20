import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "../components"

Page {
    title: "Workspace"
    padding: 12

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Label {
                text: "Workspace"
                font.bold: true
                font.pixelSize: app.fontSize + 4
                Layout.fillWidth: true
            }
            AppButton { text: "Up"; onClicked: app.workspaceUp() }
        }

        Flickable {
            Layout.fillWidth: true
            Layout.preferredHeight: 30
            clip: true
            contentWidth: crumbRow.width
            contentHeight: 30
            flickableDirection: Flickable.HorizontalFlick
            Row {
                id: crumbRow
                spacing: 4
                Repeater {
                    model: app.workspaceBreadcrumb
                    AppButton {
                        text: modelData.name
                        onClicked: app.workspaceOpenFolder(modelData.id)
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            TextField {
                id: newFolderName
                Layout.fillWidth: true
                placeholderText: "New folder name"
                font.pixelSize: app.fontSize
            }
            AppButton {
                text: "New Folder"
                onClicked: {
                    if (app.workspaceCreateFolder(newFolderName.text)) newFolderName.text = ""
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            AppButton {
                text: "Import File"
                enabled: !app.vaultLocked
                onClicked: importDialog.open()
            }
            Item { Layout.fillWidth: true }
        }
        FileDialog {
            id: importDialog
            title: "Select file to encrypt into workspace"
            fileMode: FileDialog.OpenFile
            onAccepted: {
                var path = selectedFile.toString().replace(/^file:\/\//, "")
                var name = path.split("/").pop()
                app.workspaceImportFile(name, path)
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            TextField {
                id: newFileName
                Layout.fillWidth: true
                placeholderText: "New file name"
                font.pixelSize: app.fontSize
            }
            SpinBox {
                id: newFileSize
                from: 0
                to: 1000000000
                value: 0
            }
            AppButton {
                text: "New File"
                onClicked: {
                    if (app.workspaceCreateFile(newFileName.text, newFileSize.value)) newFileName.text = ""
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            TextField {
                Layout.fillWidth: true
                placeholderText: "Search workspace"
                text: app.workspaceSearchQuery
                onTextChanged: app.workspaceSearchQuery = text
                font.pixelSize: app.fontSize
            }
            ComboBox {
                id: sortBox
                model: ["Name", "Modified", "Size", "Type"]
                onActivated: app.workspaceSetSort(model[index], true)
            }
        }

        Label {
            visible: app.workspaceError.length > 0
            text: app.workspaceError
            color: "#c0392b"
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Label {
            text: "In-memory workspace only. Items are not persisted or encrypted until BENC encryption and an encrypted metadata store are available (B-003)."
            font.pixelSize: Math.max(10, app.fontSize - 2)
            opacity: 0.8
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        ListView {
            id: items
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: app.workspaceItems
            delegate: RowLayout {
                width: items.width
                spacing: 6
                Label {
                    Layout.fillWidth: true
                    text: (modelData.isFolder ? "[dir] " : "[file] ") + modelData.name +
                          (modelData.isFolder ? "" : "  (" + modelData.size + " bytes)")
                    elide: Text.ElideMiddle
                    font.pixelSize: app.fontSize
                }
                AppButton {
                    visible: modelData.isFolder
                    text: "Open"
                    onClicked: app.workspaceOpenFolder(modelData.id)
                }
                AppButton {
                    visible: !modelData.isFolder
                    text: "Open"
                    onClicked: app.workspaceOpenFile(modelData.id)
                }
                AppButton {
                    text: "Move/Copy"
                    onClicked: {
                        moveDialog.itemId = modelData.id
                        moveDialog.itemName = modelData.name
                        moveDialog.open()
                    }
                }
                AppButton {
                    text: "Rename"
                    onClicked: {
                        renameDialog.itemId = modelData.id
                        renameField.text = modelData.name
                        renameDialog.open()
                    }
                }
                AppButton {
                    text: "Delete"
                    onClicked: {
                        deleteDialog.itemId = modelData.id
                        deleteDialog.itemName = modelData.name
                        deleteDialog.open()
                    }
                }
            }
        }

        Label {
            text: "Total size: " + app.workspaceTotalSize + " bytes"
            font.pixelSize: Math.max(10, app.fontSize - 2)
        }
    }

    Dialog {
        id: renameDialog
        property string itemId: ""
        title: "Rename item"
        modal: true
        standardButtons: Dialog.NoButton
        ColumnLayout {
            spacing: 8
            TextField {
                id: renameField
                Layout.preferredWidth: 280
                font.pixelSize: app.fontSize
            }
            Label {
                visible: app.workspaceError.length > 0
                text: app.workspaceError
                color: "#c0392b"
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            RowLayout {
                spacing: 6
                AppButton {
                    text: "Rename"
                    onClicked: {
                        if (app.workspaceRename(renameDialog.itemId, renameField.text)) renameDialog.close()
                    }
                }
                AppButton { text: "Cancel"; onClicked: renameDialog.close() }
            }
        }
    }

    Dialog {
        id: deleteDialog
        property string itemId: ""
        property string itemName: ""
        title: "Delete " + deleteDialog.itemName + "?"
        modal: true
        standardButtons: Dialog.NoButton
        ColumnLayout {
            spacing: 8
            Label {
                text: "Delete " + deleteDialog.itemName + "? Folders delete all contents. This cannot be undone."
                wrapMode: Text.WordWrap
                Layout.preferredWidth: 300
            }
            RowLayout {
                spacing: 6
                AppButton {
                    text: "Delete"
                    onClicked: {
                        if (app.workspaceDelete(deleteDialog.itemId)) deleteDialog.close()
                    }
                }
                AppButton { text: "Cancel"; onClicked: deleteDialog.close() }
            }
        }
    }

    Dialog {
        id: moveDialog
        property string itemId: ""
        property string itemName: ""
        title: "Move or copy " + moveDialog.itemName
        modal: true
        standardButtons: Dialog.NoButton
        ColumnLayout {
            spacing: 8
            Label { text: "Destination folder:" }
            ComboBox {
                id: destCombo
                Layout.preferredWidth: 280
                model: app.workspaceFolders
                textRole: "name"
            }
            Label {
                visible: app.workspaceError.length > 0
                text: app.workspaceError
                color: "#c0392b"
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            RowLayout {
                spacing: 6
                AppButton {
                    text: "Move"
                    onClicked: {
                        var target = destCombo.model[destCombo.currentIndex]
                        if (app.workspaceMove(moveDialog.itemId, target.id)) moveDialog.close()
                    }
                }
                AppButton {
                    text: "Copy"
                    onClicked: {
                        var target = destCombo.model[destCombo.currentIndex]
                        if (app.workspaceCopy(moveDialog.itemId, target.id).length > 0) moveDialog.close()
                    }
                }
                AppButton { text: "Cancel"; onClicked: moveDialog.close() }
            }
        }
    }
}
