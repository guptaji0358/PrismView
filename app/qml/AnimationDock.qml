import QtQuick

// Bottom transport island: seek bar and frame readout on top, then play/stop,
// clip, loop range and speed. Two rows so nothing overlaps in narrow windows.
Item {
    id: dock
    height: Theme.dockHeight + 34

    readonly property real dur: Math.max(viewer.animationDuration, 0.01)

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusPanel
        color: Theme.surfaceGlass
        border.color: Theme.border
        border.width: 1
    }

    Row {
        id: transport
        anchors.left: parent.left
        anchors.leftMargin: 12
        anchors.bottom: parent.bottom
        anchors.bottomMargin: (Theme.dockHeight + 4 - height) / 2
        spacing: 6

        StudioButton {
            iconName: "pause"
            implicitWidth: 30
            horizontalPadding: 0
            enabled: viewer.hasAnimations && viewer.animationDuration > 0
            tip: "Previous frame"
            onClicked: viewer.stepFrame(-1)
        }
        StudioButton {
            text: viewer.isPlaying ? "Pause" : "Play"
            iconName: viewer.isPlaying ? "pause" : "play"
            variant: viewer.hasAnimations ? "accent" : "surface"
            implicitWidth: 92
            enabled: viewer.hasAnimations
            tip: "Play / Pause (Space)"
            onClicked: viewer.togglePlayPause()
        }
        StudioButton {
            iconName: "stop"
            implicitWidth: 30
            horizontalPadding: 0
            enabled: viewer.hasAnimations
            onClicked: viewer.stopAnimation()
        }
        StudioButton {
            iconName: "play"
            implicitWidth: 30
            horizontalPadding: 0
            enabled: viewer.hasAnimations && viewer.animationDuration > 0
            tip: "Next frame"
            onClicked: viewer.stepFrame(1)
        }
        StudioComboBox {
            // Wide for long clip names; shrinks when the window is narrow.
            // 218 = the four transport buttons with their gaps and margin.
            width: Math.max(90, Math.min(200, dock.width - 218 - loopRow.width - 36))
            implicitHeight: 26
            iconName: "loop"
            enabled: viewer.hasAnimations
            model: viewer.hasAnimations ? viewer.animationNames : ["No animations"]
            currentIndex: viewer.currentAnimationIndex
            onActivated: (idx) => viewer.currentAnimationIndex = idx
        }
    }

    // Scrubber between transport and readout.
    Item {
        id: scrub
        anchors.left: parent.left
        anchors.leftMargin: 14
        anchors.right: readout.left
        anchors.rightMargin: 14
        anchors.top: parent.top
        anchors.topMargin: 8
        height: 22

        // Loop range highlight behind the slider.
        Rectangle {
            visible: viewer.hasAnimations && viewer.loopRangeEnabled && viewer.animationDuration > 0
            x: (viewer.loopStart / dock.dur) * scrub.width
            width: Math.max(4, ((viewer.loopEnd - viewer.loopStart) / dock.dur) * scrub.width)
            anchors.verticalCenter: parent.verticalCenter
            height: 6
            color: Theme.accentSoft
        }
        StudioSlider {
            anchors.fill: parent
            enabled: viewer.hasAnimations && viewer.animationDuration > 0
            from: 0
            to: viewer.animationDuration
            value: viewer.animationTime
            onMoved: (v) => viewer.animationTime = v
            // Hold playback while the thumb is held so it cannot run away.
            onPressedChanged: viewer.setScrubbing(pressed)
        }
    }

    Text {
        id: readout
        anchors.right: parent.right
        anchors.rightMargin: 14
        anchors.verticalCenter: scrub.verticalCenter
        width: Math.max(110, implicitWidth)
        horizontalAlignment: Text.AlignRight
        text: viewer.hasAnimations
            ? viewer.currentFrame + "/" + viewer.totalFrames + "f · " + Math.round(viewer.animationFps) + "fps"
            : "NO CLIP"
        color: viewer.hasAnimations ? Theme.text : Theme.textDim
        font.family: Theme.fontMono
        font.pixelSize: Theme.sizeMicro
        font.letterSpacing: 0.8
    }

    Row {
        id: loopRow
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.verticalCenter: transport.verticalCenter
        spacing: 6

        StudioButton {
            text: "A"
            checked: viewer.loopRangeEnabled
            enabled: viewer.hasAnimations && viewer.animationDuration > 0
            implicitWidth: 34
            horizontalPadding: 0
            tip: "Set loop start"
            onClicked: viewer.setLoopPointA()
        }
        StudioButton {
            text: "B"
            checked: viewer.loopRangeEnabled
            enabled: viewer.hasAnimations && viewer.animationDuration > 0
            implicitWidth: 34
            horizontalPadding: 0
            tip: "Set loop end"
            onClicked: viewer.setLoopPointB()
        }
        StudioButton {
            iconName: "close_model"
            implicitWidth: 34
            horizontalPadding: 0
            tip: "Clear loop range"
            visible: viewer.loopRangeEnabled
            onClicked: viewer.clearLoopRange()
        }
        StudioButton {
            iconName: "loop"
            checked: viewer.loopPlayback
            enabled: viewer.hasAnimations
            implicitWidth: 34
            horizontalPadding: 0
            tip: "Loop playback"
            onClicked: viewer.loopPlayback = !viewer.loopPlayback
        }
        StudioComboBox {
            width: 84
            implicitHeight: 26
            enabled: viewer.hasAnimations
            model: ["0.25x", "0.5x", "1.0x", "1.5x", "2.0x"]
            currentIndex: {
                const speeds = [0.25, 0.5, 1.0, 1.5, 2.0]
                let best = 2
                for (let i = 0; i < speeds.length; ++i)
                    if (Math.abs(speeds[i] - viewer.playbackSpeed) < Math.abs(speeds[best] - viewer.playbackSpeed)) best = i
                return best
            }
            onActivated: (idx) => {
                const speeds = [0.25, 0.5, 1.0, 1.5, 2.0]
                viewer.playbackSpeed = speeds[idx]
            }
        }
    }
}
