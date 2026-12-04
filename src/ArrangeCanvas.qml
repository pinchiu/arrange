import QtQuick
import QtQuick.Controls

Rectangle {
    id: canvas

    property var world: ({ x: 0, y: 0, w: 1920, h: 1080 })
    property real pxPerUnit: 0.3
    property real offX: 0
    property real offY: 0
    property int dragRow: -1
    property var vGuides: []
    property var hGuides: []
    property bool overlap: false
    property point pressPoint
    property int dragStartX: 0
    property int dragStartY: 0

    color: "#0d0d0f"
    radius: Math.min(16, theme.radius)
    border.width: 1
    border.color: "#222227"
    clip: true

    function screenX(worldX) {
        return offX + worldX * pxPerUnit
    }

    function screenY(worldY) {
        return offY + worldY * pxPerUnit
    }

    function checkOverlap(screens) {
        for (let i = 0; i < screens.length; ++i) {
            for (let j = i + 1; j < screens.length; ++j) {
                const a = screens[i]
                const b = screens[j]
                if (a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y)
                    return true
            }
        }
        return false
    }

    function refit() {
        if (width < 40 || height < 40)
            return

        const screens = backend.layout
        if (!screens || screens.length === 0) {
            world = ({ x: 0, y: 0, w: 1920, h: 1080 })
            pxPerUnit = Math.min((width - 52) / 1920, (height - 52) / 1080)
            offX = (width - 1920 * pxPerUnit) / 2
            offY = (height - 1080 * pxPerUnit) / 2
            overlap = false
            return
        }

        let minX = 0
        let minY = 0
        let maxX = 0
        let maxY = 0
        for (const screen of screens) {
            minX = Math.min(minX, screen.x)
            minY = Math.min(minY, screen.y)
            maxX = Math.max(maxX, screen.x + screen.w)
            maxY = Math.max(maxY, screen.y + screen.h)
        }

        world = ({ x: minX, y: minY, w: Math.max(1, maxX - minX), h: Math.max(1, maxY - minY) })
        const pad = 26
        pxPerUnit = Math.min((width - 2 * pad) / world.w, (height - 2 * pad) / world.h)
        pxPerUnit = Math.max(0.01, Math.min(0.8, pxPerUnit))
        offX = (width - world.w * pxPerUnit) / 2 - world.x * pxPerUnit
        offY = (height - world.h * pxPerUnit) / 2 - world.y * pxPerUnit
        overlap = checkOverlap(screens)
    }

    function snap(row, x, y, w, h, threshold) {
        const others = backend.layout.filter(screen => screen.row !== row)
        const xCandidates = [0]
        const yCandidates = [0]
        for (const screen of others) {
            xCandidates.push(screen.x, screen.x + screen.w, screen.x - w, screen.x + screen.w - w)
            yCandidates.push(screen.y, screen.y + screen.h, screen.y - h, screen.y + screen.h - h)
        }

        let bestX = null
        let bestY = null
        let bestDX = threshold
        let bestDY = threshold
        for (const candidate of xCandidates) {
            const distance = Math.abs(x - candidate)
            if (distance <= bestDX) {
                bestDX = distance
                bestX = candidate
            }
        }
        for (const candidate of yCandidates) {
            const distance = Math.abs(y - candidate)
            if (distance <= bestDY) {
                bestDY = distance
                bestY = candidate
            }
        }

        return {
            x: bestX === null ? x : bestX,
            y: bestY === null ? y : bestY,
            vg: bestX === null ? [] : [bestX, bestX + w],
            hg: bestY === null ? [] : [bestY, bestY + h]
        }
    }

    function finishDrag() {
        if (dragRow < 0)
            return
        backend.endDrag()
        dragRow = -1
        vGuides = []
        hGuides = []
        refit()
    }

    onWidthChanged: refit()
    onHeightChanged: refit()

    Connections {
        target: backend
        function onLayoutChanged() {
            if (backend.dragging)
                canvas.overlap = canvas.checkOverlap(backend.layout)
            else
                canvas.refit()
        }
    }

    Component.onCompleted: refit()

    Canvas {
        id: grid
        anchors.fill: parent
        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.fillStyle = "#202025"
            const step = 22
            for (let x = 12; x < width; x += step) {
                for (let y = 12; y < height; y += step) {
                    ctx.beginPath()
                    ctx.arc(x, y, 0.8, 0, Math.PI * 2)
                    ctx.fill()
                }
            }
        }
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
    }

    Repeater {
        model: backend

        delegate: Item {
            id: screenItem
            objectName: "screen-" + model.name

            visible: model.enabled && model.mirror === ""
            x: canvas.screenX(model.x)
            y: canvas.screenY(model.y)
            width: Math.max(48, model.logicalWidth * canvas.pxPerUnit)
            height: Math.max(36, model.logicalHeight * canvas.pxPerUnit)
            z: canvas.dragRow === index ? 5 : (index === backend.selectedRow ? 3 : 1)

            readonly property real badgeSize: Math.max(22, Math.min(40, Math.min(width, height) * 0.24))
            readonly property bool selected: index === backend.selectedRow
            readonly property bool mirrorSource: backend.selected.mirror === model.name

            Rectangle {
                anchors.fill: parent
                anchors.margins: -5
                radius: Math.min(14, theme.radius + 4)
                color: theme.accent
                opacity: screenItem.selected ? 0.10 : 0
                Behavior on opacity { NumberAnimation { duration: 120 } }
            }

            Rectangle {
                anchors.fill: parent
                anchors.margins: -4
                radius: Math.min(13, theme.radius + 3)
                color: "transparent"
                border.width: 1
                border.color: theme.accent
                opacity: 0.35
                visible: screenItem.mirrorSource
            }

            Rectangle {
                id: body
                anchors.fill: parent
                radius: Math.min(10, theme.radius)
                color: dragArea.containsMouse || canvas.dragRow === index ? "#19191d" : "#141417"
                border.width: screenItem.selected ? 2 : 1
                border.color: screenItem.selected ? theme.accent
                              : dragArea.containsMouse ? "#3f3f47" : "#2a2a30"

                Rectangle {
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 3
                    radius: 2
                    color: theme.accent
                    opacity: screenItem.selected ? 0.95 : 0.22
                }
            }

            Column {
                anchors.centerIn: parent
                spacing: Math.max(2, Math.min(6, screenItem.height * 0.02))

                Rectangle {
                    width: screenItem.badgeSize
                    height: screenItem.badgeSize
                    anchors.horizontalCenter: parent.horizontalCenter
                    radius: width / 2
                    color: screenItem.selected ? theme.accent : "#232328"
                    border.width: screenItem.selected ? 0 : 1
                    border.color: "#3a3a42"
                    Text {
                        anchors.centerIn: parent
                        text: model.number
                        color: screenItem.selected ? theme.accentForeground : "#b9b9c0"
                        font.pixelSize: Math.max(10, screenItem.badgeSize * 0.38)
                        font.weight: Font.DemiBold
                    }
                }

                Text {
                    width: screenItem.width - 16
                    visible: screenItem.height > 86
                    text: model.label
                    color: "#dedee3"
                    font.pixelSize: Math.max(9, Math.min(13, screenItem.width / 24))
                    font.weight: Font.Medium
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                }

                Text {
                    width: screenItem.width - 16
                    visible: screenItem.height > 122 && screenItem.width > 140
                    text: model.modeText
                    color: "#85858d"
                    font.pixelSize: 10
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                }
            }

            Rectangle {
                anchors.top: body.top
                anchors.right: body.right
                anchors.margins: 8
                width: 30
                height: 18
                radius: 9
                visible: model.mirrorCount > 0
                color: "#26262c"
                border.width: 1
                border.color: "#3a3a42"
                Text {
                    anchors.centerIn: parent
                    text: "+" + model.mirrorCount
                    color: theme.accent
                    font.pixelSize: 9
                    font.weight: Font.DemiBold
                }
            }

            MouseArea {
                id: dragArea
                anchors.fill: parent
                hoverEnabled: true
                preventStealing: true
                cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor

                onPressed: (mouse) => {
                    backend.selectedRow = index
                    canvas.dragRow = index
                    canvas.dragStartX = model.x
                    canvas.dragStartY = model.y
                    canvas.pressPoint = mapToItem(canvas, mouse.x, mouse.y)
                    canvas.vGuides = []
                    canvas.hGuides = []
                    backend.beginDrag(index)
                }

                onPositionChanged: (mouse) => {
                    if (!pressed || canvas.dragRow !== index)
                        return
                    const point = mapToItem(canvas, mouse.x, mouse.y)
                    const dx = (point.x - canvas.pressPoint.x) / canvas.pxPerUnit
                    const dy = (point.y - canvas.pressPoint.y) / canvas.pxPerUnit
                    const threshold = 10 / canvas.pxPerUnit
                    const result = canvas.snap(index, Math.round(canvas.dragStartX + dx),
                                               Math.round(canvas.dragStartY + dy),
                                               model.logicalWidth, model.logicalHeight, threshold)
                    backend.dragTo(index, result.x, result.y)
                    canvas.vGuides = result.vg
                    canvas.hGuides = result.hg
                }

                onReleased: canvas.finishDrag()
                onCanceled: canvas.finishDrag()
            }
        }
    }

    Repeater {
        model: canvas.vGuides
        delegate: Rectangle {
            x: canvas.screenX(modelData)
            y: 0
            width: 1
            height: canvas.height
            color: theme.accent
            opacity: 0.35
            visible: canvas.dragRow >= 0
            z: 4
        }
    }

    Repeater {
        model: canvas.hGuides
        delegate: Rectangle {
            x: 0
            y: canvas.screenY(modelData)
            width: canvas.width
            height: 1
            color: theme.accent
            opacity: 0.35
            visible: canvas.dragRow >= 0
            z: 4
        }
    }

    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: 12
        visible: canvas.overlap
        width: overlapLabel.width + 22
        height: 25
        radius: 6
        color: "#2a2213"
        border.width: 1
        border.color: "#6a5421"
        z: 10

        Text {
            id: overlapLabel
            anchors.centerIn: parent
            text: qsTr("Displays overlap")
            color: "#e8c97a"
            font.pixelSize: 10
        }
    }

    Column {
        anchors.centerIn: parent
        visible: backend.layout.length === 0
        spacing: 6

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: backend.ready ? qsTr("No displays enabled") : qsTr("Hyprland is not available")
            color: "#b9b9c0"
            font.pixelSize: 14
            font.weight: Font.Medium
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: backend.ready
            text: qsTr("Turn one on below.")
            color: "#77777f"
            font.pixelSize: 11
        }
    }
}
