import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win

    width: 1120
    height: 840
    minimumWidth: 1024
    minimumHeight: 626
    visible: true
    title: qsTr("Arrange")
    color: "#0b0b0c"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    property bool quitConfirmVisible: false
    property bool allowClose: false
    property string toast: ""

    function applyOrKeep() {
        if (backend.pending)
            backend.keep()
        else if (backend.dirty)
            backend.apply()
    }

    function requestQuit() {
        if (backend.dirty || backend.pending)
            win.quitConfirmVisible = true
        else
            Qt.quit()
    }

    function confirmQuit() {
        win.allowClose = true
        if (backend.pending)
            backend.revert()
        Qt.quit()
    }

    Shortcut {
        sequences: ["?", "F1"]
        context: Qt.ApplicationShortcut
        enabled: !win.quitConfirmVisible && !panel.popupOpen
        onActivated: win.helpVisible = !win.helpVisible
    }

    Shortcut {
        sequence: "Space"
        context: Qt.ApplicationShortcut
        enabled: !win.helpVisible && !win.quitConfirmVisible && !panel.popupOpen
                 && !panel.comboFocused
        onActivated: win.applyOrKeep()
    }

    Shortcut {
        sequence: "Escape"
        context: Qt.ApplicationShortcut
        enabled: !panel.popupOpen
        onActivated: {
            if (win.quitConfirmVisible)
                win.quitConfirmVisible = false
            else if (win.helpVisible)
                win.helpVisible = false
            else if (backend.pending)
                backend.revert()
        }
    }

    Shortcut {
        sequences: [StandardKey.Undo]
        context: Qt.ApplicationShortcut
        enabled: !win.helpVisible && !win.quitConfirmVisible && !panel.popupOpen
        onActivated: backend.undo()
    }

    Shortcut {
        sequences: [StandardKey.Redo, "Ctrl+Shift+Z"]
        context: Qt.ApplicationShortcut
        enabled: !win.helpVisible && !win.quitConfirmVisible && !panel.popupOpen
        onActivated: backend.redo()
    }

    Shortcut {
        sequence: "Q"
        context: Qt.ApplicationShortcut
        enabled: !win.helpVisible && !win.quitConfirmVisible && !panel.popupOpen
        onActivated: win.requestQuit()
    }

    Shortcut {
        sequence: "R"
        context: Qt.ApplicationShortcut
        enabled: !win.helpVisible && !win.quitConfirmVisible && !panel.popupOpen
                 && !backend.dirty && !backend.pending
        onActivated: backend.refresh()
    }

    Shortcut { sequence: "1"; context: Qt.ApplicationShortcut; enabled: !win.helpVisible && !win.quitConfirmVisible && !panel.popupOpen; onActivated: backend.selectedRow = 0 }
    Shortcut { sequence: "2"; context: Qt.ApplicationShortcut; enabled: !win.helpVisible && !win.quitConfirmVisible && !panel.popupOpen; onActivated: backend.selectedRow = 1 }
    Shortcut { sequence: "3"; context: Qt.ApplicationShortcut; enabled: !win.helpVisible && !win.quitConfirmVisible && !panel.popupOpen; onActivated: backend.selectedRow = 2 }
    Shortcut { sequence: "4"; context: Qt.ApplicationShortcut; enabled: !win.helpVisible && !win.quitConfirmVisible && !panel.popupOpen; onActivated: backend.selectedRow = 3 }
    Shortcut { sequence: "5"; context: Qt.ApplicationShortcut; enabled: !win.helpVisible && !win.quitConfirmVisible && !panel.popupOpen; onActivated: backend.selectedRow = 4 }
    Shortcut { sequence: "6"; context: Qt.ApplicationShortcut; enabled: !win.helpVisible && !win.quitConfirmVisible && !panel.popupOpen; onActivated: backend.selectedRow = 5 }
    Shortcut { sequence: "7"; context: Qt.ApplicationShortcut; enabled: !win.helpVisible && !win.quitConfirmVisible && !panel.popupOpen; onActivated: backend.selectedRow = 6 }
    Shortcut { sequence: "8"; context: Qt.ApplicationShortcut; enabled: !win.helpVisible && !win.quitConfirmVisible && !panel.popupOpen; onActivated: backend.selectedRow = 7 }
    Shortcut { sequence: "9"; context: Qt.ApplicationShortcut; enabled: !win.helpVisible && !win.quitConfirmVisible && !panel.popupOpen; onActivated: backend.selectedRow = 8 }

    // A display layout needs room. Hyprland tiles new windows by default, so
    // ask it to float and fit this window on the current monitor once mapped.
    Timer {
        interval: 350
        running: true
        onTriggered: {
            if (!win.screen)
                return
            const fitWidth = Math.min(1120, Math.round(win.screen.width * 0.94))
            const fitHeight = Math.min(840, Math.round(win.screen.height * 0.90))
            backend.pinWindow(fitWidth, fitHeight)
        }
    }

    onClosing: (close) => {
        if (!win.allowClose && (backend.dirty || backend.pending)) {
            close.accepted = false
            win.quitConfirmVisible = true
        }
    }

    Item {
        id: root
        anchors.fill: parent

        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 72

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 24
                    anchors.rightMargin: 20
                    spacing: 8

                    ColumnLayout {
                        spacing: 1
                        Text {
                            text: qsTr("Arrange")
                            color: "#f4f4f5"
                            font.pixelSize: 22
                            font.weight: Font.DemiBold
                        }
                        Text {
                            text: qsTr("Monitor layout")
                            color: "#85858d"
                            font.pixelSize: 11
                        }
                    }

                    Item { Layout.fillWidth: true }

                    AppButton {
                        text: qsTr("Undo")
                        kind: "quiet"
                        implicitHeight: 32
                        enabled: backend.canUndo
                        onClicked: backend.undo()
                    }

                    AppButton {
                        text: qsTr("Redo")
                        kind: "quiet"
                        implicitHeight: 32
                        enabled: backend.canRedo
                        onClicked: backend.redo()
                    }

                    AppButton {
                        text: qsTr("Auto arrange")
                        kind: "ghost"
                        implicitHeight: 32
                        enabled: !backend.pending && backend.enabledCount > 1
                        onClicked: backend.autoArrange()
                    }

                    AppButton {
                        text: qsTr("Reload")
                        kind: "quiet"
                        implicitHeight: 32
                        enabled: backend.ready && !backend.dirty && !backend.pending
                        onClicked: backend.refresh()
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Reload the live layout")
                        ToolTip.delay: 500
                    }

                    AppButton {
                        text: "?"
                        kind: "quiet"
                        implicitWidth: 34
                        implicitHeight: 32
                        leftPadding: 0
                        rightPadding: 0
                        onClicked: win.helpVisible = true
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Keyboard shortcuts")
                        ToolTip.delay: 500
                    }

                    AppButton {
                        text: "×"
                        kind: "quiet"
                        implicitWidth: 34
                        implicitHeight: 32
                        leftPadding: 0
                        rightPadding: 0
                        onClicked: win.requestQuit()
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Quit")
                        ToolTip.delay: 500
                    }
                }
            }

            Rectangle {
                id: errorBanner
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                Layout.topMargin: backend.error !== "" ? 2 : 0
                Layout.bottomMargin: backend.error !== "" ? 8 : 0
                Layout.preferredHeight: backend.error !== "" ? Math.max(44, errorLabel.implicitHeight + 24) : 0
                visible: backend.error !== ""
                color: "#241316"
                radius: Math.min(10, theme.radius)
                border.width: 1
                border.color: "#5c2b31"
                clip: true

                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 3
                    color: theme.danger
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 10
                    anchors.topMargin: 10
                    anchors.bottomMargin: 10
                    spacing: 10

                    Text {
                        id: errorLabel
                        Layout.fillWidth: true
                        text: backend.error
                        color: "#f0c2c5"
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                    }

                    AppButton {
                        text: qsTr("Dismiss")
                        kind: "quiet"
                        implicitHeight: 28
                        onClicked: backend.clearError()
                    }
                }
            }

            ArrangeCanvas {
                id: canvas
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                Layout.topMargin: 2
                Layout.bottomMargin: 12
                Layout.minimumHeight: 200
            }

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 78
                Layout.leftMargin: 20
                Layout.rightMargin: 20

                RowLayout {
                    anchors.fill: parent
                    spacing: 14

                    Text {
                        text: qsTr("Displays")
                        color: "#7f7f88"
                        font.pixelSize: 10
                        font.letterSpacing: 0.8
                        font.capitalization: Font.AllUppercase
                        Layout.alignment: Qt.AlignVCenter
                    }

                    ListView {
                        id: displayList
                        Layout.fillWidth: true
                        Layout.preferredHeight: 64
                        Layout.alignment: Qt.AlignVCenter
                        orientation: ListView.Horizontal
                        spacing: 10
                        clip: true
                        model: backend
                        boundsBehavior: Flickable.StopAtBounds
                        delegate: DisplayCard { width: 240; height: 64 }
                        ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
                    }
                }
            }

            SettingsPanel {
                id: panel
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                Layout.topMargin: 2
                Layout.preferredHeight: backend.selected.number !== undefined ? 200 : 64
            }

            Item {
                id: footer
                Layout.fillWidth: true
                Layout.preferredHeight: 62

                Rectangle {
                    anchors.top: parent.top
                    width: parent.width
                    height: 1
                    color: "#1f1f24"
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 24
                    anchors.rightMargin: 20
                    spacing: 12

                    Rectangle {
                        width: 6
                        height: 6
                        radius: 3
                        color: backend.pending || backend.dirty ? theme.accent
                             : backend.ready ? "#4ade80" : theme.danger
                    }

                    ColumnLayout {
                        spacing: 0

                        Text {
                            text: backend.pending ? qsTr("Testing the new layout")
                                : backend.dirty ? qsTr("Unsaved changes")
                                : !backend.ready ? qsTr("Hyprland is not available")
                                : qsTr("%n displays on", "", backend.enabledCount)
                            color: backend.pending || backend.dirty ? theme.accent : "#d6d6da"
                            font.pixelSize: 11
                        }

                        Text {
                            Layout.maximumWidth: 560
                            LayoutMirroring.enabled: false
                            text: qsTr("Saves to %1").arg(backend.configPathShort)
                            color: "#6f6f78"
                            font.pixelSize: 10
                            elide: Text.ElideMiddle
                        }
                    }

                    Item { Layout.fillWidth: true }

                    AppButton {
                        text: qsTr("Revert")
                        kind: "ghost"
                        enabled: backend.pending || backend.dirty
                        onClicked: backend.pending ? backend.revert() : backend.refresh()
                    }

                    AppButton {
                        text: qsTr("Apply")
                        kind: "primary"
                        enabled: backend.dirty && !backend.pending
                        onClicked: backend.apply()
                    }
                }
            }
        }

        Rectangle {
            objectName: "pending-card"
            visible: backend.pending
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 78
            width: 560
            height: 78
            z: 50
            color: "#17171b"
            radius: Math.min(12, theme.radius)
            border.width: 1
            border.color: theme.accent
            clip: true

            RowLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 10

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1

                    Text {
                        text: qsTr("Keep this display setup?")
                        color: "#f0f0f2"
                        font.pixelSize: 13
                        font.weight: Font.Medium
                    }
                    Text {
                        text: qsTr("Reverting in %1 s").arg(backend.secondsLeft)
                        color: "#85858d"
                        font.pixelSize: 10
                    }
                }

                AppButton {
                    text: qsTr("Revert")
                    kind: "ghost"
                    implicitHeight: 34
                    onClicked: backend.revert()
                }
                AppButton {
                    text: qsTr("Keep")
                    kind: "primary"
                    implicitHeight: 34
                    onClicked: backend.keep()
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 8
                height: 3
                width: (parent.width - 16) * Math.max(0, Math.min(1, backend.secondsLeft / 20.0))
                radius: 2
                color: theme.accent
                opacity: 0.7
            }
        }

        Rectangle {
            objectName: "toast"
            visible: win.toast !== ""
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 78
            width: toastLabel.width + 34
            height: 38
            z: 60
            color: "#1c1c21"
            radius: 19
            border.width: 1
            border.color: "#34343c"

            Text {
                id: toastLabel
                anchors.centerIn: parent
                text: win.toast
                color: "#e8e8eb"
                font.pixelSize: 11
            }
        }

        HelpOverlay {
            anchors.fill: parent
            visible: win.helpVisible
            onCloseRequested: win.helpVisible = false
        }

        Item {
            objectName: "quit-confirm"
            anchors.fill: parent
            visible: win.quitConfirmVisible
            z: 300

            Rectangle {
                anchors.fill: parent
                color: "#000000"
                opacity: 0.62
                MouseArea {
                    anchors.fill: parent
                    onClicked: win.quitConfirmVisible = false
                }
            }

            Rectangle {
                width: 430
                height: quitBody.implicitHeight + 48
                anchors.centerIn: parent
                color: "#141418"
                radius: Math.min(16, theme.radius)
                border.width: 1
                border.color: "#303038"

                MouseArea { anchors.fill: parent }

                Column {
                    id: quitBody
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 24
                    spacing: 10

                    Text {
                        text: qsTr("Discard changes?")
                        color: "#f2f2f3"
                        font.pixelSize: 18
                        font.weight: Font.DemiBold
                    }

                    Text {
                        width: parent.width
                        text: backend.pending ? qsTr("The layout being tested will be reverted.")
                                              : qsTr("Your changes haven't been applied.")
                        color: "#a9a9b1"
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }

                    RowLayout {
                        width: parent.width
                        spacing: 10
                        Item { Layout.fillWidth: true }
                        AppButton {
                            text: qsTr("Keep editing")
                            kind: "ghost"
                            onClicked: win.quitConfirmVisible = false
                        }
                        AppButton {
                            text: qsTr("Discard and quit")
                            kind: "danger"
                            onClicked: win.confirmQuit()
                        }
                    }
                }
            }
        }
    }

    Timer {
        id: toastTimer
        interval: 2400
        onTriggered: win.toast = ""
    }

    Connections {
        target: backend
        function onSaved() {
            win.toast = qsTr("Layout saved")
            toastTimer.restart()
        }
    }
}
