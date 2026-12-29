import QtQuick

// Primitive dropdown: a pill that expands an inline list (no Popup, no Controls).
// Emits activated(index) when a row is chosen.
Item {
    id: combo
    property var model: []
    property int currentIndex: 0
    property var itemIcons: []
    property string iconName: ""
    property bool open: false
    // Window-level overlay (Main.qml comboOverlay). While open, the list is
    // reparented there so its rows sit above the HUD and every other panel.
    readonly property Item overlay: ComboState.overlay
    property point listPos: Qt.point(0, 0)
    readonly property string currentText: (model && currentIndex >= 0 && currentIndex < model.length) ? String(model[currentIndex]) : ""

    signal activated(int index)

    implicitWidth: 120
    implicitHeight: 26
    opacity: enabled ? 1 : 0.35
    z: open ? 50 : 0

    // Room on each side of the head, used to flip the list upward near the
    // window's bottom edge and to cap its height.
    readonly property real spaceBelow: overlay ? overlay.height - listPos.y - 4 : 0
    readonly property real spaceAbove: overlay ? listPos.y - height - 8 : 0
    readonly property bool openUp: rows.implicitHeight + 8 > spaceBelow && spaceAbove > spaceBelow

    function placeList() {
        if (!overlay) return
        const p = combo.mapToItem(overlay, 0, combo.height + 4)
        combo.listPos = Qt.point(p.x, p.y)
    }

    onOpenChanged: {
        if (open) {
            if (overlay) {
                if (ComboState.activeCombo && ComboState.activeCombo !== combo)
                    ComboState.activeCombo.open = false
                ComboState.activeCombo = combo
            }
            placeList()
        } else if (ComboState.activeCombo === combo) {
            ComboState.activeCombo = null
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusControl
        color: head.containsMouse || combo.open ? Theme.surfaceHover : Theme.surfaceAlt
        border.color: combo.open ? Theme.accent : Theme.border
        border.width: 1
        Behavior on color { ColorAnimation { duration: Theme.fastMs } }
    }

    Row {
        anchors.left: parent.left
        anchors.leftMargin: 9
        anchors.verticalCenter: parent.verticalCenter
        spacing: 6
        StudioIcon {
            visible: combo.iconName.length > 0
            anchors.verticalCenter: parent.verticalCenter
            name: combo.iconName
            size: 13
            color: Theme.textMuted
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            width: combo.width - 30 - (combo.iconName.length > 0 ? 19 : 0)
            text: combo.currentText.toUpperCase()
            color: Theme.text
            elide: Text.ElideRight
            font.family: Theme.fontMono
            font.pixelSize: Theme.sizeMicro
            font.letterSpacing: 0.8
        }
    }

    Text {
        anchors.right: parent.right
        anchors.rightMargin: 9
        anchors.verticalCenter: parent.verticalCenter
        text: combo.open ? "\u25B4" : "\u25BE"
        color: Theme.textMuted
        font.pixelSize: Math.round(9 * Theme.fontScale)
    }

    MouseArea {
        id: head
        anchors.fill: parent
        hoverEnabled: true
        enabled: combo.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: combo.open = !combo.open
    }

    // Inline list: drops below the head. Reparented to the overlay while open.
    Rectangle {
        id: list
        parent: combo.open && combo.overlay ? combo.overlay : combo
        visible: combo.open
        x: combo.open && combo.overlay ? combo.listPos.x : 0
        y: !(combo.open && combo.overlay) ? combo.height + 4
           : combo.openUp ? combo.listPos.y - combo.height - 8 - height : combo.listPos.y
        width: Math.max(combo.width, 160)
        height: combo.overlay
                ? Math.min(rows.implicitHeight + 8, Math.max(combo.spaceBelow, combo.spaceAbove))
                : rows.implicitHeight + 8
        radius: Theme.radiusControl
        color: Theme.surface
        border.color: Theme.borderStrong
        border.width: 1

        // Swallows presses on the list body so they do not close it.
        MouseArea {
            anchors.fill: parent
        }

        Flickable {
            anchors.fill: parent
            anchors.margins: 4
            clip: true
            contentHeight: rows.implicitHeight
            boundsBehavior: Flickable.StopAtBounds

        Column {
            id: rows
            width: list.width - 8
            Repeater {
                model: combo.model
                delegate: Rectangle {
                    required property int index
                    required property var modelData
                    width: rows.width
                    // Grows with the text size so larger fonts are not clipped.
                    height: Math.max(26, Math.round(Theme.sizeMicro * 2.2))
                    radius: Theme.radiusSmall
                    color: index === combo.currentIndex ? Theme.accentSoft
                           : (rowArea.containsMouse ? Theme.surfaceHover : "transparent")
                    StudioIcon {
                        visible: index < combo.itemIcons.length && combo.itemIcons[index].length > 0
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        name: visible ? combo.itemIcons[index] : ""
                        size: 13
                        color: index === combo.currentIndex ? Theme.accentText : Theme.textMuted
                    }
                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 8 + (index < combo.itemIcons.length && combo.itemIcons[index].length > 0 ? 19 : 0)
                        anchors.verticalCenter: parent.verticalCenter
                        text: String(modelData).toUpperCase()
                        color: index === combo.currentIndex ? Theme.accentText : Theme.text
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.sizeMicro
                        font.letterSpacing: 0.8
                    }
                    MouseArea {
                        id: rowArea
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: {
                            combo.open = false
                            combo.activated(index)
                        }
                    }
                }
            }
        }
        }
    }
}
