import QtQuick
import QtQuick.Controls
import PrismView 1.0

// Modal dialog styled like the viewer: own title strip, panel and buttons.
Dialog {
    id: dialog
    property string acceptText: "OK"

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 400
    modal: true
    padding: Theme.spacingLg

    background: Rectangle {
        color: Theme.surfaceAlt
        radius: Theme.radiusPanel
        border.width: 1
        border.color: Theme.borderStrong
    }

    header: Item {
        implicitHeight: Theme.titleBarHeight
        Rectangle {
            id: mark
            x: Theme.spacingLg
            anchors.verticalCenter: parent.verticalCenter
            width: 4
            height: 16
            radius: 2
            color: Theme.accent
        }
        Text {
            anchors.left: mark.right
            anchors.leftMargin: Theme.spacingSm
            anchors.right: parent.right
            anchors.rightMargin: Theme.spacingLg
            anchors.verticalCenter: parent.verticalCenter
            text: dialog.title
            color: Theme.text
            font.family: Theme.fontMono
            font.pixelSize: Theme.sizeBody
            font.bold: true
            elide: Text.ElideRight
        }
        Rectangle { anchors.bottom: parent.bottom; x: 1; width: parent.width - 2; height: 1; color: Theme.border }
    }

    footer: Item {
        implicitHeight: 28 + Theme.spacingLg
        Row {
            anchors.right: parent.right
            anchors.rightMargin: Theme.spacingLg
            anchors.top: parent.top
            spacing: Theme.spacingSm
            StudioButton { text: "Cancel"; variant: "surface"; onClicked: dialog.reject() }
            StudioButton { text: dialog.acceptText; variant: "accent"; onClicked: dialog.accept() }
        }
    }
}
