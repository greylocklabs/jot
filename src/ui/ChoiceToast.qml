import Jot.Ui
import QtQuick
import QtQuick.Controls

/// Says how many notes or notebooks are chosen to change together, at the bottom of the window,
/// with what can be done to them and an X to let them go. It shows while there are two or more.
Popup {
    id: root

    /// What it says, as "3 notes chosen".
    property string what
    /// Whether to show; it opens and closes with this.
    property bool wanted: false

    /// What can be done to them all was asked for, by the button that asks.
    signal actionsRequested(Item button)
    /// Let them all go.
    signal cleared

    parent: Overlay.overlay
    x: parent ? (parent.width - width) / 2 : 0
    y: parent ? parent.height - height - Theme.space6 : 0
    padding: Theme.space2
    leftPadding: Theme.space5
    modal: false
    focus: false
    closePolicy: Popup.NoAutoClose
    visible: wanted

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
            objectName: "choiceCount"
            anchors.verticalCenter: parent.verticalCenter
            text: root.what
            textFormat: Text.PlainText
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.textMd
            font.weight: Theme.weightStrong
        }
        PillButton {
            id: actions

            objectName: "choiceActions"
            anchors.verticalCenter: parent.verticalCenter
            label: qsTr("Change...")
            onClicked: root.actionsRequested(actions)
        }
        IconButton {
            objectName: "choiceClear"
            anchors.verticalCenter: parent.verticalCenter
            glyph: "close"
            danger: false
            round: true
            Accessible.name: qsTr("Let them go")
            onClicked: root.cleared()
        }
    }
}
