pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick

/// The raised surface behind each run of code lines a NoteReader draws, laid under the text of
/// the TextEdit that shows it.
Repeater {
    id: root

    /// The TextEdit the reader draws into.
    required property TextEdit view
    /// The reader's `codeRuns`, each `left` of the view's padding.
    required property var runs
    /// The room the reader leaves around the code.
    required property real padding

    model: runs.length

    Rectangle {
        required property int index

        readonly property var run: root.runs[index] ?? ({})
        readonly property rect firstLine: {
            void root.view.width
            void root.view.contentHeight
            return root.view.positionToRectangle(Math.min(run.start ?? 0, root.view.length))
        }
        readonly property rect lastLine: {
            void root.view.width
            void root.view.contentHeight
            return root.view.positionToRectangle(Math.min(run.end ?? 0, root.view.length))
        }

        objectName: "codeBackdrop"
        z: -1
        // Inside a quote, in from its bars.
        x: root.view.leftPadding + (run.left ?? 0)
        y: firstLine.y - root.padding
        width: root.view.width - root.view.leftPadding - root.view.rightPadding - (run.left ?? 0)
        height: lastLine.y + lastLine.height + root.padding - y
        color: Theme.surfaceAlt
    }
}
