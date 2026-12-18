import Jot.Ui
import QtQuick
import QtQuick.Controls

/// Says what was just done, at the bottom of the window, with Undo to take it back, as Callie's
/// does. It goes after a few seconds.
Popup {
    id: root

    property string what

    function show(text) {
        what = text
        open()
        hide.restart()
    }

    parent: Overlay.overlay
    x: parent ? (parent.width - width) / 2 : 0
    y: parent ? parent.height - height - Theme.space6 : 0
    padding: Theme.space2
    leftPadding: Theme.space5
    modal: false
    focus: false
    closePolicy: Popup.NoAutoClose

    Timer {
        id: hide
        interval: 6000
        onTriggered: root.close()
    }

    background: Rectangle {
        radius: height / 2
        color: Theme.surfaceAlt
        border.color: Theme.border

        SoftShadow {
            anchors.fill: parent
            radius: parent.radius
        }
    }

    contentItem: Row {
        spacing: Theme.space3

        Text {
            objectName: "noticeText"
            anchors.verticalCenter: parent.verticalCenter
            text: root.what
            textFormat: Text.PlainText
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.textMd
            font.weight: Theme.weightStrong
        }
        PillButton {
            objectName: "noticeUndo"
            anchors.verticalCenter: parent.verticalCenter
            label: qsTr("Undo")
            onClicked: {
                Vault.undo()
                root.close()
            }
        }
        CloseButton {
            anchors.verticalCenter: parent.verticalCenter
            tip: ""
            Accessible.name: qsTr("Dismiss")
            onClicked: root.close()
        }
    }
}
