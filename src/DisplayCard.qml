import QtQuick
import QtQuick.Controls

Item {
    id: card
    objectName: "card-" + model.name
    property bool selected: index === backend.selectedRow

    Rectangle {
        anchors.fill: parent
        radius: Math.min(10, theme.radius)
        color: card.selected ? "#1c1c21" : "#131316"
        border.width: card.selected ? 2 : 1
        border.color: card.selected ? theme.accent
                     : mouse.containsMouse ? "#3a3a43" : "#26262c"
    }

    Rectangle {
        x: 12
        anchors.verticalCenter: parent.verticalCenter
        width: 30
        height: 30
        radius: 15
        color: model.enabled ? theme.accent : "#242429"
        Text {
            anchors.centerIn: parent
            text: model.number
            color: model.enabled ? theme.accentForeground : "#77777f"
            font.pixelSize: 13
            font.weight: Font.DemiBold
        }
    }

    Column {
        x: 52
        width: card.width - 64
        anchors.verticalCenter: parent.verticalCenter
        spacing: 3

        Row {
            width: parent.width
            spacing: 6
            Text {
                width: parent.width - (mainDot.visible ? 12 : 0)
                text: model.label
                color: model.enabled ? "#f0f0f2" : "#8a8a92"
                font.pixelSize: 13
                font.weight: Font.Medium
                elide: Text.ElideRight
            }
            Rectangle {
                id: mainDot
                y: 4
                width: 5
                height: 5
                radius: 2.5
                visible: model.main
                color: theme.accent
            }
        }

        Text {
            width: parent.width
            text: {
                if (!model.enabled)
                    return qsTr("Off")
                if (model.mirror !== "")
                    return qsTr("Mirrors display %1").arg(model.mirrorNumber)
                return model.modeText + " · " + model.scaleText
            }
            color: "#85858d"
            font.pixelSize: 11
            elide: Text.ElideRight
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: backend.selectedRow = index
    }
}
