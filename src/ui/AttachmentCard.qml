import Jot.Ui
import QtQuick
import QtQuick.Controls

/// An attachment shown as a card in place of its link: its kind's glyph, its name, its type and
/// size. A click opens it in the desktop's own app for its type, to view or edit it there.
AbstractButton {
    id: root

    /// The file, absolute.
    property string path
    /// As Vault::attachmentKind() names it.
    property string kind
    property string name
    /// Its type and size in words.
    property string type
    property string size

    hoverEnabled: true
    padding: Theme.space3
    Accessible.role: Accessible.Link
    Accessible.name: qsTr("Open %1").arg(name)
    onClicked: Vault.openWithDesktop(path)

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    background: Rectangle {
        radius: Theme.radiusMd
        color: root.down ? Theme.border : root.hovered ? Theme.surfaceAlt : Theme.surface
        border.color: root.visualFocus ? Theme.text : Theme.border
        border.width: root.visualFocus ? 2 : 1
    }
    contentItem: Item {
        Rectangle {
            id: badge

            anchors.verticalCenter: parent.verticalCenter
            width: parent.height
            height: parent.height
            radius: Theme.radiusSm
            color: Theme.tint(Theme.accent, 0.14)

            Glyph {
                anchors.centerIn: parent
                width: parent.width / 2
                height: parent.height / 2
                name: root.kind === "audio" ? "sound" : root.kind === "video" ? "play" : root.kind === "pdf"
                                                                                ? "note" : "attach"
                color: Theme.accent
                stroke: Theme.fineGlyphStroke
            }
        }
        Column {
            anchors {
                left: badge.right
                leftMargin: Theme.space3
                right: open.left
                rightMargin: Theme.space3
                verticalCenter: parent.verticalCenter
            }
            spacing: Theme.space1

            Text {
                width: parent.width
                text: root.name
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textMd
                font.weight: Theme.weightBold
            }
            Text {
                width: parent.width
                text: root.type !== "" ? qsTr("%1, %2").arg(root.type).arg(root.size) : root.size
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textSm
            }
        }
        Text {
            id: open

            anchors {
                right: parent.right
                rightMargin: Theme.space2
                verticalCenter: parent.verticalCenter
            }
            text: qsTr("Open")
            color: root.hovered ? Theme.accent : Theme.textFaint
            font.family: Theme.fontFamily
            font.pixelSize: Theme.textSm
            font.weight: Theme.weightHeavy
        }
    }
}
