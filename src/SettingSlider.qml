import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Column {
    id: root
    property string label: ""
    property real from: 0.5
    property real to: 2.0
    property real stepSize: 0.05
    property real value: 1.0
    property int decimals: 2
    signal moved(real value)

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

    RowLayout {
        width: root.width
        spacing: 8

        Slider {
            id: slider
            Layout.fillWidth: true
            Layout.preferredHeight: 22
            from: root.from
            to: root.to
            stepSize: root.stepSize
            enabled: root.enabled
            padding: 0
            leftPadding: 0
            rightPadding: 0
            topPadding: 0
            bottomPadding: 0

            onMoved: commitTimer.restart()

            background: Rectangle {
                x: slider.leftPadding
                y: slider.topPadding + slider.availableHeight / 2 - height / 2
                width: slider.availableWidth
                height: 3
                radius: 1.5
                color: "#2a2a30"

                Rectangle {
                    width: slider.visualPosition * parent.width
                    height: parent.height
                    radius: 1.5
                    color: root.enabled ? theme.accent : "#4a4a52"
                }
            }

            handle: Rectangle {
                x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
                y: slider.topPadding + slider.availableHeight / 2 - height / 2
                width: 14
                height: 14
                radius: 7
                color: root.enabled ? theme.accent : "#4a4a52"
                border.width: 1
                border.color: root.enabled ? theme.accentForeground : "#66666e"
            }

            Binding {
                target: slider
                property: "value"
                value: root.value
                when: !slider.pressed && !commitTimer.running
                restoreMode: Binding.RestoreBinding
            }
        }

        Text {
            Layout.preferredWidth: 30
            text: slider.value.toFixed(root.decimals)
            color: root.enabled ? "#b9b9c0" : "#66666e"
            font.pixelSize: 10
            horizontalAlignment: Text.AlignRight
        }
    }

    Timer {
        id: commitTimer
        interval: 200
        onTriggered: root.moved(slider.value)
    }
}
