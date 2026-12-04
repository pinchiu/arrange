import QtQuick
import QtQuick.Controls

Item {
    id: overlay
    objectName: "help-overlay"
    signal closeRequested()

    z: 200

    Rectangle {
        anchors.fill: parent
        color: "#000000"
        opacity: 0.62
        MouseArea {
            anchors.fill: parent
            onClicked: overlay.closeRequested()
        }
    }

    Rectangle {
        width: Math.min(580, overlay.width - 24)
        height: body.implicitHeight + 48
        anchors.centerIn: parent
        color: "#141418"
        radius: Math.min(16, theme.radius)
        border.width: 1
        border.color: "#303038"

        MouseArea { anchors.fill: parent }

        Column {
            id: body
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 24
            spacing: 13

            Text {
                text: qsTr("Keyboard shortcuts")
                color: "#f2f2f3"
                font.pixelSize: 19
                font.weight: Font.DemiBold
            }

            Column {
                width: parent.width
                spacing: 6

                Repeater {
                    model: [
                        { key: "Space", text: qsTr("Apply or keep the layout") },
                        { key: "Esc", text: qsTr("Revert the layout being tested") },
                        { key: "1 – 9", text: qsTr("Select a display") },
                        { key: "Drag", text: qsTr("Move a screen") },
                        { key: "Ctrl + Z", text: qsTr("Undo") },
                        { key: "Ctrl + Shift + Z", text: qsTr("Redo") },
                        { key: "R", text: qsTr("Reload from Hyprland") },
                        { key: "Q", text: qsTr("Quit") },
                        { key: "?", text: qsTr("Show or hide this help") }
                    ]

                    delegate: Item {
                        width: body.width
                        height: 26

                        Rectangle {
                            width: 142
                            height: 24
                            anchors.verticalCenter: parent.verticalCenter
                            radius: Math.min(5, theme.radius)
                            color: "#1d1d22"
                            border.width: 1
                            border.color: "#2e2e35"

                            Text {
                                anchors.centerIn: parent
                                text: modelData.key
                                color: "#d8d8dd"
                                font.pixelSize: 11
                                font.family: "monospace"
                            }
                        }

                        Text {
                            x: 158
                            width: parent.width - 158
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData.text
                            color: "#b9b9c0"
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }
                }
            }

            Text {
                text: qsTr("Press ? or Esc to close")
                color: "#6f6f78"
                font.pixelSize: 10
            }
        }
    }
}
