import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Page {
    title: "Communications"
    padding: 12

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        Label {
            text: "Secure Communications"
            font.bold: true
            font.pixelSize: app.fontSize + 4
        }
        Label {
            text: "Contacts, identities, conversations, P2P messaging, file transfer, SMS workflows and relay are not implemented yet."
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Label {
            text: "libsecnet status: " + app.secnetStatus
            font.bold: true
        }
        Label {
            text: app.secnetDetail
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Label {
            text: "Message content encryption requires BENC (" + app.bencStatus + ")."
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Item { Layout.fillHeight: true }
    }
}
