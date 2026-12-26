pragma Singleton
import QtQuick

// Shared dropdown state: which StudioComboBox list is open, and the
// window-level overlay that hosts open lists (set by Main.qml).
QtObject {
    property var activeCombo: null
    property Item overlay: null
}
