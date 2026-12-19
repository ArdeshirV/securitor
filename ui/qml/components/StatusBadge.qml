import QtQuick
import QtQuick.Controls

Rectangle {
    id: control
    property string text
    property string tip
    implicitWidth: label.implicitWidth + 16
    implicitHeight: 24
    radius: 5
    color: app.theme === "dark" ? "#2d3440" : "#dde2ea"
    Text {
        id: label
        anchors.centerIn: parent
        text: control.text
        font.pixelSize: Math.max(10, app.fontSize - 3)
        color: control.palette.text
    }
    ToolTip.visible: hover.hovered && control.tip.length > 0
    ToolTip.text: control.tip
    HoverHandler { id: hover }
}
