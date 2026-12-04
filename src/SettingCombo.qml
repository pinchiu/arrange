import QtQuick
import QtQuick.Controls

Column {
    id: root
    property string label: ""
    property string name: ""
    property alias model: combo.model
    property int currentIndex: -1
    property bool popupOpen: combo.popup.visible
    property bool comboFocused: combo.activeFocus
    signal activated(int index)

    spacing: 6
    enabled: true

    Text {
        text: root.label
        color: "#83838b"
        font.pixelSize: 10
        font.letterSpacing: 0.8
        font.capitalization: Font.AllUppercase
        opacity: root.enabled ? 1 : 0.5
    }

    ComboBox {
        id: combo
        objectName: "combo-" + root.name
        width: root.width
        height: 38
        font.pixelSize: 13
        textRole: "label"
        enabled: root.enabled
        hoverEnabled: true
        wheelEnabled: false
        padding: 0
        Accessible.name: root.label

        background: Rectangle {
            color: combo.hovered || combo.popup.visible ? "#1b1b1f" : "#161619"
            border.width: 1
            border.color: combo.popup.visible ? theme.accent
                         : combo.hovered ? "#3a3a42" : "#2a2a30"
            radius: Math.min(8, theme.radius)
            opacity: combo.enabled ? 1 : 0.55
        }

        contentItem: Text {
            leftPadding: 12
            rightPadding: 32
            text: combo.displayText
            color: combo.enabled ? "#eeeef0" : "#77777d"
            font: combo.font
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        indicator: Text {
            x: combo.width - width - 12
            y: (combo.height - height) / 2
            text: "⌄"
            color: "#8a8a92"
            font.pixelSize: 14
        }

        popup: Popup {
            y: combo.height + 4
            width: combo.width
            padding: 5
            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

            background: Rectangle {
                color: "#1a1a1e"
                border.width: 1
                border.color: "#303038"
                radius: Math.min(10, theme.radius)
            }

            contentItem: ListView {
                clip: true
                implicitHeight: Math.min(contentHeight, 264)
                model: combo.delegateModel
                currentIndex: combo.highlightedIndex
                boundsBehavior: Flickable.StopAtBounds
                ScrollIndicator.vertical: ScrollIndicator {}
            }
        }

        delegate: ItemDelegate {
            id: entry
            required property var modelData
            required property int index

            width: combo.width - 10
            height: 34
            padding: 0

            contentItem: Text {
                leftPadding: 10
                rightPadding: 26
                text: entry.modelData ? entry.modelData.label : ""
                color: entry.highlighted ? theme.accentForeground : "#e6e6e9"
                font.pixelSize: 13
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }

            Text {
                anchors.right: parent.right
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                visible: combo.currentIndex === entry.index
                text: "✓"
                color: entry.highlighted ? theme.accentForeground : theme.accent
                font.pixelSize: 11
            }

            background: Rectangle {
                color: entry.highlighted ? theme.accent : "transparent"
                radius: Math.min(6, theme.radius)
            }
        }

        onActivated: (index) => root.activated(index)

        // ComboBox writes currentIndex itself, which would break the caller's
        // binding; re-apply it from the model whenever the popup is closed.
        Binding {
            target: combo
            property: "currentIndex"
            value: root.currentIndex
            when: !combo.popup.visible
            restoreMode: Binding.RestoreBinding
        }
    }
}
