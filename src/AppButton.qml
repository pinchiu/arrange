import QtQuick
import QtQuick.Controls

Button {
    id: control
    property string kind: "ghost"

    hoverEnabled: true
    implicitHeight: 36
    leftPadding: 16
    rightPadding: 16
    font.pixelSize: 13
    font.weight: Font.Medium
    Accessible.name: text

    contentItem: Text {
        text: control.text
        font: control.font
        color: {
            if (!control.enabled)
                return "#64646c"
            if (control.kind === "primary")
                return theme.accentForeground
            if (control.kind === "danger")
                return theme.danger
            if (control.kind === "quiet")
                return control.hovered ? "#f2f2f4" : "#9a9aa2"
            return control.hovered ? "#ffffff" : "#e8e8eb"
        }
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Math.min(8, theme.radius)
        color: {
            if (!control.enabled)
                return control.kind === "primary" ? "#242429" : "transparent"
            if (control.kind === "primary")
                return control.pressed ? Qt.darker(theme.accent, 1.12)
                                       : control.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
            if (control.kind === "danger")
                return control.hovered ? "#2a1316" : "transparent"
            if (control.kind === "quiet")
                return control.hovered ? "#1a1a1e" : "transparent"
            return control.hovered ? "#1b1b20" : "#141417"
        }
        border.width: control.kind === "ghost" || (control.kind === "primary" && !control.enabled) ? 1 : 0
        border.color: !control.enabled ? "#2a2a30"
                      : control.hovered ? "#3a3a43" : "#2a2a30"
    }
}
