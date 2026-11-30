import Jot.Ui
import QtQuick
import QtQuick.Controls

/// A note in the trash, to read before bringing it back; it cannot be changed there. An
/// attachment shows as its picture, or its name and size.
Rectangle {
    id: root

    /// Where the note is in the trash, or empty for none chosen.
    property string location
    /// For an attachment, `{size, picture}`; empty for a note.
    readonly property var attachment: location !== "" ? Vault.trashedAttachment(location) : ({})
    readonly property bool isAttachment: attachment.size !== undefined

    color: Theme.bg

    Text {
        anchors.centerIn: parent
        visible: root.location === ""
        text: qsTr("Choose a note to read it or bring it back.")
        color: Theme.textFaint
        font.family: Theme.fontFamily
        font.pixelSize: Theme.textMd
    }

    WhyDisabled {
        id: restoreHolder

        visible: root.location !== ""
        anchors {
            top: parent.top
            right: parent.right
            margins: Theme.space5
        }
        target: restore
        reason: qsTr("This vault is from a newer Jot, so this one only reads it.")

        StickerButton {
            id: restore

            objectName: "restoreTrashed"
            enabled: Vault.writable
            accent: true
            text: qsTr("Restore")
            onClicked: Vault.restoreTrashed(root.location)
        }
    }

    WhyDisabled {
        visible: root.location !== ""
        anchors {
            top: restoreHolder.top
            right: restoreHolder.left
            rightMargin: Theme.space2
        }
        target: deleteForGood
        reason: qsTr("This vault is from a newer Jot, so this one only reads it.")

        StickerButton {
            id: deleteForGood

            objectName: "deleteTrashed"
            enabled: Vault.writable
            destructive: true
            text: qsTr("Permanently delete")
            onClicked: {
                const location = root.location
                confirm.ask(qsTr("Permanently delete %1?").arg(Vault.trashedTitle(location)), qsTr(
                                "It is deleted now, with its attachments, and cannot be brought back."),
                            qsTr("Permanently delete"), () => Vault.deleteTrashed(location))
            }
        }
    }

    ConfirmDialog {
        id: confirm
    }

    Image {
        objectName: "trashedPicture"
        visible: root.isAttachment && root.attachment.picture !== ""
        anchors {
            left: parent.left
            right: parent.right
            top: restoreHolder.bottom
            bottom: attachmentSize.top
            margins: Theme.space5
        }
        source: visible ? root.attachment.picture : ""
        fillMode: Image.PreserveAspectFit
        asynchronous: true
    }
    Text {
        id: attachmentSize

        objectName: "trashedAttachment"
        visible: root.isAttachment
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: Theme.space6
        }
        text: visible ? qsTr("%1, %2").arg(Vault.trashedTitle(root.location)).arg(
                            root.attachment.size) : ""
        textFormat: Text.PlainText
        color: Theme.textMuted
        font.family: Theme.fontFamily
        font.pixelSize: Theme.textMd
    }

    ScrollView {
        visible: root.location !== "" && !root.isAttachment
        anchors {
            left: parent.left
            right: parent.right
            top: restoreHolder.bottom
            bottom: parent.bottom
            margins: Theme.space5
        }
        clip: true

        TextArea {
            objectName: "trashedText"
            text: root.location !== "" ? Vault.trashedText(root.location) : ""
            readOnly: true
            selectByMouse: true
            wrapMode: TextEdit.Wrap
            color: Theme.text
            selectionColor: Theme.tint(Theme.accent, 0.35)
            selectedTextColor: Theme.text
            font.family: Theme.monoFontFamily
            font.pixelSize: Theme.textMd
            Accessible.name: qsTr("The note's text")
            background: Rectangle {
                radius: Theme.radiusMd
                color: Theme.surfaceAlt
            }
        }
    }
}
