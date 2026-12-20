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
            text: "Core data models exist for identities, contacts, conversations, messages, offline queue, and SMS fragment reassembly. Transport (libsecnet), encrypted persistence (BENC), and UI wiring are not yet enabled."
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
