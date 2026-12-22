import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Page {
    title: "Settings"
    padding: 12

    ScrollView {
        anchors.fill: parent
        clip: true

        ColumnLayout {
            width: parent.width - 24
            spacing: 12

            Label {
                text: "Application Settings"
                font.bold: true
                font.pixelSize: app.fontSize + 4
            }

            RowLayout {
                spacing: 10
                Label { text: "Theme"; Layout.preferredWidth: 180 }
                ComboBox {
                    Layout.preferredWidth: 180
                    model: ["system", "light", "dark"]
                    currentIndex: Math.max(0, model.indexOf(app.theme))
                    onActivated: app.theme = model[index]
                }
            }

            RowLayout {
                spacing: 10
                Label { text: "Font size"; Layout.preferredWidth: 180 }
                SpinBox {
                    from: 8; to: 48; value: app.fontSize
                    onValueModified: app.fontSize = value
                }
            }

            RowLayout {
                spacing: 10
                Label { text: "Word wrap"; Layout.preferredWidth: 180 }
                CheckBox {
                    checked: app.wordWrap
                    onToggled: app.wordWrap = checked
                }
            }

            RowLayout {
                spacing: 10
                Label { text: "Tab size"; Layout.preferredWidth: 180 }
                SpinBox {
                    from: 1; to: 16; value: app.tabSize
                    onValueModified: app.tabSize = value
                }
            }

            RowLayout {
                spacing: 10
                Label { text: "Auto-lock (minutes)"; Layout.preferredWidth: 180 }
                SpinBox {
                    from: 1; to: 1440; value: app.autoLockMinutes
                    onValueModified: app.autoLockMinutes = value
                }
            }
            Label {
                text: "The vault locks automatically after this many minutes without activity and immediately when the application leaves the active state."
                font.pixelSize: Math.max(10, app.fontSize - 2)
                opacity: 0.8
            }

            RowLayout {
                spacing: 10
                Label { text: "Clipboard clear (seconds)"; Layout.preferredWidth: 180 }
                SpinBox {
                    from: 0; to: 3600; value: app.clipboardClearSeconds
                    onValueModified: app.clipboardClearSeconds = value
                }
            }
            Label {
                text: "Copies made with Ctrl+C/Ctrl+X in the editor are tracked and auto-cleared after this delay; clipboard content replaced elsewhere is never erased."
                font.pixelSize: Math.max(10, app.fontSize - 2)
                opacity: 0.8
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            AppButton {
                text: "Save Settings"
                onClicked: app.saveSettings()
            }
            Label {
                text: "Settings persist to the user configuration directory. No passwords or document content are stored."
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
                opacity: 0.8
            }
            Item { Layout.preferredHeight: 12 }
        }
    }
}
