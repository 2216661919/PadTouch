import QtQuick
Rectangle {
    id: key
    property string title
    property bool selected: false
    property bool quiet: false
    property int size: 17
    signal hit()
    implicitWidth: label.implicitWidth + 44
    implicitHeight: 52
    radius: height/2
    color: mouse.pressed ? "#5cffffff" : selected ? "#f0f7ff" : quiet ? "transparent" : "#21ffffff"
    scale: mouse.pressed ? .946 : 1
    Behavior on scale { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }
    Text { id: label; anchors.centerIn: parent; text: key.title; color: key.selected ? "#233959" : "#f5f9ff"; font.pixelSize: key.size; font.weight: Font.Medium }
    MouseArea { id: mouse; anchors.fill: parent; onClicked: key.hit() }
}
