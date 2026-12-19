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

        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            AppButton { text: "New"; onClicked: app.newDocument() }
            AppButton { text: "Open"; onClicked: openDialog.open() }
            AppButton { text: "Save"; onClicked: app.saveDocument() }
            AppButton { text: "Save As"; onClicked: saveDialog.open() }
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
                            onClicked: app.closeTab(index)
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
                  "  Chars: " + app.charCount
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
                clip: true
                background: Rectangle { color: page.palette.base }

                TextArea {
                    id: editor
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

            TextField {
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
        }
    }
}
