import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

FloatingPanel {
    id: dock
    height: Theme.dockHeight
    radius: Theme.radiusPill

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 12
        spacing: 5

        StudioButton {
            iconName: "prev_frame"
            variant: "ghost"
            pill: true
            implicitWidth: 26
            implicitHeight: 28
            horizontalPadding: 0
            enabled: viewer.hasAnimations && viewer.animationDuration > 0
            tip: "Previous frame"
            onClicked: viewer.stepFrame(-1)
        }

        StudioButton {
            text: viewer.isPlaying ? "Pause" : "Play"
            iconName: viewer.isPlaying ? "pause" : "play"
            variant: viewer.hasAnimations ? "accent" : "surface"
            pill: true
            implicitWidth: 68
            implicitHeight: 30
            enabled: viewer.hasAnimations
            tip: "Play / Pause animation (Space)"
            onClicked: viewer.togglePlayPause()
        }

        StudioButton {
            iconName: "next_frame"
            variant: "ghost"
            pill: true
            implicitWidth: 26
            implicitHeight: 28
            horizontalPadding: 0
            enabled: viewer.hasAnimations && viewer.animationDuration > 0
            tip: "Next frame"
            onClicked: viewer.stepFrame(1)
        }

        StudioButton {
            iconName: "stop"
            variant: "ghost"
            pill: true
            implicitWidth: 26
            implicitHeight: 28
            horizontalPadding: 0
            enabled: viewer.hasAnimations
            tip: "Stop and return to start"
            onClicked: viewer.stopAnimation()
        }

        StudioComboBox {
            implicitWidth: 122
            implicitHeight: 28
            enabled: viewer.hasAnimations
            model: viewer.hasAnimations ? viewer.animationNames : ["No Animations"]
            itemIcons: viewer.hasAnimations ? (viewer.animationNames || []).map(() => "clip") : ["none"]
            currentIndex: viewer.currentAnimationIndex
            onActivated: (idx) => viewer.currentAnimationIndex = idx
        }

        // Timeline slider with A-B loop range highlight
        Item {
            Layout.fillWidth: true
            Layout.minimumWidth: 110
            implicitHeight: 24

            readonly property real dur: Math.max(viewer.animationDuration, 0.01)

            Rectangle {
                visible: viewer.hasAnimations && viewer.loopRangeEnabled && viewer.animationDuration > 0
                anchors.verticalCenter: parent.verticalCenter
                x: (viewer.loopStart / parent.dur) * parent.width
                width: Math.max(4, ((viewer.loopEnd - viewer.loopStart) / parent.dur) * parent.width)
                height: 10
                radius: 4
                color: Theme.accentSoft
                border.color: Theme.accent
                border.width: 1
            }

            StudioSlider {
                anchors.fill: parent
                enabled: viewer.hasAnimations && viewer.animationDuration > 0
                from: 0
                to: parent.dur
                value: viewer.animationTime
                onMoved: viewer.animationTime = value
            }
        }

        Text {
            text: viewer.hasAnimations
                ? viewer.currentFrame + "/" + viewer.totalFrames + "f · " + Math.round(viewer.animationFps) + "fps"
                : "STATIC"
            color: viewer.hasAnimations ? Theme.text : Theme.textDim
            font.family: Theme.fontMono
            font.pixelSize: Theme.sizeSmall
            Layout.minimumWidth: viewer.hasAnimations ? 94 : 48
            horizontalAlignment: Text.AlignRight
        }

        StudioButton {
            text: "A"
            variant: viewer.loopRangeEnabled ? "surface" : "ghost"
            pill: true
            implicitWidth: 24
            implicitHeight: 24
            horizontalPadding: 0
            font.pixelSize: Theme.sizeMicro
            checked: viewer.loopRangeEnabled
            enabled: viewer.hasAnimations && viewer.animationDuration > 0
            tip: "Set loop range start (A)"
            onClicked: viewer.setLoopPointA()
        }
        StudioButton {
            text: "B"
            variant: viewer.loopRangeEnabled ? "surface" : "ghost"
            pill: true
            implicitWidth: 24
            implicitHeight: 24
            horizontalPadding: 0
            font.pixelSize: Theme.sizeMicro
            checked: viewer.loopRangeEnabled
            enabled: viewer.hasAnimations && viewer.animationDuration > 0
            tip: "Set loop range end (B)"
            onClicked: viewer.setLoopPointB()
        }
        StudioButton {
            iconName: "close_model"
            variant: "ghost"
            pill: true
            implicitWidth: 22
            implicitHeight: 24
            horizontalPadding: 0
            font.pixelSize: Theme.sizeSmall
            visible: viewer.loopRangeEnabled
            tip: "Clear A-B loop range"
            onClicked: viewer.clearLoopRange()
        }

        StudioButton {
            text: "Loop"
            iconName: "loop"
            variant: "ghost"
            pill: true
            implicitHeight: 28
            checked: viewer.loopPlayback
            enabled: viewer.hasAnimations
            onClicked: viewer.loopPlayback = !viewer.loopPlayback
        }

        StudioComboBox {
            implicitWidth: 86
            implicitHeight: 28
            iconName: "speed"
            enabled: viewer.hasAnimations
            model: ["0.25x", "0.5x", "1.0x", "1.5x", "2.0x"]
            itemIcons: ["speed", "speed", "speed", "speed", "speed"]
            currentIndex: 2
            onActivated: (idx) => {
                const speeds = [0.25, 0.5, 1.0, 1.5, 2.0]
                viewer.playbackSpeed = speeds[idx]
            }
        }
    }
}
