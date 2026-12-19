import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Page {
    title: "Workspace"
    padding: 12

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        Label {
            text: "Encrypted Workspace"
            font.bold: true
            font.pixelSize: app.fontSize + 4
        }
        Label {
            text: "Workspace creation, folder hierarchy, metadata protection, locking, import/export and backup are not available yet because content encryption through BENC is blocked (B-001)."
            wrapMode: Text.WordWrap
            font.pixelSize: app.fontSize
            Layout.fillWidth: true
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: app.theme === "dark" ? "#333a45" : "#d0d5dd"
        }
        Label {
            text: "BENC capability: " + app.bencStatus
            font.bold: true
        }
        Label {
            text: app.bencDetail
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Item { Layout.fillHeight: true }
    }
}
