pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick
import QtQuick.Controls

/// An arrow left of each heading of a TextEdit that has something under it, which folds that
/// away or shows it again. It shows while the pointer is on the heading's line, and always on a
/// folded one, which also marks that text is hidden after it. With line numbers, it takes the
/// line's number's place. Otherwise, where the margin has no room for it, as when the window is
/// just wide enough for the lists beside the note, it shows at the start of the heading instead,
/// rather than under whatever is beside the note.
Repeater {
    id: root

    /// The TextEdit the headings are in.
    required property TextEdit view
    /// The styler's or the reader's `folds`.
    required property var folds
    /// How far left of the text the arrow sits, clear of anything else in the margin.
    property real inset: Theme.space2
    /// The least it may sit left of the text, as when line numbers are there.
    property real clearance: Theme.space1
    /// How far the view's visible margin reaches left of the text.
    property real room: inset + Theme.smallGlyphSize + Theme.space3
    /// The line numbers beside the text, in the view's coordinates, when they show.
    property Item gutter: null

    /// The heading named `key` should be folded, or shown again.
    signal toggled(string key, bool fold)
    /// The heading or item named `key` should be shown alone, as Ctrl+click on its arrow asks.
    signal focusRequested(string key)

    model: folds.length

    Item {
        id: line

        required property int index
        readonly property var fold: root.folds[index] ?? ({})
        readonly property rect start: {
            void root.view.width
            void root.view.contentHeight
            return root.view.positionToRectangle(Math.min(fold.position ?? 0, root.view.length))
        }
        readonly property rect end: {
            void root.view.width
            void root.view.contentHeight
            return root.view.positionToRectangle(Math.min(fold.end ?? 0, root.view.length))
        }

        objectName: "foldLine"
        y: start.y
        width: root.view.width
        height: end.y + end.height - start.y

        HoverHandler {
            id: lineHover
        }

        AbstractButton {
            id: arrow

            /// Over the line's number, in its place.
            readonly property bool numbered: root.gutter !== null && root.gutter.visible
            /// The margin has room for it, if not quite as far out as it would like.
            readonly property bool outside: numbered || root.room - width >= root.clearance

            objectName: "foldArrow"
            x: numbered ? root.gutter.x + root.gutter.width - width : outside ? -width - Math.min(
                                                                                    root.inset,
                                                                                    root.room
                                                                                    - width) : 0
            y: (line.start.height - height) / 2
            width: Theme.smallGlyphSize + Theme.space3
            height: Theme.smallGlyphSize + Theme.space3
            opacity: lineHover.hovered || hovered || line.fold.folded ? 1 : 0
            // Unseen inside the text or over a line number, it takes no clicks.
            enabled: (outside && !numbered) || opacity > 0
            focusPolicy: Qt.NoFocus
            Accessible.name: line.fold.folded ? qsTr("Show what is under %1").arg(line.fold.key) :
                                                qsTr("Fold away what is under %1").arg(
                                                    line.fold.key)
            /// Ctrl was held when it was pressed, which asks to focus rather than fold.
            property bool focusing: false

            // Ctrl+click shows the section alone, and leaves its fold as it is.
            onClicked: focusing ? root.focusRequested(line.fold.key) : root.toggled(line.fold.key,
                                                                                    !line.fold.folded)

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }
            TapHandler {
                // Only to see the keys held: the button still takes the click.
                grabPermissions: PointerHandler.ApprovesTakeOverByAnything
                onPressedChanged: if (pressed)
                                      arrow.focusing = (point.modifiers & Qt.ControlModifier) !== 0
            }

            contentItem: Glyph {
                name: line.fold.folded ? "chevron-right" : "chevron-down"
                color: arrow.hovered ? Theme.text : Theme.textFaint
                stroke: Theme.smallGlyphStroke
                implicitWidth: Theme.smallGlyphSize
                implicitHeight: Theme.smallGlyphSize
            }
            // Inside the text, or over a line number, it hides what it is over, so it reads.
            background: Rectangle {
                // Over a number of three digits or more, wider than the arrow, it covers it all.
                readonly property real cover: arrow.numbered ? Math.max(arrow.width,
                                                                        root.gutter.width) :
                                                               arrow.width

                visible: !arrow.outside || arrow.numbered
                x: arrow.width - cover
                width: cover
                height: arrow.height
                radius: Theme.radiusSm
                color: Theme.bg
            }
        }

        // Marks that something is folded away under the heading; a click shows it again.
        AbstractButton {
            objectName: "foldMark"
            visible: line.fold.folded === true
            x: line.end.x + Theme.space3
            y: line.end.y - line.start.y + (line.end.height - height) / 2
            focusPolicy: Qt.NoFocus
            Accessible.name: qsTr("Show what is under %1").arg(line.fold.key)
            onClicked: root.toggled(line.fold.key, false)
            padding: Theme.space1
            leftPadding: Theme.space3
            rightPadding: Theme.space3

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }

            contentItem: Text {
                text: "…"
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textSm
                font.weight: Theme.weightBold
            }
            background: Rectangle {
                radius: height / 2
                color: Theme.surfaceAlt
            }
        }
    }
}
