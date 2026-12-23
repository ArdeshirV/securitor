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

    Dialog {
        id: vaultDialog
        title: "Unlock encrypted vault"
        modal: true
        closePolicy: Popup.NoAutoClose
        standardButtons: Dialog.NoButton
        onClosed: vaultPassword.text = ""
        ColumnLayout {
            spacing: 8
            Label {
                text: "Enter the vault password to load your encrypted settings, recent files and contacts."
                wrapMode: Text.WordWrap
                Layout.preferredWidth: 320
            }
            TextField {
                id: vaultPassword
                echoMode: TextInput.Password
                Layout.preferredWidth: 320
                placeholderText: "Vault password"
            }
            Label {
                visible: app.vaultError.length > 0
                text: app.vaultError
                color: "#c0392b"
                wrapMode: Text.WordWrap
                Layout.preferredWidth: 320
            }
            CheckBox {
                id: rememberCheck
                text: "Remember password in system keyring"
                enabled: app.keyringAvailable
                font.pixelSize: app.fontSize
            }
            Label {
                visible: !app.keyringAvailable
                text: "System keyring not available; use password each time."
                font.pixelSize: Math.max(10, app.fontSize - 2)
                opacity: 0.8
            }
            RowLayout {
                spacing: 6
                AppButton {
                    text: "Unlock"
                    onClicked: {
                        var pw = vaultPassword.text
                        if (app.unlockVault(pw)) {
                            if (rememberCheck.checked) app.rememberVaultPassword(pw)
                            pw = ""
                            vaultPassword.text = ""
                            vaultDialog.close()
                        }
                    }
                }
                AppButton {
                    text: "Unlock from Keyring"
                    visible: app.keyringAvailable
                    onClicked: {
                        if (app.unlockVaultFromKeyring()) {
                            vaultPassword.text = ""
                            vaultDialog.close()
                        }
                    }
                }
                AppButton { text: "Continue locked"; onClicked: vaultDialog.close() }
            }
        }
    }

    TapHandler {
        onTapped: app.notifyUserActivity()
    }

    Connections {
        target: Qt.application
        function onStateChanged() {
            if (Qt.application.state !== Qt.ApplicationActive) app.lockVault()
        }
    }

    Component.onCompleted: {
        if (app.vaultLocked) vaultDialog.open()
    }
}
