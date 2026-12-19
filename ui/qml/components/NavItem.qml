import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ItemDelegate {
    id: control
    property string label
    property bool selected: false
    implicitHeight: 38
    highlighted: selected
    Text {
        anchors.fill: parent
        anchors.leftMargin: 10
        verticalAlignment: Text.AlignVCenter
        text: control.label
        font.pixelSize: app.fontSize
        font.bold: control.selected
        color: control.palette.buttonText
    }
}
