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

    StudioIcon {
        x: 9
        z: 2
        anchors.verticalCenter: parent.verticalCenter
        visible: combo.iconName.length > 0
        name: combo.iconName
        size: 14
        color: combo.enabled ? (combo.hovered ? Theme.text : Theme.textMuted) : Theme.textDim
    }

    indicator: Canvas {
        x: combo.width - width - 8
        y: combo.topPadding + (combo.availableHeight - height) / 2
        width: 10
        height: 6
        contextType: "2d"

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.strokeStyle = combo.enabled ? (combo.hovered ? "#edf1f7" : "#8893aa") : "#58627a"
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
            function onHoveredChanged() { parent.requestPaint() }
            function onEnabledChanged() { parent.requestPaint() }
        }
    }

    contentItem: Text {
        leftPadding: combo.iconName.length > 0 ? 29 : 10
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
        width: Math.max(combo.width, 128)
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
        width: ListView.view ? ListView.view.width : combo.width - 10
        height: 28
        highlighted: combo.highlightedIndex === index

        contentItem: Text {
            leftPadding: 6
            rightPadding: 24
            text: modelData
            color: (highlighted || hovered) ? Theme.textOnAccent : Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.sizeBody
            font.weight: (combo.currentIndex === index) ? Font.DemiBold : Font.Normal
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        StudioIcon {
            z: 2
            anchors.right: parent.right
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            visible: combo.currentIndex === index
            name: "check"
            size: 12
            color: (highlighted || hovered) ? Theme.textOnAccent : Theme.accentText
        }

        background: Rectangle {
            radius: Theme.radiusSmall
            color: (combo.currentIndex === index)
                ? Theme.accentSoft
                : (hovered || highlighted ? Theme.surfaceHover : "transparent")
        }
    }
}
