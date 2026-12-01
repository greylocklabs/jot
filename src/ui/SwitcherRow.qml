import Jot.Ui
import QtQuick
import QtQuick.Controls

/// A row of the quick switcher or the command palette: a name, with a detail at the right.
AbstractButton {
    id: row

    property string detail
    property bool current: false
    /// The name is a search or other code, set in the theme's monospace font.
    property bool code: false

    // A name too long for one line takes two, rather than being cut off.
    height: Math.max(Theme.listRowHeight + Theme.space2, name.implicitHeight + 2 * Theme.space2)
    hoverEnabled: true
    Accessible.name: text

    background: Rectangle {
        radius: Theme.radiusSm
        color: row.current ? Theme.tint(Theme.accent, 0.18) : row.hovered ? Theme.surfaceAlt :
                                                                            Theme.surface
    }

    contentItem: Item {
        Text {
            id: name

            objectName: "switcherRowName"
            anchors {
                left: parent.left
                leftMargin: Theme.space4
                right: detail.left
                rightMargin: detail.text !== "" ? Theme.space4 : 0
                verticalCenter: parent.verticalCenter
            }
            text: row.text
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            elide: Text.ElideRight
            color: Theme.text
            font.family: row.code ? Theme.monoFontFamily : Theme.fontFamily
            font.pixelSize: Theme.textBase
            font.weight: Theme.weightStrong
        }
        Text {
            id: detail

            anchors {
                right: parent.right
                rightMargin: Theme.space4
                verticalCenter: parent.verticalCenter
            }
            // Keys are short; a folder's path gives way to the name past two fifths of the row.
            width: Math.min(implicitWidth, parent.width * 0.4)
            horizontalAlignment: Text.AlignRight
            text: row.detail
            elide: Text.ElideLeft
            color: Theme.textFaint
            font.family: Theme.fontFamily
            font.pixelSize: Theme.textSm
        }
    }
}
