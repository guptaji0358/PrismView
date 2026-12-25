import QtQuick
import QtQuick.Controls

ComboBox {
    id: combo
    implicitHeight: 28
    font.family: Theme.fontFamily
    font.pixelSize: Theme.sizeBody
    hoverEnabled: true
    // Optional leading icon name (see StudioIcon.qml)
    property string iconName: ""
    // Optional per-item icon names, index-aligned with `model`. Empty entries
    // (or a short array) mean "no icon" for that row.
    property var itemIcons: []

    function itemIconAt(i) {
        return (itemIcons && i >= 0 && itemIcons.length > i && itemIcons[i]) ? itemIcons[i] : ""
    }

    // Closed button shows the selected item's icon, falling back to iconName.
    readonly property string closedIconName: itemIconAt(currentIndex) || iconName

    StudioIcon {
        x: 9
        z: 2
        anchors.verticalCenter: parent.verticalCenter
        visible: combo.closedIconName.length > 0
        name: combo.closedIconName
        size: 14
        color: combo.enabled ? (combo.hovered ? Theme.text : Theme.textMuted) : Theme.textDim
    }

    indicator: Canvas {
        id: arrowCanvas
        x: combo.width - width - 8
        y: combo.topPadding + (combo.availableHeight - height) / 2
        width: 10
        height: 6
        contextType: "2d"

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.strokeStyle = combo.enabled ? (combo.hovered ? Theme.text : Theme.textMuted) : Theme.textDim
            ctx.lineWidth = 1.5
            ctx.lineCap = "round"
            ctx.lineJoin = "round"
            ctx.beginPath()
            ctx.moveTo(1.5, 1.5)
            ctx.lineTo(5, 4.8)
            ctx.lineTo(8.5, 1.5)
            ctx.stroke()
        }

        Connections {
            target: combo
            function onHoveredChanged() { arrowCanvas.requestPaint() }
            function onEnabledChanged() { arrowCanvas.requestPaint() }
        }
        Connections {
            target: Theme
            function onActiveThemeIdChanged() { arrowCanvas.requestPaint() }
        }
    }

    contentItem: Text {
        leftPadding: combo.closedIconName.length > 0 ? 29 : 10
        rightPadding: 24
        text: combo.displayText
        font: combo.font
        color: combo.enabled ? Theme.text : Theme.textDim
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Theme.radiusControl
        color: combo.down ? Theme.surfacePressed : (combo.hovered && combo.enabled ? Theme.surfaceHover : Theme.surfaceAlt)
        border.color: (combo.popup.visible || (combo.hovered && combo.enabled)) ? Theme.borderStrong : Theme.border
        border.width: 1

        Behavior on color { ColorAnimation { duration: Theme.fastMs } }
        Behavior on border.color { ColorAnimation { duration: Theme.fastMs } }
    }

    popup: Popup {
        y: combo.height + 6
        // Wide enough for icon + label + trailing check without clipping
        width: Math.max(combo.width, 148)
        implicitHeight: contentItem.implicitHeight + 10
        padding: 5

        enter: Transition {
            ParallelAnimation {
                NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fastMs }
                NumberAnimation { property: "scale"; from: 0.96; to: 1; duration: Theme.fastMs; easing.type: Easing.OutCubic }
            }
        }
        exit: Transition {
            NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 90 }
        }

        background: Rectangle {
            radius: Theme.radiusPanel - 2
            color: Theme.surface
            border.color: Theme.borderStrong
            border.width: 1
        }

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: combo.popup.visible ? combo.delegateModel : null
            currentIndex: combo.highlightedIndex
            ScrollIndicator.vertical: ScrollIndicator {}
        }
    }

    delegate: ItemDelegate {
        id: entry
        width: ListView.view ? ListView.view.width : combo.width - 10
        height: 28
        highlighted: combo.highlightedIndex === index

        readonly property string entryIcon: combo.itemIconAt(index)
        readonly property bool emphasised: highlighted || hovered

        contentItem: Text {
            leftPadding: entry.entryIcon.length > 0 ? 28 : 6
            rightPadding: 24
            text: modelData
            color: entry.emphasised ? Theme.textOnAccent : Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.sizeBody
            font.weight: (combo.currentIndex === index) ? Font.DemiBold : Font.Normal
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        StudioIcon {
            z: 2
            x: 6
            anchors.verticalCenter: parent.verticalCenter
            visible: entry.entryIcon.length > 0
            name: entry.entryIcon
            size: 13
            color: entry.emphasised ? Theme.textOnAccent
                 : (combo.currentIndex === index ? Theme.accentText : Theme.textMuted)
        }

        StudioIcon {
            z: 2
            anchors.right: parent.right
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            visible: combo.currentIndex === index
            name: "check"
            size: 12
            color: entry.emphasised ? Theme.textOnAccent : Theme.accentText
        }

        background: Rectangle {
            radius: Theme.radiusSmall
            color: (combo.currentIndex === index)
                ? Theme.accentSoft
                : (entry.hovered || entry.highlighted ? Theme.surfaceHover : "transparent")
        }
    }
}
