pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick
import QtQuick.Controls

/// Lists the attachments no note links to, each to keep or let go, and moves those let go to the
/// vault's trash, where undo or Trash brings them back.
Popup {
    id: root

    /// The paths left unticked, to keep.
    property var kept: []
    readonly property var chosen: Vault.unlinkedAttachments.filter(each => !kept.includes(
                                                                               each.path))

    /// Moves those still ticked to the trash, saying so with a way to take it back.
    signal cleaned(int count)

    function openList() {
        kept = []
        open()
    }

    anchors.centerIn: Overlay.overlay
    width: Math.min(Overlay.overlay ? Overlay.overlay.width - 2 * Theme.space6 : 560, 560)
    padding: Theme.space5
    modal: true
    focus: true

    Overlay.modal: Scrim {}

    background: Rectangle {
        radius: Theme.radiusXl
        color: Theme.surface
        border.color: Theme.border

        SoftShadow {
            anchors.fill: parent
            radius: parent.radius
        }
    }

    contentItem: Column {
        spacing: Theme.space4

        Item {
            width: parent.width
            height: Math.max(closeButton.height, heading.implicitHeight)

            Text {
                id: heading

                anchors {
                    left: parent.left
                    right: closeButton.left
                    rightMargin: Theme.space2
                    verticalCenter: parent.verticalCenter
                }
                text: qsTr("Clean up attachments")
                elide: Text.ElideRight
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textLg
                font.weight: Theme.weightBold
            }
            CloseButton {
                id: closeButton

                anchors {
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                }
                onClicked: root.close()
            }
        }
        Text {
            width: parent.width
            wrapMode: Text.Wrap
            text: qsTr(
                      "No note links to these anymore. Those you keep ticked go to Jot's trash, where you can bring them back.")
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.textSm
        }
        ListView {
            id: list

            objectName: "attachmentList"
            width: parent.width
            height: Math.min(contentHeight, Theme.listRowHeight * 8)
            clip: true
            model: Vault.unlinkedAttachments

            delegate: Item {
                id: row

                required property var modelData

                width: ListView.view.width
                height: Theme.listRowHeight + Theme.space2

                CheckBox {
                    objectName: "attachmentChoice"
                    anchors {
                        left: parent.left
                        right: size.left
                        rightMargin: Theme.space3
                        verticalCenter: parent.verticalCenter
                    }
                    text: row.modelData.path.split("/").pop()
                    checked: !root.kept.includes(row.modelData.path)
                    onToggled: root.kept = checked ? root.kept.filter(path => path
                                                                              !== row.modelData.path) :
                                                     root.kept.concat([row.modelData.path])
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("In %1").arg(Vault.titleOf(row.modelData.note))
                    ToolTip.delay: Theme.durSlow
                }
                Text {
                    id: size

                    anchors {
                        right: parent.right
                        verticalCenter: parent.verticalCenter
                    }
                    text: Vault.sizeText(row.modelData.size)
                    color: Theme.textFaint
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.textSm
                }
            }
        }
        Row {
            anchors.right: parent.right
            spacing: Theme.space2

            StickerButton {
                text: qsTr("Cancel")
                onClicked: root.close()
            }
            StickerButton {
                objectName: "trashAttachments"
                accent: true
                enabled: root.chosen.length > 0 && Vault.writable
                text: qsTr("Move %n to trash", "", root.chosen.length)
                onClicked: {
                    const count = Vault.trashAttachments(root.chosen.map(each => each.path))
                    root.close()
                    if (count > 0)
                        root.cleaned(count)
                }
            }
        }
    }
}
