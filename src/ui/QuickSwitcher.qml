pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick
import QtQuick.Controls

/// Finds a note by typing a few letters of its title, an alias or its path, as Ctrl+P
/// does in many editors. Enter opens the one highlighted.
Popup {
    id: root

    /// Picking a note to move text to, rather than going to one; the note being edited is left
    /// out, and a new note can be named.
    property bool picking: false

    /// A note was picked to move text to: `path`, or a new one titled `title` when `path` is
    /// empty.
    signal picked(string path, string title)

    /// Opens to pick a note to move text to.
    function pick() {
        picking = true
        Vault.switcher.excluded = Vault.current
        open()
    }

    function choose(row) {
        const path = Vault.switcher.pathAt(row)
        if (picking) {
            if (path === "" || path === Vault.current)
                return
            picked(path, "")
            close()
            return
        }
        if (path !== "") {
            Vault.notes.notebook = ""
            Vault.notes.query = ""
            Vault.current = path
        }
        close()
    }

    /// Return: the note highlighted, or when picking with no note to pick or with Ctrl, a new one.
    function accept(modifiers) {
        if (picking && (results.count === 0 || modifiers & Qt.ControlModifier))
            chooseNew()
        else
            choose(results.currentIndex)
    }

    /// Picks a new note titled as typed.
    function chooseNew() {
        const title = input.text.trim()
        if (!picking || title === "")
            return
        picked("", title)
        close()
    }

    x: (parent ? parent.width - width : 0) / 2
    y: AppTheme.titleBarHeight + Theme.space6
    width: Math.min(parent ? parent.width - 2 * Theme.space6 : 0, Theme.searchWidth)
    padding: Theme.space3
    modal: true
    focus: true
    onClosed: {
        picking = false
        Vault.switcher.excluded = ""
    }
    onOpened: {
        input.text = ""
        Vault.switcher.query = ""
        input.forceActiveFocus()
    }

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
        spacing: Theme.space3

        Row {
            width: parent.width
            spacing: Theme.space2

            Field {
                id: input

                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - closeButton.width - parent.spacing
                placeholderText: root.picking ? qsTr("Move to a note, or name a new one") : qsTr(
                                                    "Go to a note")
                onTextEdited: {
                    Vault.switcher.query = text
                    results.currentIndex = 0
                }
                Keys.onDownPressed: results.incrementCurrentIndex()
                Keys.onUpPressed: results.decrementCurrentIndex()
                Keys.onReturnPressed: event => root.accept(event.modifiers)
                Keys.onEnterPressed: event => root.accept(event.modifiers)
            }
            CloseButton {
                id: closeButton
                anchors.verticalCenter: parent.verticalCenter
                onClicked: root.close()
            }
        }

        ListView {
            id: results

            width: parent.width
            height: Math.min(contentHeight, Theme.listRowHeight * 12)
            clip: true
            model: Vault.switcher
            currentIndex: 0

            delegate: SwitcherRow {
                required property int index
                required property string title
                required property string notebook
                required property string alias

                width: ListView.view.width
                current: ListView.isCurrentItem
                text: alias !== "" ? qsTr("%1 (%2)").arg(title).arg(alias) : title
                detail: notebook
                onClicked: root.choose(index)
            }
        }

        SwitcherRow {
            objectName: "switcherNewNote"
            visible: root.picking && input.text.trim() !== ""
            width: parent.width
            text: qsTr("New note \"%1\"").arg(input.text.trim())
            detail: results.count === 0 ? qsTr("Return") : qsTr("Ctrl+Return")
            onClicked: root.chooseNew()
        }
        CheckBox {
            objectName: "switcherLeaveLink"
            visible: root.picking
            leftPadding: Theme.space4
            text: qsTr("Leave a link where the text was")
            checked: Settings.moveLeavesLink
            onToggled: Settings.moveLeavesLink = checked
        }
        Text {
            visible: results.count === 0 && !root.picking
            leftPadding: Theme.space4
            bottomPadding: Theme.space2
            text: qsTr("No note matches.")
            color: Theme.textFaint
            font.family: Theme.fontFamily
            font.pixelSize: Theme.textMd
        }
    }
}
