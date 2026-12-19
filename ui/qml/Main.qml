import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "components"
import "pages"

ApplicationWindow {
    id: window
    visible: true
    width: 1100
    height: 720
    minimumWidth: 360
    minimumHeight: 480
    title: "Securitor — " + app.documentState

    readonly property bool compact: width < 760
    property int currentPage: 0

    palette.window: app.theme === "dark" ? "#16181d" : (app.theme === "light" ? "#f6f7f9" : "#f0f2f5")
    palette.windowText: app.theme === "dark" ? "#e8eaed" : "#1b1d21"
    palette.base: app.theme === "dark" ? "#20232a" : "#ffffff"
    palette.text: app.theme === "dark" ? "#e8eaed" : "#1b1d21"
    palette.button: app.theme === "dark" ? "#2b303a" : "#e3e6eb"
    palette.buttonText: app.theme === "dark" ? "#e8eaed" : "#1b1d21"

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            spacing: 8
            Label {
                text: "Securitor"
                font.bold: true
                font.pixelSize: app.fontSize + 4
                Layout.fillWidth: true
            }
            StatusBadge { text: app.documentState }
            StatusBadge {
                text: "BENC: " + app.bencStatus
                tip: app.bencDetail
            }
        }
    }

    footer: ToolBar {
        Label {
            anchors.fill: parent
            anchors.leftMargin: 12
            verticalAlignment: Text.AlignVCenter
            text: app.statusMessage.length > 0 ? app.statusMessage : "Ready"
            elide: Text.ElideRight
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Flickable {
            visible: window.compact
            Layout.fillWidth: true
            Layout.preferredHeight: 42
            clip: true
            contentWidth: mobileNav.width
            contentHeight: 42
            flickableDirection: Flickable.HorizontalFlick
            Row {
                id: mobileNav
                spacing: 2
                Repeater {
                    model: ["Workspace", "Editor", "Files", "Communications", "Settings", "About"]
                    NavItem {
                        label: modelData
                        selected: window.currentPage === index
                        onClicked: window.currentPage = index
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            ColumnLayout {
                visible: !window.compact
                Layout.preferredWidth: 190
                Layout.fillHeight: true
                spacing: 4
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    color: window.palette.window
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 4
                        Repeater {
                            model: ["Workspace", "Editor", "Files", "Communications", "Settings", "About"]
                            NavItem {
                                Layout.fillWidth: true
                                label: modelData
                                selected: window.currentPage === index
                                onClicked: window.currentPage = index
                            }
                        }
                        Item { Layout.fillHeight: true }
                    }
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: window.currentPage
                WorkspacePage {}
                EditorPage { compact: window.compact }
                FilesPage {}
                CommunicationsPage {}
                SettingsPage {}
                AboutPage {}
            }
        }
    }
}
