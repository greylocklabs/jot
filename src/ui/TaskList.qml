pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick
import QtQuick.Controls

/// The middle column when Tasks is chosen: the to-dos due today, coming up, with no day, or
/// all of them, narrowed to a label or a tag. Ticking one changes its note; choosing one opens
/// it there.
Rectangle {
    id: root

    /// `words`, and the shortcut for `id` after them when it has one, as chosen in Settings.
    function withKey(words, id) {
        void shortcuts.actions
        const key = shortcuts.keyText(id)
        return key === "" ? words : qsTr("%1 (%2)").arg(words).arg(key)
    }

    KeyRouter {
        id: shortcuts
    }

    /// The + was pressed, to add a to-do.
    signal addRequested
    /// A to-do was chosen with a click, opening its note.
    signal taskPicked
    /// Esc in the list, to go out to the sidebar.
    signal leftList

    /// Puts the keyboard in the list of to-dos, on the first if none is chosen.
    function focusList() {
        list.forceActiveFocus()
        if (list.currentIndex < 0 && list.count > 0)
            list.currentIndex = 0
    }

    /// Shows the note `path` in its notebook, as if picked there, with the cursor on `line`.
    function goToNote(path, line) {
        Vault.dropTag()
        Vault.showingTasks = false
        Vault.showingTrash = false
        Vault.notes.tag = ""
        Vault.notes.notebook = Vault.notebookOf(path)
        Vault.openAt(path, line)
    }

    function showMenu(row, x, y) {
        taskMenu.path = row.path
        taskMenu.line = row.line
        taskMenu.wording = row.wording
        taskMenu.words = row.words
        taskMenu.done = row.done
        taskMenu.cancelled = row.cancelled
        taskMenu.priority = row.priority
        taskMenu.popup(row, x, y)
    }

    /// Moves to the next, previous, first or last to-do and opens its note there, by
    /// KeyRouter's action id.
    function step(id) {
        if (list.count === 0)
            return
        list.forceActiveFocus()
        if (id === "firstNote" || list.currentIndex < 0)
            list.currentIndex = 0
        else if (id === "lastNote")
            list.currentIndex = list.count - 1
        else if (id === "nextNote")
            list.incrementCurrentIndex()
        else
            list.decrementCurrentIndex()
    }

    color: Theme.bg

    Column {
        id: listHeader

        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
            margins: Theme.space5
        }
        spacing: Theme.space3

        // The views as a switch with full labels, with short ones when the column is narrow,
        // or as a menu when even those do not fit.
        Item {
            id: viewsRow

            readonly property var views: ["today", "upcoming", "anytime", "all", "done", "cancelled",
                "inbox"]
            readonly property var options: [
                {
                    "label": qsTr("Today"),
                    "short": qsTr("Today"),
                    "tip": qsTr("Overdue, and due today")
                },
                {
                    "label": qsTr("Upcoming"),
                    "short": qsTr("Soon"),
                    "tip": qsTr("Due after today, soonest first")
                },
                {
                    "label": qsTr("Anytime"),
                    "short": qsTr("Any"),
                    "tip": qsTr("Not due on any day")
                },
                {
                    "label": qsTr("All"),
                    "short": qsTr("All"),
                    "tip": qsTr("Everything left to do")
                },
                {
                    "label": qsTr("Done"),
                    "short": qsTr("Done"),
                    "tip": qsTr("Ticked off, most recently first")
                },
                {
                    "label": qsTr("Cancelled"),
                    "short": qsTr("Cancelled"),
                    "tip": qsTr("Not to be done, most recently cancelled first")
                },
                {
                    "label": qsTr("Inbox"),
                    "short": qsTr("Inbox"),
                    "tip": qsTr("Added with quick add, and not yet sorted into notes")
                }
            ]
            readonly property int current: Math.max(0, views.indexOf(Vault.tasks.view))
            readonly property real room: width - (addTask.visible ? addTask.width + Theme.space3 :
                                                                    0)

            width: parent.width
            height: Math.max(viewSwitch.height, addTask.height)

            ModeSwitch {
                id: viewSwitch

                objectName: "taskViews"
                anchors.verticalCenter: parent.verticalCenter
                visible: implicitWidth <= viewsRow.room
                options: viewsRow.options
                current: viewsRow.current
                onPicked: index => Vault.tasks.view = viewsRow.views[index]
            }
            ModeSwitch {
                id: shortSwitch

                objectName: "taskViewsShort"
                anchors.verticalCenter: parent.verticalCenter
                visible: !viewSwitch.visible && implicitWidth <= viewsRow.room
                options: viewsRow.options.map(option => ({
                    "label": option.short,
                    "tip": option.label + ": " + option.tip
                }))
                current: viewsRow.current
                onPicked: index => Vault.tasks.view = viewsRow.views[index]
            }
            Dropdown {
                id: viewsMenu

                objectName: "taskViewsMenu"
                anchors.verticalCenter: parent.verticalCenter
                visible: !viewSwitch.visible && !shortSwitch.visible
                minimumWidth: 0
                maximumWidth: viewsRow.room
                model: viewsRow.views.map((view, index) => ({
                    "id": view,
                    "name": viewsRow.options[index].label
                }))
                currentValue: viewsRow.views[viewsRow.current]
                onActivated: value => Vault.tasks.view = value
            }
            StickerButton {
                id: addTask

                objectName: "addTask"
                anchors.verticalCenter: parent.verticalCenter
                x: (viewSwitch.visible ? viewSwitch.width : shortSwitch.visible ? shortSwitch.width :
                                                                                  viewsMenu.width)
                   + Theme.space3
                visible: Vault.writable
                glyph: "plus"
                Accessible.name: qsTr("Add a to-do")
                tip: root.withKey(qsTr("Add a to-do"), "quickAdd")
                onClicked: root.addRequested()
            }
        }

        Row {
            width: parent.width
            spacing: Theme.space3

            Text {
                width: Math.min(implicitWidth, parent.width - priorityFilter.width - parent.spacing
                                - (taskFilter.visible ? taskFilter.width + parent.spacing : 0))
                anchors.verticalCenter: parent.verticalCenter
                elide: Text.ElideRight
                text: {
                    const count = Vault.tasks.count
                    if (count === 0)
                        return qsTr("Nothing here.")
                    if (Vault.tasks.view === "done")
                        return count === 1 ? qsTr("1 done") : qsTr("%1 done").arg(count)
                    if (Vault.tasks.view === "cancelled")
                        return count === 1 ? qsTr("1 cancelled") : qsTr("%1 cancelled").arg(count)
                    return count === 1 ? qsTr("1 thing to do") : qsTr("%1 things to do").arg(count)
                }
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textMd
                font.weight: Theme.weightStrong
            }
            // What the list is narrowed to, with a way to see it all again.
            PillButton {
                id: taskFilter

                objectName: "taskFilter"
                anchors.verticalCenter: parent.verticalCenter
                visible: Vault.tasks.tag !== ""
                label: "#" + Vault.tasks.tag
                selected: true
                tip: qsTr("Show to-dos with any tag again")
                Accessible.name: qsTr("Show to-dos with any tag again")
                onClicked: Vault.tasks.tag = ""
            }
            // Only the to-dos of one priority, or of none.
            Dropdown {
                id: priorityFilter

                objectName: "priorityFilter"
                anchors.verticalCenter: parent.verticalCenter
                minimumWidth: 0
                model: [-1, 1, 2, 3, 4, 0].map(priority => ({
                    "id": priority,
                    "name": priority < 0 ? qsTr("Any priority") : Vault.priorityName(priority)
                }))
                currentValue: Vault.tasks.priority
                Accessible.name: qsTr("Priority")
                onActivated: value => Vault.tasks.priority = value
            }
        }
    }

    ListView {
        id: list

        objectName: "taskRows"
        anchors {
            left: parent.left
            right: parent.right
            top: listHeader.bottom
            bottom: parent.bottom
            topMargin: Theme.space3
        }
        clip: true
        model: Vault.tasks
        spacing: Theme.space1
        keyNavigationEnabled: true
        currentIndex: -1
        Keys.onEscapePressed: root.leftList()
        ScrollBar.vertical: ScrollBar {}

        section.property: "group"
        section.criteria: ViewSection.FullString
        section.delegate: Item {
            required property string section

            width: ListView.view.width
            // Ordered other than by day, the list has no headings.
            height: section !== "" ? heading.implicitHeight : 0
            visible: section !== ""

            Text {
                id: heading

                width: parent.width
                leftPadding: Theme.space5
                topPadding: Theme.space4
                bottomPadding: Theme.space1
                text: parent.section
                elide: Text.ElideRight
                color: Theme.textFaint
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textXs
                font.weight: Theme.weightBold
                font.capitalization: Font.AllUppercase
            }
        }

        delegate: AbstractButton {
            id: item

            required property string path
            required property string title
            required property var tags
            required property string note
            required property int line
            required property string due
            required property bool overdue
            required property bool repeats
            required property bool done
            required property bool cancelled
            required property int priority
            required property string wording
            required property string words

            width: ListView.view.width
            height: Math.max(Theme.listRowHeight, rowWords.implicitHeight + 2 * Theme.space2)
            hoverEnabled: true
            Accessible.name: title
            onClicked: {
                Vault.openAt(path, line)
                root.taskPicked()
            }
            // Moved to with the keyboard, it opens its note there as a click does, and the keys
            // stay in the list to move on.
            ListView.onIsCurrentItemChanged: {
                if (!ListView.isCurrentItem || !ListView.view.activeFocus)
                    return
                Vault.openAt(path, line)
                ListView.view.forceActiveFocus()
            }
            // A double-click sets its day and repeat, as Ctrl+Shift+D does in the note.
            onDoubleClicked: {
                if (!Vault.writable || done)
                    return
                root.schedule(path, line, wording)
            }

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }
            TapHandler {
                acceptedButtons: Qt.RightButton
                // At the click, which Wayland does not share as a cursor position.
                onTapped: eventPoint => root.showMenu(item, eventPoint.position.x,
                                                      eventPoint.position.y)
            }

            background: Rectangle {
                anchors.fill: parent
                anchors.leftMargin: Theme.space3
                anchors.rightMargin: Theme.space3
                radius: Theme.radiusSm
                color: item.ListView.isCurrentItem && list.activeFocus ? Theme.tint(Theme.accent,
                                                                                    0.18) : item.hovered
                                                                         ? Theme.surfaceAlt :
                                                                           Theme.bg
            }

            contentItem: Item {
                AbstractButton {
                    id: box

                    objectName: "taskBox"

                    x: Theme.space5
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.textBase + Theme.space1
                    height: width
                    enabled: Vault.writable
                    Accessible.name: qsTr("Done")
                    Accessible.role: Accessible.CheckBox
                    Accessible.checked: item.done
                    // Unticked in Done, it is open again, and so is a cancelled one.
                    onClicked: {
                        if (item.cancelled)
                            Vault.setTaskCancelled(item.path, item.line)
                        else
                            Vault.setTaskDone(item.path, item.line, !item.done)
                    }

                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: item.done ? (box.hovered ? Theme.tint(Theme.accent, 0.6) :
                                                          Theme.accent) : box.hovered ? Theme.tint(
                                                                                            Theme.accent,
                                                                                            0.25) : Theme.surface
                        border.color: box.hovered || item.done ? Theme.accent : Theme.border
                        border.width: 2

                        Glyph {
                            anchors.centerIn: parent
                            width: parent.width - Theme.space2
                            height: width
                            visible: item.done
                            // A cancelled one is crossed out rather than ticked.
                            name: item.cancelled ? "minimize" : "check"
                            color: Theme.accentText
                        }
                    }
                }
                Column {
                    id: rowWords

                    anchors {
                        left: box.right
                        leftMargin: Theme.space4
                        right: flag.left
                        rightMargin: Theme.space3
                        verticalCenter: parent.verticalCenter
                    }
                    spacing: Theme.space1

                    Text {
                        width: parent.width
                        text: item.title
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        color: item.done ? Theme.textMuted : Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textBase
                        font.weight: Theme.weightStrong
                        font.strikeout: item.cancelled
                    }
                    // Where it is written, unless the heading says so, whether it repeats, and its
                    // tags as chips after that, those that do not fit as one "+ N more".
                    Row {
                        id: whereRow

                        /// How many tags fit beside the note's name.
                        readonly property int fitting: Vault.tasks.tagsThatFit(item.tags, width - (
                                                                                   where.visible
                                                                                   ? where.width
                                                                                     + spacing : 0),
                                                                               chipFont.font,
                                                                               Theme.space2,
                                                                               spacing)

                        width: parent.width
                        visible: where.text !== "" || item.tags.length > 0
                        spacing: Theme.space2

                        FontMetrics {
                            id: chipFont
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textXs
                            font.weight: Theme.weightBold
                        }
                        Text {
                            id: where

                            anchors.verticalCenter: parent.verticalCenter
                            // A long note's name gives way to a "+ N more" chip, so it never
                            // runs past the row.
                            width: Math.min(implicitWidth, whereRow.width - (item.tags.length > 0
                                                                             ? Vault.tasks.chipWidth(
                                                                                   Vault.tasks.moreTags(
                                                                                       item.tags.length),
                                                                                   chipFont.font,
                                                                                   Theme.space2)
                                                                               + whereRow.spacing :
                                                                               0))
                            visible: text !== ""
                            text: [item.repeats ? "🔁" : "", item.note !== "" && item.note
                                !== item.ListView.section ? item.note : ""].filter(part => part
                                                                                           !== "").join(
                                "  ")
                            elide: Text.ElideRight
                            color: Theme.textFaint
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textSm
                        }
                        Repeater {
                            model: item.tags.slice(0, whereRow.fitting)

                            AbstractButton {
                                id: chip

                                required property string modelData

                                objectName: "tagChip"
                                // A chip made again as the list changes is briefly without a row.
                                anchors.verticalCenter: parent ? parent.verticalCenter : undefined
                                leftPadding: Theme.space2
                                rightPadding: Theme.space2
                                focusPolicy: Qt.NoFocus
                                Accessible.name: qsTr("Show #%1").arg(modelData)
                                onClicked: Vault.shownTag = modelData

                                HoverHandler {
                                    cursorShape: Qt.PointingHandCursor
                                }
                                contentItem: Text {
                                    text: chip.modelData
                                    color: Theme.accent
                                    font: chipFont.font
                                }
                                background: Rectangle {
                                    radius: height / 2
                                    color: Theme.tint(Theme.accent, chip.hovered ? 0.28 : 0.16)
                                }
                            }
                        }
                        Label {
                            objectName: "moreTags"
                            anchors.verticalCenter: parent.verticalCenter
                            visible: whereRow.fitting < item.tags.length
                            leftPadding: Theme.space2
                            rightPadding: Theme.space2
                            text: Vault.tasks.moreTags(item.tags.length - whereRow.fitting)
                            color: Theme.textMuted
                            font: chipFont.font
                            background: Rectangle {
                                radius: height / 2
                                color: Theme.surfaceAlt
                            }

                            HoverHandler {
                                id: moreHover
                            }
                            ToolTip.visible: moreHover.hovered
                            ToolTip.text: item.tags.slice(whereRow.fitting).map(tag => "#"
                                                                                       + tag).join(
                                              ", ")
                        }
                    }
                }
                // Its priority, flagged in the priority's color.
                Glyph {
                    id: flag

                    objectName: "priorityFlag"
                    anchors {
                        right: dueLabel.visible ? dueLabel.left : parent.right
                        rightMargin: dueLabel.visible ? Theme.space2 : Theme.space5
                        verticalCenter: parent.verticalCenter
                    }
                    width: item.priority > 0 && !item.done ? Theme.smallGlyphSize : 0
                    height: Theme.smallGlyphSize
                    visible: width > 0
                    name: "flag"
                    color: AppTheme.priorityColor(item.priority)
                }
                Text {
                    id: dueLabel

                    anchors {
                        right: parent.right
                        rightMargin: Theme.space5
                        verticalCenter: parent.verticalCenter
                    }
                    visible: item.due !== ""
                    text: item.due
                    color: item.overdue ? Theme.danger : Theme.textFaint
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.textSm
                    font.weight: item.overdue ? Theme.weightBold : Theme.weightStrong
                }
            }
        }
    }

    Rectangle {
        anchors {
            top: parent.top
            bottom: parent.bottom
            right: parent.right
        }
        width: 1
        color: Theme.hairline
    }

    function schedule(path, line, wording) {
        scheduler.path = path
        scheduler.line = line
        scheduler.written = wording
        scheduler.openFor(wording)
    }

    MenuCard {
        id: taskMenu

        objectName: "taskMenu"
        /// The to-do it is for.
        property string path
        property int line
        property string wording
        /// Its words, without the markers.
        property string words
        property bool done
        property bool cancelled
        property int priority

        MenuEntry {
            objectName: "taskGoToNote"
            text: qsTr("Go to the note")
            onTriggered: root.goToNote(taskMenu.path, taskMenu.line)
        }
        MenuEntry {
            objectName: "taskTick"
            text: taskMenu.done ? qsTr("Untick") : qsTr("Tick")
            enabled: Vault.writable
            onTriggered: Vault.setTaskDone(taskMenu.path, taskMenu.line, !taskMenu.done,
                                           taskMenu.wording)
        }
        MenuEntry {
            objectName: "taskCancel"
            text: taskMenu.cancelled ? qsTr("Open again") : qsTr("Cancel")
            enabled: Vault.writable && (taskMenu.cancelled || !taskMenu.done)
            onTriggered: Vault.setTaskCancelled(taskMenu.path, taskMenu.line, taskMenu.wording)
        }
        MenuEntry {
            text: qsTr("Set date and repeat...")
            enabled: Vault.writable && !taskMenu.done
            onTriggered: root.schedule(taskMenu.path, taskMenu.line, taskMenu.wording)
        }
        MenuCard {
            id: priorityMenu

            title: qsTr("Priority")
            enabled: Vault.writable

            Instantiator {
                model: [1, 2, 3, 4, 0]

                MenuEntry {
                    required property int modelData
                    objectName: "taskPriority" + modelData
                    text: Vault.priorityName(modelData)
                    enabled: modelData !== taskMenu.priority
                    onTriggered: Vault.setTaskPriority(taskMenu.path, taskMenu.line,
                                                       taskMenu.wording, modelData)
                }
                onObjectAdded: (index, object) => priorityMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => priorityMenu.removeItem(object)
            }
        }
        MenuEntry {
            text: qsTr("Copy text")
            onTriggered: Support.copyText(taskMenu.words)
        }
        MenuSeparator {
            contentItem: Rectangle {
                implicitHeight: 1
                color: Theme.border
            }
        }
        MenuEntry {
            objectName: "taskDelete"
            text: qsTr("Delete the to-do")
            enabled: Vault.writable
            onTriggered: Vault.deleteTask(taskMenu.path, taskMenu.line, taskMenu.wording)
        }
    }

    // The day popup for a to-do double-clicked in the list, which writes to its note.
    TaskSchedule {
        id: scheduler

        objectName: "taskListSchedule"
        /// The to-do it is for: where it is, and its words as written.
        property string path
        property int line
        property string written

        parent: Overlay.overlay
        onChosen: line => {
            Vault.setTaskText(path, scheduler.line, written, line)
        }
    }
}
