import QtQuick

Item {
    id: control
    property bool checked: false
    property bool hovered: mouse.containsMouse
    signal toggled()

    implicitWidth: 40
    implicitHeight: 23
    opacity: enabled ? 1 : 0.4

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: control.checked ? theme.accent : (mouse.containsMouse ? "#34343b" : "#29292f")
        border.width: 1
        border.color: control.checked ? theme.accent : "#3a3a42"
        Behavior on color { ColorAnimation { duration: 100 } }
    }

    Rectangle {
        width: 17
        height: 17
        radius: 8.5
        y: 3
        x: control.checked ? control.width - width - 3 : 3
        color: control.checked ? theme.accentForeground : "#c9c9ce"
        Behavior on x { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        enabled: control.enabled
        onClicked: control.toggled()
    }
}
