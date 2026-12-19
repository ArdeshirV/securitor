import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Page {
    title: "About"
    padding: 12

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        Label {
            text: "Securitor"
            font.bold: true
            font.pixelSize: app.fontSize + 8
        }
        Label { text: "Universal Secure Document & Communication Environment" }
        Label { text: "Version: " + app.appVersion }
        Label {
            text: "Built with C++17, Qt 6, Qt Quick/QML and CMake."
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: app.theme === "dark" ? "#333a45" : "#d0d5dd"
        }
        Label { text: "Dependencies"; font.bold: true }
        Label {
            text: "BENC: " + app.bencStatus + " — " + app.bencDetail
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Label {
            text: "libsecnet: " + app.secnetStatus + " — " + app.secnetDetail
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Item { Layout.fillHeight: true }
    }
}
