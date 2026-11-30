pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick
import QtQuick.Controls

/// Under a note: the open to-dos in other notes that link to it, to tick here, the other lines
/// that link to it, and the notes that name it without a link. Each opens its note, and each
/// list folds under its heading.
Column {
    id: root

    /// Put away, as while one section of the note is focused on.
    property bool putAway: false

    visible: !putAway && Vault.backlinks.toDos + Vault.backlinks.linked + Vault.backlinks.unlinked
             > 0
    spacing: Theme.space2

    // Folds the list under it, open to begin with. One with nothing under it does not fold.
    component Heading: AbstractButton {
        id: heading

        property bool open: true
        property bool folds: true

        // Sized by what it says: a bare AbstractButton has no size of its own on older Qt.
        implicitWidth: implicitContentWidth + leftPadding + rightPadding
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        topPadding: Theme.space5
        bottomPadding: Theme.space2
        enabled: folds
        hoverEnabled: true
        focusPolicy: Qt.NoFocus
        Accessible.name: text
        Accessible.checkable: folds
        Accessible.checked: open
        onClicked: open = !open

        HoverHandler {
            enabled: heading.folds
            cursorShape: Qt.PointingHandCursor
        }

        contentItem: Row {
            spacing: Theme.space2

            Glyph {
                anchors.verticalCenter: parent.verticalCenter
                visible: heading.folds
                name: heading.open ? "chevron-down" : "chevron-right"
                color: heading.hovered ? Theme.textMuted : Theme.textFaint
                stroke: Theme.smallGlyphStroke
                implicitWidth: Theme.smallGlyphSize
                implicitHeight: Theme.smallGlyphSize
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: heading.text
                color: heading.hovered ? Theme.textMuted : Theme.textFaint
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textXs
                font.weight: Theme.weightBold
                font.capitalization: Font.AllUppercase
                font.letterSpacing: 0.6
            }
        }
        background: null
    }

    component Entry: AbstractButton {
        id: entry

        required property string path
        required property string title
        required property string excerpt
        required property bool mention
        required property string task

        width: root.width
        height: content.implicitHeight + 2 * Theme.space3
        hoverEnabled: true
        Accessible.name: title
        onClicked: Vault.current = path

        HoverHandler {
            cursorShape: Qt.PointingHandCursor
        }
        background: Rectangle {
            radius: Theme.radiusMd
            color: entry.hovered ? Theme.surfaceAlt : Theme.surface
            border.color: Theme.hairline
        }

        contentItem: Column {
            id: content

            leftPadding: Theme.space4
            rightPadding: Theme.space4
            topPadding: Theme.space3
            spacing: Theme.space1

            Text {
                width: entry.width - 2 * Theme.space4
                text: entry.title
                elide: Text.ElideRight
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textMd
                font.weight: Theme.weightBold
            }
            Text {
                width: entry.width - 2 * Theme.space4
                visible: entry.excerpt !== ""
                text: entry.excerpt
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
                maximumLineCount: 3
                elide: Text.ElideRight
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textSm
            }
        }
    }

    // An open to-do elsewhere that links here: its box ticks it there, its words open it.
    component ToDoEntry: Rectangle {
        id: toDo

        required property string path
        required property string title
        required property string excerpt
        required property int line
        required property string task
        required property string due

        width: root.width
        height: Math.max(Theme.listRowHeight, words.implicitHeight + 2 * Theme.space3)
        radius: Theme.radiusMd
        color: rowHover.hovered ? Theme.surfaceAlt : Theme.surface
        border.color: Theme.hairline

        HoverHandler {
            id: rowHover
        }

        AbstractButton {
            id: box

            objectName: "linkedToDoBox"
            anchors {
                left: parent.left
                leftMargin: Theme.space4
                verticalCenter: parent.verticalCenter
            }
            width: Theme.textBase + Theme.space1
            height: width
            enabled: Vault.writable
            Accessible.name: qsTr("Done")
            Accessible.role: Accessible.CheckBox
            onClicked: Vault.setTaskDone(toDo.path, toDo.line, true, toDo.task)

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }
            background: Rectangle {
                radius: Theme.radiusSm
                color: box.hovered ? Theme.tint(Theme.accent, 0.25) : Theme.surface
                border.color: box.hovered ? Theme.accent : Theme.border
                border.width: 2
            }
        }
        AbstractButton {
            anchors {
                left: box.right
                leftMargin: Theme.space3
                right: parent.right
                rightMargin: Theme.space4
                top: parent.top
                bottom: parent.bottom
            }
            topPadding: Theme.space3
            bottomPadding: Theme.space3
            Accessible.name: toDo.excerpt
            onClicked: Vault.openAt(toDo.path, toDo.line)

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }
            background: null
            contentItem: Column {
                id: words

                spacing: Theme.space1

                Text {
                    width: parent.width
                    text: toDo.excerpt
                    textFormat: Text.PlainText
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.textMd
                }
                Text {
                    width: parent.width
                    text: toDo.due !== "" ? qsTr("%1, due %2").arg(toDo.title).arg(toDo.due) :
                                            toDo.title
                    elide: Text.ElideRight
                    color: Theme.textFaint
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.textSm
                }
            }
        }
    }

    Rectangle {
        width: root.width
        height: 1
        color: Theme.hairline
    }

    Heading {
        id: toDosHeading

        objectName: "linkedToDosHeading"
        visible: Vault.backlinks.toDos > 0
        text: Vault.backlinks.toDos === 1 ? qsTr("1 open to-do links here") : qsTr(
                                                "%1 open to-dos link here").arg(
                                                Vault.backlinks.toDos)
    }

    Repeater {
        model: Vault.backlinks

        delegate: Loader {
            id: toDoSlot

            required property var model
            required property string task

            active: task !== ""
            visible: active && toDosHeading.open
            sourceComponent: ToDoEntry {
                path: toDoSlot.model.path
                title: toDoSlot.model.title
                excerpt: toDoSlot.model.excerpt
                line: toDoSlot.model.line
                task: toDoSlot.model.task
                due: toDoSlot.model.due
            }
        }
    }

    Heading {
        id: linkedHeading

        objectName: "linkedHeading"
        folds: Vault.backlinks.linked > 0
        text: Vault.backlinks.linked === 0 ? qsTr("No links to this note") : Vault.backlinks.linked
                                             === 1 ? qsTr("1 link to this note") : qsTr(
                                                         "%1 links to this note").arg(
                                                         Vault.backlinks.linked)
    }

    Repeater {
        model: Vault.backlinks

        Entry {
            visible: !mention && task === "" && linkedHeading.open
        }
    }

    Heading {
        id: mentionedHeading

        objectName: "mentionedHeading"
        visible: Vault.backlinks.unlinked > 0
        text: qsTr("Mentioned without a link")
    }

    Repeater {
        model: Vault.backlinks

        Entry {
            visible: mention && mentionedHeading.open
        }
    }
}
