import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: panel

    property int tab: 0
    property bool narrow: width < 973

    property var rotationOptions: [
        { label: qsTr("Standard"), value: 0 },
        { label: qsTr("90°"), value: 1 },
        { label: qsTr("180°"), value: 2 },
        { label: qsTr("270°"), value: 3 },
        { label: qsTr("Flipped"), value: 4 },
        { label: qsTr("Flipped 90°"), value: 5 },
        { label: qsTr("Flipped 180°"), value: 6 },
        { label: qsTr("Flipped 270°"), value: 7 }
    ]

    property var colorPresets: [
        { value: "auto", label: qsTr("Auto") },
        { value: "srgb", label: qsTr("sRGB") },
        { value: "dcip3", label: qsTr("Display P3") },
        { value: "dp3", label: qsTr("Apple P3") },
        { value: "adobe", label: qsTr("Adobe RGB") },
        { value: "wide", label: qsTr("Wide gamut") },
        { value: "edid", label: qsTr("EDID") },
        { value: "hdr", label: qsTr("HDR (PQ)") },
        { value: "hdredid", label: qsTr("HDR + EDID") }
    ]

    property bool popupOpen: resolutionField.popupOpen || refreshField.popupOpen
                             || scaleField.popupOpen || rotationField.popupOpen
                             || mirrorField.popupOpen || colorField.popupOpen
    property bool comboFocused: resolutionField.comboFocused || refreshField.comboFocused
                                || scaleField.comboFocused || rotationField.comboFocused
                                || mirrorField.comboFocused || colorField.comboFocused

    function rotationIndex(value) {
        for (let i = 0; i < rotationOptions.length; ++i)
            if (rotationOptions[i].value === value)
                return i
        return 0
    }

    function colorPresetIndex(value) {
        for (let i = 0; i < colorPresets.length; ++i)
            if (colorPresets[i].value === value)
                return i
        return 0
    }

    color: "#121215"
    radius: Math.min(14, theme.radius)
    border.width: 1
    border.color: "#25252a"

    GridLayout {
        anchors.fill: parent
        anchors.margins: panel.narrow ? 12 : 18
        columns: panel.narrow ? 1 : 3
        columnSpacing: panel.narrow ? 0 : 22
        rowSpacing: panel.narrow ? 8 : 0
        visible: backend.selected.number !== undefined

        ColumnLayout {
            Layout.fillWidth: panel.narrow
            Layout.preferredWidth: panel.narrow ? panel.width - 24 : 296
            Layout.fillHeight: !panel.narrow
            spacing: panel.narrow ? 5 : 7

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Rectangle {
                    width: 32
                    height: 32
                    radius: 16
                    color: theme.accent
                    Text {
                        anchors.centerIn: parent
                        text: backend.selected.number
                        color: theme.accentForeground
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Display %1").arg(backend.selected.number)
                        color: "#f2f2f3"
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        text: backend.selected.label + " · " + backend.selected.name
                        color: "#8a8a92"
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }
                }

                Rectangle {
                    visible: backend.selected.isMain
                    implicitWidth: 46
                    implicitHeight: 19
                    radius: 4
                    color: "#1e1e23"
                    border.width: 1
                    border.color: "#33333b"
                    Text {
                        anchors.centerIn: parent
                        text: qsTr("Main")
                        color: theme.accent
                        font.pixelSize: 9
                        font.letterSpacing: 0.8
                        font.capitalization: Font.AllUppercase
                    }
                }

                Rectangle {
                    visible: backend.selected.hdr
                    implicitWidth: 38
                    implicitHeight: 19
                    radius: 4
                    color: theme.accent
                    Text {
                        anchors.centerIn: parent
                        text: "HDR"
                        color: theme.accentForeground
                        font.pixelSize: 8
                        font.letterSpacing: 0.8
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                text: backend.selected.modeText + " · " + backend.selected.scaleText
                color: "#bebec5"
                font.pixelSize: 12
                elide: Text.ElideRight
            }

            Text {
                Layout.fillWidth: true
                visible: backend.selected.diagonal > 0 && !panel.narrow
                text: qsTr("%1″ display · %2 PPI")
                          .arg(backend.selected.diagonal.toLocaleString(Qt.locale(), 'f', 1))
                          .arg(backend.selected.ppi)
                color: "#73737c"
                font.pixelSize: 10
            }

            Text {
                Layout.fillWidth: true
                visible: backend.selected.mirror !== "" && !panel.narrow
                text: qsTr("Mirroring display %1. Position follows that screen.")
                          .arg(backend.selected.mirrorNumber)
                color: theme.accent
                font.pixelSize: 10
                wrapMode: Text.WordWrap
            }

            Text {
                Layout.fillWidth: true
                visible: backend.selected.mirroredBy > 0 && !panel.narrow
                text: qsTr("%n display mirrors this screen", "", backend.selected.mirroredBy)
                color: theme.accent
                font.pixelSize: 10
                wrapMode: Text.WordWrap
            }

            Item {
                Layout.fillHeight: !panel.narrow
                visible: !panel.narrow
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 9

                ToggleSwitch {
                    checked: backend.selected.enabled
                    onToggled: {
                        if (backend.selected.enabled && !backend.selected.canDisable)
                            return
                        backend.setEnabled(backend.selected.row, !backend.selected.enabled)
                    }
                }
                Text {
                    text: qsTr("Enabled")
                    color: "#bebec5"
                    font.pixelSize: 12
                }

                Item { Layout.fillWidth: true }

                AppButton {
                    text: qsTr("Reset SDR")
                    kind: "quiet"
                    implicitHeight: 30
                    visible: backend.selected.hdr
                    onClicked: backend.resetToSdr(backend.selected.row)
                }

                AppButton {
                    text: qsTr("Make main")
                    kind: "quiet"
                    implicitHeight: 30
                    enabled: backend.selected.enabled && backend.selected.mirror === ""
                             && !backend.selected.isMain
                    onClicked: backend.makeMain(backend.selected.row)
                }
            }

            Text {
                Layout.fillWidth: true
                visible: !backend.selected.canDisable && !panel.narrow
                text: qsTr("At least one display must stay on.")
                color: "#7d7d86"
                font.pixelSize: 10
            }
        }

        Rectangle {
            visible: !panel.narrow
            Layout.fillHeight: true
            Layout.preferredWidth: 1
            color: "#25252a"
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: !panel.narrow
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                spacing: 2

                Item {
                    objectName: "tab-display"
                    implicitWidth: 76
                    implicitHeight: 26

                    Text {
                        anchors.centerIn: parent
                        text: qsTr("Display")
                        color: panel.tab === 0 ? "#f2f2f3" : "#7f7f88"
                        font.pixelSize: 11
                        font.weight: panel.tab === 0 ? Font.Medium : Font.Normal
                    }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 2
                        radius: 1
                        color: theme.accent
                        visible: panel.tab === 0
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: panel.tab = 0
                    }
                }

                Item {
                    objectName: "tab-color"
                    implicitWidth: 96
                    implicitHeight: 26

                    Text {
                        anchors.centerIn: parent
                        text: qsTr("Color & HDR")
                        color: panel.tab === 1 ? "#f2f2f3" : "#7f7f88"
                        font.pixelSize: 11
                        font.weight: panel.tab === 1 ? Font.Medium : Font.Normal
                    }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 2
                        radius: 1
                        color: theme.accent
                        visible: panel.tab === 1
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: panel.tab = 1
                    }
                }

                Item { Layout.fillWidth: true }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: !panel.narrow
                currentIndex: panel.tab

                GridLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    columns: 3
                    columnSpacing: 14
                    rowSpacing: 12

                    SettingCombo {
                        id: resolutionField
                        Layout.preferredWidth: panel.narrow ? 180 : 210
                        name: "resolution"
                        label: qsTr("Resolution")
                        model: backend.selected.resolutions
                        currentIndex: backend.selected.resolutionIndex
                        enabled: backend.selected.enabled
                        onActivated: (index) => {
                            const list = backend.selected.resolutions
                            if (list && index >= 0 && index < list.length)
                                backend.setResolution(backend.selected.row, list[index].width, list[index].height)
                        }
                    }

                    SettingCombo {
                        id: refreshField
                        Layout.preferredWidth: panel.narrow ? 120 : 138
                        name: "refresh"
                        label: qsTr("Refresh rate")
                        model: backend.selected.refreshes
                        currentIndex: backend.selected.refreshIndex
                        enabled: backend.selected.enabled && backend.selected.refreshes.length > 0
                        onActivated: (index) => {
                            const list = backend.selected.refreshes
                            if (list && index >= 0 && index < list.length)
                                backend.setRefreshRate(backend.selected.row, list[index].rate)
                        }
                    }

                    SettingCombo {
                        id: scaleField
                        Layout.preferredWidth: panel.narrow ? 112 : 128
                        name: "scale"
                        label: qsTr("Scale")
                        model: backend.selected.scaleOptions
                        currentIndex: backend.selected.scaleIndex
                        enabled: backend.selected.enabled
                        onActivated: (index) => {
                            const list = backend.selected.scaleOptions
                            if (list && index >= 0 && index < list.length)
                                backend.setScale(backend.selected.row, list[index].value)
                        }
                    }

                    SettingCombo {
                        id: rotationField
                        Layout.preferredWidth: panel.narrow ? 112 : 132
                        name: "rotation"
                        label: qsTr("Rotation")
                        model: panel.rotationOptions
                        currentIndex: panel.rotationIndex(backend.selected.transform)
                        enabled: backend.selected.enabled
                        onActivated: (index) => {
                            if (index >= 0 && index < panel.rotationOptions.length)
                                backend.setTransform(backend.selected.row, panel.rotationOptions[index].value)
                        }
                    }

                    SettingCombo {
                        id: mirrorField
                        Layout.preferredWidth: panel.narrow ? 196 : 230
                        name: "mirror"
                        label: qsTr("Mirror")
                        model: backend.selected.mirrorOptions
                        currentIndex: backend.selected.mirrorIndex
                        enabled: backend.selected.enabled
                        onActivated: (index) => {
                            const list = backend.selected.mirrorOptions
                            if (list && index >= 0 && index < list.length)
                                backend.setMirror(backend.selected.row, list[index].name)
                        }
                    }

                    RowLayout {
                        Layout.preferredWidth: panel.narrow ? 112 : 128
                        Layout.preferredHeight: 38
                        Layout.alignment: Qt.AlignBottom
                        visible: backend.selected.vrrCapable
                        spacing: 8

                        ToggleSwitch {
                            checked: backend.selected.vrr
                            onToggled: backend.setVrr(backend.selected.row, !backend.selected.vrr)
                        }
                        Text {
                            text: qsTr("VRR")
                            color: "#bebec5"
                            font.pixelSize: 12
                        }
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    columns: 3
                    columnSpacing: 14
                    rowSpacing: 12

                    Column {
                        Layout.preferredWidth: panel.narrow ? 112 : 128
                        spacing: 6

                        Text {
                            text: qsTr("HDR")
                            color: "#83838b"
                            font.pixelSize: 10
                            font.letterSpacing: 0.8
                            font.capitalization: Font.AllUppercase
                        }

                        Row {
                            spacing: 8

                            ToggleSwitch {
                                objectName: "hdr-toggle"
                                checked: backend.selected.hdr
                                onToggled: backend.setHdr(backend.selected.row, !backend.selected.hdr)
                            }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: backend.selected.hdr ? qsTr("On") : qsTr("Off")
                                color: "#bebec5"
                                font.pixelSize: 11
                            }
                        }
                    }

                    SettingCombo {
                        id: colorField
                        Layout.preferredWidth: panel.narrow ? 180 : 200
                        name: "color"
                        label: qsTr("Color preset")
                        model: panel.colorPresets
                        currentIndex: panel.colorPresetIndex(backend.selected.colorPreset)
                        enabled: backend.selected.enabled
                        onActivated: (index) => {
                            if (index >= 0 && index < panel.colorPresets.length)
                                backend.setColorPreset(backend.selected.row, panel.colorPresets[index].value)
                        }
                    }

                    Column {
                        Layout.preferredWidth: panel.narrow ? 112 : 128
                        spacing: 6

                        Text {
                            text: qsTr("10-bit color")
                            color: "#83838b"
                            font.pixelSize: 10
                            font.letterSpacing: 0.8
                            font.capitalization: Font.AllUppercase
                        }

                        Row {
                            spacing: 8

                            ToggleSwitch {
                                objectName: "tenbit-toggle"
                                checked: backend.selected.tenBit
                                onToggled: backend.setTenBit(backend.selected.row, !backend.selected.tenBit)
                            }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: backend.selected.tenBit ? qsTr("On") : qsTr("Off")
                                color: "#bebec5"
                                font.pixelSize: 11
                            }
                        }
                    }

                    SettingSlider {
                        Layout.preferredWidth: panel.narrow ? 145 : 160
                        label: qsTr("SDR brightness")
                        from: 0.5
                        to: 2.0
                        stepSize: 0.05
                        value: backend.selected.sdrBrightness
                        enabled: backend.selected.hdr
                        onMoved: (value) => backend.setSdrBrightness(backend.selected.row, value)
                    }

                    SettingSlider {
                        Layout.preferredWidth: panel.narrow ? 145 : 160
                        label: qsTr("SDR saturation")
                        from: 0.5
                        to: 1.5
                        stepSize: 0.01
                        value: backend.selected.sdrSaturation
                        enabled: backend.selected.hdr
                        onMoved: (value) => backend.setSdrSaturation(backend.selected.row, value)
                    }

                    Text {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignBottom
                        text: {
                            if (backend.selected.colorPreset === "hdredid")
                                return qsTr("HDR + EDID can shift colors; use HDR (PQ)")
                            if (!backend.selected.hdrCapable)
                                return qsTr("HDR not reported")
                            if (backend.selected.hdr && !backend.selected.tenBit)
                                return qsTr("10-bit is recommended with HDR")
                            if (backend.selected.hdr)
                                return qsTr("HDR output is on")
                            return qsTr("HDR output ready")
                        }
                        color: backend.selected.hdr ? theme.accent : "#7f7f88"
                        font.pixelSize: 9
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }

    Text {
        anchors.centerIn: parent
        visible: backend.selected.number === undefined
        text: backend.ready ? qsTr("No displays found.") : qsTr("Hyprland is not available")
        color: "#85858d"
        font.pixelSize: 13
    }
}
