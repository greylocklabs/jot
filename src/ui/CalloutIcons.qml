pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick

/// The icon on each callout's first line, laid over the room its text keeps for it before the
/// title, in the callout's color.
Repeater {
    id: root

    /// The TextEdit the callouts are drawn in.
    required property TextEdit view
    /// The callouts, as `{position, line, end, kind, color, room, size, before}`: the icon, `size`
    /// across, goes in the room after `position`, or before it with `before`.
    required property var callouts
    /// Bumped when the view's lines move.
    property int tick: 0
    /// The icon gives way to the marker on the cursor's line, where it shows to be edited.
    property bool editing: false

    model: callouts

    Glyph {
        required property var modelData

        readonly property rect at: {
            void root.tick
            void root.view.width
            return root.view.positionToRectangle(Math.min(modelData.position, root.view.length))
        }

        objectName: "calloutIcon"
        visible: !(root.editing && root.view.cursorPosition >= modelData.line
                   && root.view.cursorPosition <= modelData.end)
        name: ({
                   "note": "note",
                   "tip": "check",
                   "important": "flag",
                   "warning": "bell",
                   "caution": "stop"
               })[modelData.kind] ?? "note"
        color: modelData.color
        width: modelData.size
        height: width
        x: Math.round(modelData.before ? at.x - modelData.room : at.x)
        y: Math.round(at.y + (at.height - height) / 2)
    }
}
