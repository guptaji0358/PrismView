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
        anchors.rightMargin: 14
        spacing: 6

        StudioButton {
            text: viewer.isPlaying ? "Pause" : "Play"
            iconName: viewer.isPlaying ? "pause" : "play"
            variant: viewer.hasAnimations ? "accent" : "surface"
            pill: true
            implicitWidth: 62
            implicitHeight: 30
            enabled: viewer.hasAnimations
            tip: "Play / Pause animation (Space)"
            onClicked: viewer.togglePlayPause()
        }

        StudioButton {
            text: "Stop"
            iconName: "stop"
            variant: "ghost"
            pill: true
            implicitHeight: 30
            enabled: viewer.hasAnimations
            onClicked: viewer.stopAnimation()
        }

        StudioComboBox {
            implicitWidth: 132
            implicitHeight: 30
            enabled: viewer.hasAnimations
            model: viewer.hasAnimations ? viewer.animationNames : ["No Animations"]
            currentIndex: viewer.currentAnimationIndex
            onActivated: (idx) => viewer.currentAnimationIndex = idx
        }

        StudioSlider {
            Layout.fillWidth: true
            Layout.minimumWidth: 120
            enabled: viewer.hasAnimations && viewer.animationDuration > 0
            from: 0
            to: Math.max(viewer.animationDuration, 0.01)
            value: viewer.animationTime
            onMoved: viewer.animationTime = value
        }

        Text {
            text: viewer.hasAnimations
                ? viewer.animationTime.toFixed(2) + "s / " + viewer.animationDuration.toFixed(2) + "s"
                : "STATIC"
            color: viewer.hasAnimations ? Theme.text : Theme.textDim
            font.family: Theme.fontMono
            font.pixelSize: Theme.sizeSmall
            Layout.minimumWidth: viewer.hasAnimations ? 96 : 48
            horizontalAlignment: Text.AlignRight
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
            implicitWidth: 92
            implicitHeight: 28
            iconName: "speed"
            enabled: viewer.hasAnimations
            model: ["0.25x", "0.5x", "1.0x", "1.5x", "2.0x"]
            currentIndex: 2
            onActivated: (idx) => {
                const speeds = [0.25, 0.5, 1.0, 1.5, 2.0]
                viewer.playbackSpeed = speeds[idx]
            }
        }
    }
}
