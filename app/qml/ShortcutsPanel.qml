import QtQuick

// Keyboard shortcut help: titled groups of [keys, what it does] in two columns.
FloatingPanel {
    id: panel
    // Each column is a list of { title, rows: [[keys, label], ...] }.
    required property var columns
    // Tallest the panel may grow before the groups scroll.
    property real maxHeight: 520

    readonly property int keyWidth: Math.round(128 * Theme.fontScale)
    readonly property int labelWidth: Math.round(196 * Theme.fontScale)
    readonly property int rowHeight: Math.round(24 * Theme.fontScale)
    readonly property int headerHeight: Math.round(40 * Theme.fontScale)

    color: Theme.surface
    border.color: Theme.borderStrong
    width: (keyWidth + labelWidth) * 2 + 56
    height: Math.min(maxHeight, headerHeight + body.implicitHeight + 29)

    // Keeps clicks and the wheel from reaching the model underneath.
    MouseArea { anchors.fill: parent; onWheel: (wheel) => wheel.accepted = true }

    Text {
        id: heading
        anchors { top: parent.top; left: parent.left; leftMargin: 16 }
        height: panel.headerHeight
        verticalAlignment: Text.AlignVCenter
        text: "KEYBOARD SHORTCUTS"
        color: Theme.textMuted
        font.family: Theme.fontMono
        font.pixelSize: Theme.sizeMicro
        font.letterSpacing: 1.2
    }
    Rectangle {
        anchors { top: heading.bottom; left: parent.left; right: parent.right; leftMargin: 1; rightMargin: 1 }
        height: 1
        color: Theme.border
    }

    Flickable {
        anchors {
            top: heading.bottom; bottom: parent.bottom; left: parent.left; right: parent.right
            topMargin: 15; bottomMargin: 14; leftMargin: 16; rightMargin: 16
        }
        clip: true
        contentWidth: width
        contentHeight: body.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        Row {
            id: body
            spacing: 24

            Repeater {
                model: panel.columns
                delegate: Column {
                    id: column
                    required property var modelData
                    spacing: 14

                    Repeater {
                        model: column.modelData
                        delegate: Column {
                            id: section
                            required property var modelData

                            Text {
                                height: panel.rowHeight
                                text: section.modelData.title.toUpperCase()
                                color: Theme.accentText
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.sizeMicro
                                font.letterSpacing: 1.2
                                font.weight: Font.Bold
                            }
                            Repeater {
                                model: section.modelData.rows
                                delegate: Row {
                                    id: entry
                                    required property var modelData

                                    Item {
                                        width: panel.keyWidth
                                        height: panel.rowHeight
                                        Row {
                                            anchors.verticalCenter: parent.verticalCenter
                                            spacing: 3
                                            Repeater {
                                                model: entry.modelData[0].split("+")
                                                delegate: Rectangle {
                                                    id: cap
                                                    required property string modelData
                                                    width: Math.max(height, capText.implicitWidth + 10)
                                                    height: panel.rowHeight - 5
                                                    radius: Theme.radiusSmall
                                                    color: Theme.surfaceAlt
                                                    border.color: Theme.borderStrong
                                                    Text {
                                                        id: capText
                                                        anchors.centerIn: parent
                                                        text: cap.modelData
                                                        color: Theme.text
                                                        font.family: Theme.fontMono
                                                        font.pixelSize: Theme.sizeMicro
                                                    }
                                                }
                                            }
                                        }
                                    }
                                    Text {
                                        width: panel.labelWidth
                                        height: panel.rowHeight
                                        verticalAlignment: Text.AlignVCenter
                                        text: entry.modelData[1]
                                        color: Theme.textMuted
                                        elide: Text.ElideRight
                                        font.family: Theme.fontMono
                                        font.pixelSize: Theme.sizeSmall
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
