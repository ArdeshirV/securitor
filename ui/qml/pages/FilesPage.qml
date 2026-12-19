import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Page {
    title: "Files"
    padding: 12

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        Label {
            text: "Secure File Management"
            font.bold: true
            font.pixelSize: app.fontSize + 4
        }
        Label {
            text: "Encrypt/decrypt operations are unavailable: BENC public API integration is blocked (B-001)."
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Label {
            text: "Plaintext import/export and file metadata require the verified encryption path before being exposed here."
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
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
