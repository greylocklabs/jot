pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick
import QtQuick.Controls

/// A raised button that sits on its edge and presses down into it. `accent`
/// makes it pink, for the one primary action in view; `destructive` gives it
/// a red label, and `armed` fills it red for the click that confirms. Disabled,
/// it lies flat and grey, whatever kind it is.
AbstractButton {
    id: root

    property string glyph
    /// Shown on hover: what the button does, with its shortcut.
    property string tip
    /// Line weight of the glyph; busy glyphs such as settings read better thinner.
    property real glyphStroke: 2.2
    /// Turns the glyph round and round, for something under way.
    property bool spinning: false
    property bool accent: false
    property bool destructive: false
    property bool armed: false
    readonly property bool filledRed: destructive && armed

    readonly property color face: !enabled ? Theme.surfaceAlt : filledRed ? Theme.danger : accent
                                                                            ? Theme.accent :
                                                                              hovered ? Theme.border :
                                                                                        Theme.surfaceAlt
    readonly property color ink: !enabled ? Theme.textFaint : filledRed ? Theme.dangerText : destructive
                                                                          ? Theme.danger : accent
                                                                            ? Theme.accentText :
                                                                              Theme.text
    readonly property real sink: down ? Theme.stickerEdge : 0

    implicitHeight: 32
    implicitWidth: text ? label.implicitWidth + 30 + (glyph ? 20 : 0) : implicitHeight
    padding: 0
    focusPolicy: Qt.StrongFocus
    Accessible.name: text || glyph

    HoverHandler {
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    background: Item {
        // The edge it sits on, which a disabled button has none of.
        Rectangle {
            visible: root.enabled
            anchors {
                fill: parent
                topMargin: Theme.stickerEdge
                bottomMargin: -Theme.stickerEdge
            }
            radius: Theme.radiusMd
            color: root.filledRed ? Theme.dangerEdge : root.accent ? Theme.accentEdge :
                                                                     Theme.buttonEdge

        }
        Rectangle {
            width: parent.width
            height: parent.height
            y: root.sink
            radius: Theme.radiusMd
            color: root.face
            border.width: root.visualFocus ? 2 : 0
            border.color: Theme.text

            Behavior on color {
                ColorAnimation {
                    duration: Theme.durFast
                }
            }
        }
    }

    contentItem: Item {
        Row {
            anchors.centerIn: parent
            anchors.verticalCenterOffset: root.sink
            spacing: Theme.space3

            Glyph {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.glyph !== ""
                name: root.glyph
                color: root.ink
                stroke: root.glyphStroke

                RotationAnimator on rotation {
                    running: root.spinning && Theme.durSlow > 0
                    from: 0
                    to: 360
                    duration: Theme.durSlow * 3
                    loops: Animation.Infinite
                    onRunningChanged: if (!running)
                                          target.rotation = 0
                }
            }
            Text {
                id: label
                anchors.verticalCenter: parent.verticalCenter
                visible: root.text !== ""
                text: root.text
                color: root.ink
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textMd
                font.weight: Theme.weightHeavy
            }
        }
    }

    // What the button does, and its shortcut, after resting on it a moment.
    // Made on hover, since most buttons are never rested on.
    Loader {
        active: root.tip !== "" && root.hovered

        sourceComponent: Tip {
            parent: root
            visible: !root.pressed
            text: root.tip
            delay: Theme.durSlow * 2
            // An open popup that takes Escape keeps the window's shortcuts from working.
            closePolicy: Popup.NoAutoClose
        }
    }
}
