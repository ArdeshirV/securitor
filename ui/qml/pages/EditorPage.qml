import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "../components"

Page {
    id: page
    property bool compact: false
    property bool previewMode: false
    title: "Editor"
    padding: compact ? 8 : 12

    FileDialog {
        id: openDialog
        title: "Open Document"
        fileMode: FileDialog.OpenFile
        nameFilters: ["Documents (*.txt *.md *.markdown *.rtf)", "All files (*)"]
        onAccepted: {
            if (!app.openDocument(selectedFile)) {
                // status message already set
            }
        }
    }

    Connections {
        target: app
        function onCursorMoveRequested(position) {
            editor.cursorPosition = position
            editor.forceActiveFocus()
        }
    }

    Dialog {
        id: closeDialog
        property int tabIndex: -1
        title: "Unsaved changes"
        modal: true
        standardButtons: Dialog.NoButton
        Text { text: "This document has unsaved changes." }
        footer: RowLayout {
            spacing: 6
            AppButton {
                text: "Save"
                onClicked: { app.closeTabWithDecision(closeDialog.tabIndex, 0); closeDialog.close() }
            }
            AppButton {
                text: "Discard"
                onClicked: { app.closeTabWithDecision(closeDialog.tabIndex, 1); closeDialog.close() }
            }
            AppButton {
                text: "Cancel"
                onClicked: { app.closeTabWithDecision(closeDialog.tabIndex, 2); closeDialog.close() }
            }
        }
    }

    Dialog {
        id: vaultSaveDialog
        title: "Save to encrypted vault"
        modal: true
        standardButtons: Dialog.NoButton
        ColumnLayout {
            spacing: 8
            Label { text: "Document name (with extension):" }
            TextField {
                id: vaultNameField
                Layout.preferredWidth: 320
                font.pixelSize: app.fontSize
            }
            Label {
                visible: app.statusMessage.length > 0
                text: app.statusMessage
                wrapMode: Text.WordWrap
                Layout.preferredWidth: 320
            }
            RowLayout {
                spacing: 6
                AppButton {
                    text: "Save"
                    onClicked: { if (app.saveDocumentToVault(vaultNameField.text).length > 0) vaultSaveDialog.close() }
                }
                AppButton { text: "Cancel"; onClicked: vaultSaveDialog.close() }
            }
        }
    }

    Dialog {
        id: vaultListDialog
        title: "Encrypted vault documents"
        modal: true
        standardButtons: Dialog.NoButton
        ColumnLayout {
            spacing: 6
            Repeater {
                model: app.vaultDocuments
                RowLayout {
                    spacing: 6
                    Label {
                        Layout.fillWidth: true
                        text: modelData.name + "  [" + modelData.format + "]"
                        font.pixelSize: app.fontSize
                    }
                    AppButton {
                        text: "Open"
                        onClicked: {
                            if (app.openVaultDocument(modelData.id)) vaultListDialog.close()
                        }
                    }
                    AppButton {
                        text: "Delete"
                        onClicked: app.removeVaultDocument(modelData.id)
                    }
                }
            }
            Label {
                visible: app.vaultDocuments.length === 0
                text: "No documents in vault yet."
            }
            AppButton { text: "Close"; onClicked: vaultListDialog.close() }
        }
    }

    FileDialog {
        id: saveDialog
        title: "Save Document As"
        fileMode: FileDialog.SaveFile
        nameFilters: ["Text (*.txt)", "Markdown (*.md)", "RTF (*.rtf)"]
        onAccepted: app.saveDocumentAs(selectedFile)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        Rectangle {
            visible: app.recoveryAvailable
            Layout.fillWidth: true
            implicitHeight: recoveryRow.implicitHeight + 12
            color: "#fff3cd"
            radius: 4
            border.color: "#e0a800"
            RowLayout {
                id: recoveryRow
                anchors.fill: parent
                anchors.margins: 6
                spacing: 6
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: "Encrypted draft recovered from vault: " + app.recoveryName
                          + (app.recoveryPreview.length > 0 ? " — \"" + app.recoveryPreview + "…\"" : "")
                    font.pixelSize: app.fontSize
                    color: "#000000"
                }
                AppButton { text: "Recover"; onClicked: app.recoverDraft() }
                AppButton { text: "Discard"; onClicked: app.discardRecovery() }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            AppButton { text: "New"; onClicked: app.newDocument() }
            AppButton { text: "Open"; onClicked: openDialog.open() }
            AppButton { text: "Save"; onClicked: app.saveDocument() }
            AppButton { text: "Save As"; onClicked: saveDialog.open() }
            AppButton {
                text: "Save to Vault"
                enabled: !app.vaultLocked
                onClicked: { vaultNameField.text = app.documentPath.length > 0 ? app.documentPath.split("/").pop() : "Untitled.txt"; vaultSaveDialog.open() }
            }
            AppButton {
                text: "Save Workspace File"
                visible: app.workspaceFileOpen
                enabled: app.workspaceFileOpen
                onClicked: app.workspaceSaveFile()
            }
            AppButton {
                text: "Vault Docs"
                enabled: !app.vaultLocked
                onClicked: vaultListDialog.open()
            }
            AppButton { text: "Undo"; onClicked: editor.undo() }
            AppButton { text: "Redo"; onClicked: editor.redo() }
            ComboBox {
                model: ["utf-8", "utf-16le", "utf-16be", "latin1"]
                currentIndex: Math.max(0, model.indexOf(app.documentEncoding))
                onActivated: app.documentEncoding = model[index]
            }
            Item { Layout.fillWidth: true }
        }

        Flickable {
            visible: app.tabs.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            clip: true
            contentWidth: tabRow.width
            contentHeight: 32
            flickableDirection: Flickable.HorizontalFlick
            Row {
                id: tabRow
                spacing: 4
                Repeater {
                    model: app.tabs
                    Row {
                        height: 30
                        spacing: 2
                        AppButton {
                            text: modelData.title
                            highlighted: index === app.activeTab
                            onClicked: app.selectTab(index)
                        }
                        AppButton {
                            text: "x"
                            implicitWidth: 28
                            onClicked: {
                                if (app.isTabModified(index)) {
                                    closeDialog.tabIndex = index
                                    closeDialog.open()
                                } else {
                                    app.closeTab(index)
                                }
                            }
                        }
                    }
                }
            }
        }

        Label {
            text: (app.documentPath.length > 0 ? app.documentPath : "Untitled") +
                  "  [" + app.documentState + "]" +
                  "  Lines: " + app.lineCount +
                  "  Words: " + app.wordCount +
                  "  Chars: " + app.charCount +
                  "  Ln " + app.cursorLine + ", Col " + app.cursorColumn
            elide: Text.ElideMiddle
            Layout.fillWidth: true
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            CheckBox {
                text: "Markdown preview"
                checked: page.previewMode
                onToggled: page.previewMode = checked
                font.pixelSize: app.fontSize
            }
            Item { Layout.fillWidth: true }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: page.previewMode ? 1 : 0

            ScrollView {
                id: editorScroll
                clip: true
                background: Rectangle { color: page.palette.base }

                TextArea {
                    id: editor
                    KeyNavigation.tab: editor
                    Keys.onPressed: function(event) {
                        if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_S) {
                            app.saveDocument(); event.accepted = true
                        } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_F) {
                            findField.forceActiveFocus(); event.accepted = true
                        } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_O) {
                            openDialog.open(); event.accepted = true
                        } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_N) {
                            app.newDocument(); event.accepted = true
                        } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_H) {
                            app.replaceAll(); event.accepted = true
                        } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_C) {
                            if (editor.selectedText.length > 0) {
                                app.copySecureText(editor.selectedText); event.accepted = true
                            }
                        } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_X) {
                            if (editor.selectedText.length > 0) {
                                const start = editor.selectionStart;
                                const end = editor.selectionEnd;
                                app.copySecureText(editor.selectedText);
                                editor.remove(start, end);
                                event.accepted = true
                            }
                        }
                    }
                    text: app.documentText
                    onTextChanged: {
                        if (text !== app.documentText) app.documentText = text
                    }
                    font.pixelSize: app.fontSize
                    font.family: "monospace"
                    wrapMode: app.wordWrap ? TextArea.Wrap : TextArea.NoWrap
                    tabStopDistance: app.tabSize * font.pixelSize * 0.6
                    selectByMouse: true
                    placeholderText: "Open a .txt, .md or .rtf document or start typing..."
                    color: page.palette.text
                    background: Rectangle { color: page.palette.base }
                    leftPadding: lineNumbers.width + 12
                    onCursorPositionChanged: app.updateCursor(cursorPosition)
                }
                
                Connections {
                    target: app
                    function onSearchMatchStartChanged() {
                        if (app.searchMatchStart >= 0 && app.searchMatchLength > 0) {
                            editor.select(app.searchMatchStart, app.searchMatchStart + app.searchMatchLength)
                        }
                    }
                }

                Item {
                    id: lineNumbers
                    width: 34
                    height: editorScroll.availableHeight
                    y: 0
                    z: 2
                    Text {
                        id: lineText
                        x: 4
                        y: 6 - editorScroll.contentItem.contentY
                        text: {
                            var n = Math.max(1, app.lineCount)
                            var out = ""
                            for (var i = 1; i <= n; ++i) out += i + (i < n ? "\n" : "")
                            return out
                        }
                        font.pixelSize: app.fontSize
                        font.family: "monospace"
                        color: page.palette.text
                        opacity: 0.45
                    }
                    Rectangle {
                        anchors.right: parent.right
                        width: 1
                        height: parent.height
                        color: app.theme === "dark" ? "#333a45" : "#d0d5dd"
                    }
                }
            }

            ScrollView {
                clip: true
                background: Rectangle { color: page.palette.base }
                TextArea {
                    readOnly: true
                    text: app.markdownHtml
                    textFormat: TextEdit.RichText
                    font.pixelSize: app.fontSize
                    wrapMode: TextArea.Wrap
                    color: page.palette.text
                    background: Rectangle { color: page.palette.base }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: app.theme === "dark" ? "#333a45" : "#d0d5dd"
        }

        GridLayout {
            Layout.fillWidth: true
            columns: page.compact ? 2 : 4
            columnSpacing: 6
            rowSpacing: 6

            RowLayout {
                Layout.columnSpan: page.compact ? 2 : 4
                spacing: 6
                Label { text: "Go to line"; font.pixelSize: app.fontSize }
                SpinBox {
                    id: lineSpin
                    from: 1
                    to: Math.max(1, app.lineCount)
                    value: 1
                }
                AppButton {
                    text: "Go"
                    onClicked: app.goToLine(lineSpin.value)
                }
            }

            TextField {
                id: findField
                Layout.fillWidth: true
                Layout.columnSpan: page.compact ? 2 : 1
                placeholderText: "Find"
                text: app.searchQuery
                onTextChanged: app.searchQuery = text
                font.pixelSize: app.fontSize
            }
            TextField {
                Layout.fillWidth: true
                Layout.columnSpan: page.compact ? 2 : 1
                placeholderText: "Replace with"
                text: app.replaceText
                onTextChanged: app.replaceText = text
                font.pixelSize: app.fontSize
            }
            AppButton { text: "Find Prev"; onClicked: app.findPrevious() }
            AppButton { text: "Find Next"; onClicked: app.findNext() }
            AppButton { text: "Replace All"; onClicked: app.replaceAll() }
            CheckBox {
                text: "Case"
                checked: app.searchCaseSensitive
                onToggled: app.searchCaseSensitive = checked
                font.pixelSize: app.fontSize
            }
            CheckBox {
                text: "Whole word"
                checked: app.searchWholeWord
                onToggled: app.searchWholeWord = checked
                font.pixelSize: app.fontSize
            }
            CheckBox {
                text: "Regex"
                checked: app.searchRegex
                onToggled: app.searchRegex = checked
                font.pixelSize: app.fontSize
            }
            CheckBox {
                text: "Wrap"
                checked: app.searchWrap
                onToggled: app.searchWrap = checked
                font.pixelSize: app.fontSize
            }
        }
    }
}
