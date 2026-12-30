import QtQuick

// Icon buttons for the file, browse and view actions listed in Main.qml.
// Each button names its shortcut in a hover label.
Row {
    id: bar
    required property var actions
    // Item providing actionEnabled(id), actionChecked(id) and actionIcon(action).
    required property var host
    signal triggered(string actionId)

    property Item hoveredButton: null
    property string hoveredTip: ""
    // Briefly shows a tick on the button whose action has no other visible effect.
    property string confirmedId: ""
    function confirm(actionId) {
        confirmedId = actionId
        confirmTimer.restart()
    }

    spacing: 2

    Timer { id: confirmTimer; interval: 1200; onTriggered: bar.confirmedId = "" }

    Repeater {
        model: bar.actions
        delegate: Row {
            id: slot
            required property var modelData
            required property int index
            spacing: 2

            // Hairline between action groups.
            Item {
                visible: slot.index > 0 && bar.actions[slot.index - 1].group !== slot.modelData.group
                width: 9
                height: button.height
                Rectangle { anchors.centerIn: parent; width: 1; height: 14; color: Theme.borderStrong }
            }
            StudioButton {
                id: button
                implicitWidth: 28
                implicitHeight: 28
                horizontalPadding: 0
                iconName: bar.confirmedId === slot.modelData.id ? "check" : bar.host.actionIcon(slot.modelData)
                enabled: bar.host.actionEnabled(slot.modelData.id)
                checked: bar.host.actionChecked(slot.modelData.id)
                onClicked: bar.triggered(slot.modelData.id)
                onHoveredChanged: {
                    if (hovered) {
                        bar.hoveredButton = button
                        bar.hoveredTip = slot.modelData.label + "  ·  " + slot.modelData.keys
                    } else if (bar.hoveredButton === button) {
                        bar.hoveredButton = null
                    }
                }
            }
        }
    }
}
