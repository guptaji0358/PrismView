import QtQuick

// Icon buttons for a set of the actions listed in Main.qml.
// Each action group sits in its own tray; a button names its shortcut in a hover label.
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

    // Consecutive actions that share a group name.
    readonly property var groups: {
        const result = []
        for (const action of actions) {
            if (result.length === 0 || result[result.length - 1][0].group !== action.group)
                result.push([])
            result[result.length - 1].push(action)
        }
        return result
    }

    spacing: 8

    Timer { id: confirmTimer; interval: 1200; onTriggered: bar.confirmedId = "" }

    Repeater {
        model: bar.groups
        delegate: Rectangle {
            id: tray
            required property var modelData
            width: buttons.width + 4
            height: 30
            radius: Theme.radiusControl + 2
            color: Theme.surface
            border.color: Theme.border

            Row {
                id: buttons
                anchors.centerIn: parent
                spacing: 1
                Repeater {
                    model: tray.modelData
                    delegate: StudioButton {
                        id: button
                        required property var modelData
                        implicitWidth: 30
                        implicitHeight: 26
                        horizontalPadding: 0
                        iconSize: 15
                        iconName: bar.confirmedId === modelData.id ? "check" : bar.host.actionIcon(modelData)
                        enabled: bar.host.actionEnabled(modelData.id)
                        checked: bar.host.actionChecked(modelData.id)
                        onClicked: bar.triggered(modelData.id)
                        onHoveredChanged: {
                            if (hovered) {
                                bar.hoveredButton = button
                                bar.hoveredTip = modelData.keys
                                    ? modelData.label + "  ·  " + modelData.keys : modelData.label
                            } else if (bar.hoveredButton === button) {
                                bar.hoveredButton = null
                            }
                        }
                    }
                }
            }
        }
    }
}
