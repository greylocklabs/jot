pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick
import QtQuick.Controls

/// The middle column: a search box, the order, and the notes of the notebook or tag
/// chosen in the sidebar. Choosing a note shows it.
Rectangle {
    id: root

    /// The note whose title is being typed in its row, or empty.
    property string renamingPath

    /// Rename was chosen for a note the list does not show, so the editor's title takes it.
    signal titleEditRequested
    /// Past versions were asked for the note now shown.
    signal historyRequested
    /// Export was chosen from the note at `path`'s menu.
    signal exportRequested(string path)
    /// A note was chosen with a click, to read or write in.
    signal notePicked

    /// The notebook at `path` as the list names it, after its emoji if it has one.
    function notebookLabel(path) {
        const emoji = Vault.notebookEmoji[path] ?? ""
        return emoji !== "" ? emoji + " " + path : path
    }

    /// The notes chosen to move or change together, the one shown among them; empty for none.
    property var chosen: []

    /// Adds the note at `path` to those chosen, or takes it away; the note shown is chosen
    /// first, as the one already picked.
    function choose(path) {
        const from = chosen.length === 0 && Vault.current !== "" && Vault.current !== path
              && Vault.notes.rowOf(Vault.current) >= 0 ? [Vault.current] : chosen
        chosen = from.includes(path) ? from.filter(each => each !== path) : from.concat([path])
    }

    /// Chooses the notes from the one shown to the one at `index`, as Shift+click does.
    function chooseRange(index) {
        const at = Math.max(0, Vault.notes.rowOf(Vault.current))
        const found = chosen.slice()
        for (let row = Math.min(at, index); row <= Math.max(at, index); ++row) {
            const path = Vault.notes.pathAt(row)
            if (!found.includes(path))
                found.push(path)
        }
        chosen = found
    }

    /// Asks before the notes chosen go to the trash together.
    function askToTrashChosen() {
        const paths = chosen.slice()
        bulkTrash.ask(qsTr("Move %n notes to the trash?", "", paths.length), qsTr(
                          "Undo brings them all back."), qsTr("Move to trash"), () => {
                              Vault.trashAll(paths)
                              root.chosen = []
                          })
    }

    /// Chooses every note listed, as Ctrl+A does.
    function chooseAll() {
        const found = []
        for (let row = 0; row < list.count; ++row)
            found.push(Vault.notes.pathAt(row))
        chosen = found
    }

    // A list shown anew keeps only the chosen notes it still holds.
    Connections {
        target: Vault.notes
        function onModelReset() {
            root.chosen = root.chosen.filter(path => Vault.notes.rowOf(path) >= 0)
        }
    }

    /// Opens the menu of what can be done to the chosen notes, at `x`, `y` in `item`, offering
    /// only what applies to them.
    function showBulkMenu(item, x, y) {
        bulkMenu.notebooks = [""].concat(Vault.notebookPaths())
        const favorites = chosen.filter(each => Vault.isFavorite(each)).length
        bulkMenu.anyFavorite = favorites > 0
        bulkMenu.allFavorite = favorites === chosen.length
        bulkMenu.removable = Vault.removableTags(chosen)
        bulkMenu.popup(item, x, y)
    }

    /// Opens the menu of what can be done with the note at `path`, at `x`, `y` in `item`.
    /// The point is given rather than read from the cursor, which Wayland does not share.
    function showMenu(path, item, x, y) {
        // On one of several chosen, what can be done to them all.
        if (chosen.length > 1 && chosen.includes(path)) {
            showBulkMenu(item, x, y)
            return
        }
        noteMenu.path = path
        noteMenu.folder = Vault.notebookOf(path)
        noteMenu.notebooks = [""].concat(Vault.notebookPaths())
        noteMenu.favorite = Vault.isFavorite(path)
        noteMenu.popup(item, x, y)
    }

    /// Renames the note at `path` in its row, showing it; one the list does not hold is renamed
    /// in the editor's title instead.
    function rename(path) {
        Vault.current = path
        const row = Vault.notes.rowOf(path)
        if (row < 0 || !Vault.writable) {
            root.titleEditRequested()
            return
        }
        list.currentIndex = row
        list.positionViewAtIndex(row, ListView.Contain)
        renamingPath = path
    }

    // A note opened from anywhere else, as a link or the switcher, is shown in the list too;
    // an edit, rename or reload of the note shown leaves the list as it is.
    property bool revealing: false

    Connections {
        target: Vault
        function onOpening() {
            root.revealing = true
        }
        function onCurrentChanged() {
            if (!root.revealing)
                return
            root.revealing = false
            Vault.revealCurrent()
            Qt.callLater(() => {
                const row = Vault.notes.rowOf(Vault.current)
                if (row >= 0)
                    list.positionViewAtIndex(row, ListView.Contain)
            })
        }
    }

    /// Puts the cursor in the search box.
    function focusSearch() {
        search.forceActiveFocus()
        search.selectAll()
    }

    /// Esc in the list, to go out to the sidebar.
    signal leftList

    /// Puts the keyboard in the list of notes.
    function focusList() {
        list.forceActiveFocus()
    }

    /// Shows the next, previous, first or last note, by KeyRouter's action id.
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

    /// Asks before the note at `path` goes to the trash.
    function askToTrash(path) {
        trashConfirm.askForNote(path)
    }

    color: Theme.bg

    Column {
        id: header

        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
            margins: Theme.space4
        }
        spacing: Theme.space3

        Field {
            id: search

            width: parent.width
            placeholderText: Vault.notes.favorites ? qsTr("Search favorites") : Vault.notes.tag
                                                     !== "" ? qsTr("Search #%1").arg(
                                                                  Vault.notes.tag) :
                                                              Vault.notes.notebook !== "" ? qsTr(
                                                                                                "Search %1").arg(
                                                                                                Vault.notes.notebook) :
                                                                                            qsTr("Search notes")
            /// Puts the suggestion at `index` in place of the word it finishes.
            function suggest(index) {
                const item = completions.items[index]
                // Through the query, so the box keeps following it.
                Vault.notes.query = item.search
                cursorPosition = item.cursor
                // A key goes on to its values.
                completions.items = Vault.searchSuggestions(text, cursorPosition)
                completions.highlighted = -1
            }

            text: Vault.notes.query
            onTextEdited: {
                Vault.notes.query = text
                completions.items = Vault.searchSuggestions(text, cursorPosition)
                completions.highlighted = -1
            }
            onActiveFocusChanged: {
                if (!activeFocus)
                    completions.items = []
            }
            /// Moves through the suggestions by `step`.
            function choose(step) {
                completions.highlighted = Math.max(0, Math.min(completions.items.length - 1,
                                                               completions.highlighted + step))
            }

            // While it offers something, the arrows move through it, Tab takes the one chosen or
            // the first, and Return the one chosen. Otherwise Down and Return go to the notes,
            // keeping what was found, as Enter after a search in vi.
            Keys.onUpPressed: event => {
                event.accepted = completions.visible
                if (completions.visible)
                    choose(-1)
            }
            Keys.onDownPressed: completions.visible ? choose(1) : list.forceActiveFocus()
            Keys.onTabPressed: event => {
                event.accepted = completions.visible
                if (completions.visible)
                    suggest(Math.max(0, completions.highlighted))
            }
            Keys.onReturnPressed: completions.highlighted >= 0 && completions.visible ? suggest(
                                                                                            completions.highlighted) :
                                                                                        list.forceActiveFocus(
                                                                                            )
            Keys.onEnterPressed: completions.highlighted >= 0 && completions.visible ? suggest(
                                                                                           completions.highlighted) :
                                                                                       list.forceActiveFocus(
                                                                                           )
            Keys.onEscapePressed: {
                // The suggestions go first, then the search.
                if (completions.visible) {
                    completions.items = []
                    return
                }
                text = ""
                Vault.notes.query = ""
                // In vi mode, Escape also gives the keys back to the list.
                if (Settings.viMode)
                    list.forceActiveFocus()
            }

            SuggestionPopup {
                id: completions

                objectName: "searchCompletions"
                wanted: search.activeFocus
                onPicked: index => search.suggest(index)
            }
        }
        // What the search cannot read, and why, as it is typed.
        Text {
            objectName: "searchProblems"
            width: parent.width
            visible: Vault.notes.problems.length > 0
            text: Vault.notes.problems.map(problem => qsTr("%1: %2").arg(Vault.notes.query.substr(
                                                                             problem.start,
                                                                             problem.length)).arg(
                                                          problem.message)).join("\n")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: Theme.danger
            font.family: Theme.fontFamily
            font.pixelSize: Theme.textSm
        }

        Item {
            width: parent.width
            height: order.height

            Text {
                anchors.verticalCenter: parent.verticalCenter
                // A search that found more than it lists says so.
                text: Vault.notes.limited ? qsTr("%L1+ notes").arg(Vault.notes.count) : Vault.notes.count
                                            === 1 ? qsTr("1 note") : qsTr("%1 notes").arg(
                                                        Vault.notes.count)
                color: Theme.textFaint
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textSm
                font.weight: Theme.weightStrong
            }
            Row {
                id: order

                readonly property bool reversed: Vault.notes.order.startsWith("-")
                readonly property string by: reversed ? Vault.notes.order.slice(1) :
                                                        Vault.notes.order

                // Titles go A to Z, and times newest first, unless turned round.
                readonly property bool ascending: (by === "title") !== reversed
                readonly property string direction: ({
                                                         "updated": [qsTr("Newest changes first"),
                                                             qsTr("Oldest changes first")],
                                                         "created": [qsTr("Newest first"), qsTr(
                                                                 "Oldest first")],
                                                         "title": [qsTr("A to Z"), qsTr("Z to A")]
                                                     })[by][reversed ? 1 : 0]

                anchors.right: parent.right
                // Favorites keep the order given, so there is no sort to choose.
                visible: Vault.notes.query === "" && !Vault.notes.favorites
                spacing: Theme.space1

                Dropdown {
                    anchors.verticalCenter: parent.verticalCenter
                    minimumWidth: 140
                    model: [
                        {
                            "id": "updated",
                            "name": qsTr("Recently changed")
                        },
                        {
                            "id": "created",
                            "name": qsTr("Recently made")
                        },
                        {
                            "id": "title",
                            "name": qsTr("By title")
                        }
                    ].concat(Vault.notebookSort !== "" ? [
                                                             {
                                                                 "id": "",
                                                                 "name": qsTr("Use the default")
                                                             }
                                                         ] : [])
                    currentValue: order.by
                    // In a notebook, the notebook keeps it; elsewhere it is the default. The way
                    // round stays as it was.
                    onActivated: value => Vault.chooseSort(value !== "" && order.reversed ? "-"
                                                                                            + value : value)
                }
                IconButton {
                    id: direction

                    objectName: "sortDirection"
                    anchors.verticalCenter: parent.verticalCenter
                    glyph: order.ascending ? "arrow-up" : "arrow-down"
                    danger: false
                    Accessible.name: qsTr("Sort order: %1").arg(order.direction)
                    onClicked: Vault.chooseSort(order.reversed ? order.by : "-" + order.by)

                    Loader {
                        active: direction.hovered

                        sourceComponent: Tip {
                            parent: direction
                            visible: !direction.pressed
                            text: order.direction
                            delay: Theme.durSlow * 2
                            closePolicy: Popup.NoAutoClose
                        }
                    }
                }
            }
        }
    }

    // How many notes are chosen to change together, what can be done to them, and a way to let
    // them go, at the bottom of the window.
    ChoiceToast {
        id: choiceToast

        objectName: "choiceToast"
        wanted: root.chosen.length > 1 && root.visible
        what: qsTr("%n notes chosen", "", root.chosen.length)
        onCleared: root.chosen = []
        onActionsRequested: button => root.showBulkMenu(button, 0, 0)
    }

    ListView {
        id: list

        Keys.onPressed: event => {
            // The Menu key, or Shift+F10, opens the selected note's menu.
            const menu = event.key === Qt.Key_Menu || (event.key === Qt.Key_F10 && (event.modifiers
                                                                                    & Qt.ShiftModifier))
            if (menu && currentItem) {
                root.showMenu(Vault.notes.pathAt(currentIndex), currentItem, Theme.space5,
                              currentItem.height / 2)
                event.accepted = true
            } else if (event.key === Qt.Key_Escape && event.modifiers === Qt.NoModifier) {
                // Escape lets go of the notes chosen first, then of the list.
                if (root.chosen.length > 0)
                    root.chosen = []
                else
                    root.leftList()
                event.accepted = true
            } else if (event.key === Qt.Key_A && event.modifiers === Qt.ControlModifier) {
                root.chooseAll()
                event.accepted = true
            } else if (event.key === Qt.Key_V && event.modifiers === Qt.NoModifier
                       && Settings.viMode && currentItem) {
                // Vi's v chooses the note under the cursor, or lets it go.
                root.choose(Vault.notes.pathAt(currentIndex))
                event.accepted = true
            } else if (event.key === Qt.Key_Delete && root.chosen.length > 1 && Vault.writable) {
                root.askToTrashChosen()
                event.accepted = true
            } else if (event.key === Qt.Key_Delete && currentItem && Vault.writable) {
                // Delete asks first, as the menu's Move to trash does.
                trashConfirm.askForNote(Vault.notes.pathAt(currentIndex))
                event.accepted = true
            }
        }

        anchors {
            left: parent.left
            right: parent.right
            top: header.bottom
            bottom: parent.bottom
            topMargin: Theme.space3
        }
        clip: true
        model: Vault.notes
        currentIndex: Vault.notes.rowOf(Vault.current)
        keyNavigationEnabled: true
        onCurrentIndexChanged: {
            if (activeFocus && currentIndex >= 0)
                Vault.current = Vault.notes.pathAt(currentIndex)
        }
        ScrollBar.vertical: ScrollBar {}

        delegate: AbstractButton {
            id: note

            required property int index
            required property string path
            required property string title
            required property string notebook
            required property date modified
            required property string snippet
            required property string type
            /// How the note's type looks, or nothing when it has none the vault knows.
            readonly property var look: type !== "" ? Vault.typeLooks[type.trim().toLowerCase()]
                                                      ?? null : null
            readonly property bool selected: Vault.current === path
            /// Among the notes chosen to change together.
            readonly property bool chosen: root.chosen.length > 1 && root.chosen.includes(path)
            /// The keys held when it was pressed, which choose rather than open.
            property int pressedWith: Qt.NoModifier
            readonly property bool renaming: root.renamingPath !== "" && root.renamingPath === path

            width: ListView.view.width
            height: card.implicitHeight + Theme.space2
            hoverEnabled: true
            Accessible.name: title

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }
            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: eventPoint => root.showMenu(note.path, note, eventPoint.position.x,
                                                      eventPoint.position.y)
            }
            // The middle button, or Alt with a click, opens the note in a tab of its own.
            TapHandler {
                acceptedButtons: Qt.MiddleButton
                onTapped: Vault.openInNewTab(note.path)
            }
            TapHandler {
                acceptedModifiers: Qt.AltModifier
                onTapped: Vault.openInNewTab(note.path)
            }
            // Only to see the keys held: Ctrl chooses one more, Shift a run of them.
            TapHandler {
                grabPermissions: PointerHandler.ApprovesTakeOverByAnything
                onPressedChanged: if (pressed)
                                      note.pressedWith = point.modifiers
            }

            // A note drags onto a notebook in the sidebar to move there.
            // The row itself floats under the pointer while it drags: a picture of it is
            // taken as the drag starts, held where it was grabbed.
            DragHandler {
                id: noteDrag
                target: null
                enabled: Vault.writable
                onActiveChanged: {
                    if (!active) {
                        note.Drag.active = false
                        return
                    }
                    const grabbed = centroid.pressPosition
                    note.grabToImage(result => {
                        if (!noteDrag.active)
                            return
                        note.Drag.imageSource = result.url
                        note.Drag.hotSpot = grabbed
                        note.Drag.active = true
                    })
                }
            }
            // In Favorites, a favorite dropped on another takes its place in their order.
            DropArea {
                id: reorder
                anchors.fill: parent
                keys: ["application/x-jot-note"]
                enabled: Vault.writable && Vault.notes.favorites && Vault.notes.query === ""
                onDropped: drop => {
                    // Only one at a time takes a place in their order.
                    const dropped = drop.getDataAsString("application/x-jot-note")
                    if (!dropped.includes("\n"))
                        Vault.moveFavorite(dropped, note.index)
                    drop.accept(Qt.MoveAction)
                }
            }
            Rectangle {
                width: parent.width - 2 * Theme.space3
                x: Theme.space3
                height: 2
                visible: reorder.containsDrag
                color: Theme.accent
            }
            Drag.dragType: Drag.Automatic
            Drag.supportedActions: Qt.MoveAction
            // Several chosen drag together, one path to a line.
            Drag.mimeData: ({
                                "application/x-jot-note": note.chosen ? root.chosen.join("\n") :
                                                                        note.path
                            })
            onClicked: {
                if (note.pressedWith & Qt.ControlModifier) {
                    root.choose(path)
                    return
                }
                if (note.pressedWith & Qt.ShiftModifier) {
                    root.chooseRange(index)
                    return
                }
                if (note.pressedWith & Qt.AltModifier)
                    return
                root.chosen = []
                Vault.current = path
                list.currentIndex = index
                root.notePicked()
            }
            onDoubleClicked: {
                if (Vault.writable)
                    root.rename(path)
            }

            background: Rectangle {
                anchors.fill: parent
                anchors.leftMargin: Theme.space3
                anchors.rightMargin: Theme.space3
                radius: Theme.radiusMd
                color: note.selected || note.chosen ? Theme.tint(Theme.accent, 0.18) : note.hovered
                                                      ? Theme.surfaceAlt : Theme.bg
                border.width: note.chosen ? 1 : 0
                border.color: Theme.tint(Theme.accent, 0.6)
            }

            contentItem: Column {
                id: card

                leftPadding: Theme.space5
                rightPadding: Theme.space5
                topPadding: Theme.space3
                bottomPadding: Theme.space3
                spacing: Theme.space1

                Row {
                    spacing: Theme.space2

                    Glyph {
                        id: typeGlyph

                        objectName: "noteTypeGlyph"
                        anchors.verticalCenter: parent.verticalCenter
                        visible: note.look !== null
                        name: note.look?.icon || "note"
                        color: AppTheme.typeColor(note.look?.color ?? "")
                        stroke: Theme.smallGlyphStroke
                        implicitWidth: Theme.smallGlyphSize
                        implicitHeight: Theme.smallGlyphSize
                        Accessible.name: note.look?.name ?? ""
                    }
                    Text {
                        id: noteTitle

                        width: note.width - card.leftPadding - card.rightPadding - (
                                   typeGlyph.visible ? typeGlyph.width + parent.spacing : 0)
                        text: note.title
                        elide: Text.ElideRight
                        // Hidden under the name being typed, which takes its place.
                        color: note.renaming ? "transparent" : Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textBase
                        font.weight: note.selected ? Theme.weightBold : Theme.weightStrong

                        // Typing a new title where it was: Return or leaving keeps it, Escape
                        // does not.
                        Loader {
                            anchors {
                                fill: parent
                                leftMargin: -Theme.space2
                                topMargin: -Theme.space1
                                bottomMargin: -Theme.space1
                            }
                            active: note.renaming
                            sourceComponent: Field {
                                property bool done: false

                                function finish(keep) {
                                    if (done)
                                        return
                                    done = true
                                    if (keep && text.trim() !== "" && text !== note.title) {
                                        Vault.current = note.path
                                        Vault.renameCurrent(text)
                                    }
                                    root.renamingPath = ""
                                }

                                objectName: "noteName"
                                text: note.title
                                topPadding: 0
                                bottomPadding: 0
                                leftPadding: Theme.space2
                                font.pixelSize: Theme.textBase
                                font.weight: Theme.weightBold
                                Accessible.name: qsTr("Title of %1").arg(note.title)
                                background: Rectangle {
                                    radius: Theme.radiusSm
                                    color: Theme.surface
                                    border.width: 1
                                    border.color: Theme.accent
                                }
                                Component.onCompleted: {
                                    forceActiveFocus()
                                    selectAll()
                                }
                                onAccepted: finish(true)
                                onActiveFocusChanged: {
                                    if (!activeFocus)
                                        finish(true)
                                }
                                Keys.onEscapePressed: finish(false)
                            }
                        }
                    }
                }
                Text {
                    width: note.width - card.leftPadding - card.rightPadding
                    visible: note.snippet !== ""
                    text: note.snippet.replace(/<mark>/g, "<b>").replace(/<\/mark>/g, "</b>")
                    textFormat: Text.StyledText
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.textSm
                }
                Text {
                    width: note.width - card.leftPadding - card.rightPadding
                    text: (note.notebook !== "" && note.notebook !== Vault.notes.notebook
                           ? root.notebookLabel(note.notebook) + ", " : "")
                          + note.modified.toLocaleDateString(Qt.locale(), Locale.ShortFormat)
                    elide: Text.ElideRight
                    color: Theme.textFaint
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.textXs
                }
            }
        }

        // Below what the search found, the notes in the trash it also finds, marked as there.
        // One column of both groups, the to-dos a search finds and the notes in the trash; a
        // column inside the footer is not laid out again as its rows come and go.
        footer: Column {
            id: groups

            readonly property bool toDosShown: Vault.notes.query !== "" && Vault.searchTasks.count
                                               > 0

            width: ListView.view.width

            Text {
                objectName: "searchLimited"
                visible: Vault.notes.limited
                x: Theme.space5
                width: parent.width - 2 * Theme.space5
                topPadding: Theme.space3
                wrapMode: Text.Wrap
                text: qsTr(
                          "Only the first %L1 notes are listed. Narrow the search to find the rest.").arg(
                          Vault.notes.count)
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textSm
            }
            Item {
                width: 1
                height: Theme.space3
                visible: groups.toDosShown
            }
            Text {
                objectName: "searchToDos"
                x: Theme.space5
                visible: groups.toDosShown
                height: Theme.listRowHeight
                verticalAlignment: Text.AlignVCenter
                text: qsTr("To-dos")
                color: Theme.textFaint
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textXs
                font.weight: Theme.weightBold
                font.capitalization: Font.AllUppercase
                font.letterSpacing: 0.6
            }
            Repeater {
                model: groups.toDosShown ? Vault.searchTasks : null

                AbstractButton {
                    id: found

                    required property string path
                    required property string title
                    required property string note
                    required property int line
                    required property string due
                    required property bool overdue
                    required property bool done

                    objectName: "searchToDo"
                    width: parent.width
                    height: foundLines.implicitHeight + 2 * Theme.space3
                    hoverEnabled: true
                    Accessible.name: title
                    onClicked: Vault.openAt(path, line)

                    HoverHandler {
                        cursorShape: Qt.PointingHandCursor
                    }
                    background: Rectangle {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.space3
                        anchors.rightMargin: Theme.space3
                        radius: Theme.radiusMd
                        color: found.hovered ? Theme.surfaceAlt : Theme.bg
                    }
                    contentItem: Item {
                        CheckBox {
                            id: tick

                            objectName: "searchToDoBox"
                            x: Theme.space5
                            y: Theme.space3
                            implicitHeight: Theme.textBase + Theme.space1
                            checkable: false
                            checked: found.done
                            enabled: Vault.writable
                            Accessible.name: qsTr("Done")
                            onClicked: Vault.setTaskDone(found.path, found.line, !found.done)
                        }
                        Column {
                            id: foundLines

                            anchors {
                                left: tick.right
                                right: parent.right
                                leftMargin: Theme.space3
                                rightMargin: Theme.space5
                                verticalCenter: parent.verticalCenter
                            }
                            spacing: Theme.space1

                            Text {
                                width: parent.width
                                text: found.title
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                color: found.done ? Theme.textFaint : Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.textBase
                                font.strikeout: found.done
                            }
                            Text {
                                width: parent.width
                                text: found.due !== "" ? qsTr("%1, %2").arg(found.note).arg(
                                                             found.due) : found.note
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                color: found.overdue ? Theme.danger : Theme.textFaint
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.textXs
                            }
                        }
                    }
                }
            }
            Item {
                width: 1
                height: Theme.space3
                visible: Vault.trashHits.count > 0
            }
            Row {
                x: Theme.space5
                visible: Vault.trashHits.count > 0
                height: Theme.listRowHeight
                spacing: Theme.space2

                Glyph {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.smallGlyphSize
                    height: Theme.smallGlyphSize
                    name: "trash"
                    color: Theme.textFaint
                    stroke: Theme.smallGlyphStroke
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("In the trash")
                    color: Theme.textFaint
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.textXs
                    font.weight: Theme.weightBold
                    font.capitalization: Font.AllUppercase
                    font.letterSpacing: 0.6
                }
            }
            Repeater {
                model: Vault.trashHits

                AbstractButton {
                    id: hit

                    required property string title
                    required property string folder
                    required property string deleted
                    required property string location

                    objectName: "trashHit"
                    width: parent.width
                    height: hitLines.implicitHeight + 2 * Theme.space3
                    hoverEnabled: true
                    Accessible.name: qsTr("%1, in the trash").arg(title)
                    onClicked: Vault.showTrashed(location)

                    background: Rectangle {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.space3
                        anchors.rightMargin: Theme.space3
                        radius: Theme.radiusMd
                        color: hit.hovered ? Theme.surfaceAlt : Theme.bg
                    }
                    contentItem: Item {
                        Column {
                            id: hitLines

                            anchors {
                                left: parent.left
                                right: parent.right
                                leftMargin: Theme.space5
                                rightMargin: Theme.space5
                                verticalCenter: parent.verticalCenter
                            }
                            spacing: Theme.space1

                            Text {
                                width: parent.width
                                text: hit.title
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.textBase
                                font.weight: Theme.weightStrong
                            }
                            Text {
                                width: parent.width
                                text: hit.folder !== "" ? qsTr("%1, deleted %2").arg(hit.folder).arg(
                                                              hit.deleted) : qsTr("Deleted %1").arg(
                                                              hit.deleted)
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                color: Theme.textFaint
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.textXs
                            }
                        }
                    }
                }
            }
        }

        Text {
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.space6
            visible: list.count === 0 && Vault.trashHits.count === 0 && (Vault.notes.query === ""
                                                                         || Vault.searchTasks.count
                                                                         === 0)
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: Vault.notes.query !== "" ? qsTr("Nothing matches.") : qsTr("No notes here yet.")
            color: Theme.textFaint
            font.family: Theme.fontFamily
            font.pixelSize: Theme.textMd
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

    MenuCard {
        id: noteMenu

        property string path
        property var notebooks: []
        property bool favorite: false
        property string folder

        MenuEntry {
            text: qsTr("Open")
            onTriggered: Vault.current = noteMenu.path
        }
        MenuEntry {
            text: qsTr("Open in a new tab")
            onTriggered: Vault.openInNewTab(noteMenu.path)
        }
        MenuEntry {
            text: qsTr("Rename")
            enabled: Vault.writable
            onTriggered: root.rename(noteMenu.path)
        }
        MenuCard {
            id: moveMenu

            title: qsTr("Move to")
            enabled: Vault.writable

            Instantiator {
                model: noteMenu.notebooks

                MenuEntry {
                    required property string modelData
                    text: modelData === "" ? qsTr("Top of the vault") : root.notebookLabel(
                                                 modelData)
                    enabled: modelData !== noteMenu.folder
                    onTriggered: Vault.moveNoteTo(noteMenu.path, modelData)
                }
                onObjectAdded: (index, object) => moveMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => moveMenu.removeItem(object)
            }
        }
        MenuEntry {
            objectName: "favoriteNote"
            text: noteMenu.favorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
            enabled: Vault.writable
            onTriggered: Vault.setFavorite(noteMenu.path, !noteMenu.favorite)
        }
        MenuEntry {
            objectName: "hideNote"
            text: qsTr("Hide this note")
            enabled: Vault.writable
            onTriggered: Vault.setHidden(noteMenu.path, true)
        }
        MenuEntry {
            objectName: "ignoreNote"
            text: qsTr("Ignore this note")
            enabled: Vault.writable
            onTriggered: Vault.ignoreNote(noteMenu.path)
        }
        MenuEntry {
            text: qsTr("Copy link")
            onTriggered: Support.copyText(Vault.linkTo(noteMenu.path))
        }
        MenuEntry {
            text: qsTr("Show in Files")
            onTriggered: Vault.showInFiles(noteMenu.path)
        }
        MenuEntry {
            text: qsTr("Export...")
            visible: noteMenu.path.endsWith(".md")
            height: visible ? implicitHeight : 0
            onTriggered: root.exportRequested(noteMenu.path)
        }
        MenuEntry {
            objectName: "newSchemaForNote"
            text: qsTr("New schema for this file")
            visible: Vault.takesSchema(noteMenu.path)
            height: visible ? implicitHeight : 0
            enabled: Vault.writable
            onTriggered: Vault.newSchemaFor(noteMenu.path)
        }
        MenuEntry {
            text: qsTr("Past versions...")
            onTriggered: {
                Vault.current = noteMenu.path
                root.historyRequested()
            }
        }
        MenuSeparator {
            contentItem: Rectangle {
                implicitHeight: 1
                color: Theme.border
            }
        }
        MenuEntry {
            text: qsTr("Move to trash...")
            enabled: Vault.writable
            onTriggered: trashConfirm.askForNote(noteMenu.path)
        }
    }

    TrashConfirm {
        id: trashConfirm
    }

    // What can be done to several notes chosen together, each as one step to undo.
    MenuCard {
        id: bulkMenu

        objectName: "bulkMenu"
        property var notebooks: []
        /// Whether any, or all, of the chosen notes are favorites, as it opened.
        property bool anyFavorite: false
        property bool allFavorite: false
        /// The front matter tags the chosen notes have, which Remove a tag can take away.
        property var removable: []

        MenuEntry {
            enabled: false
            text: qsTr("%n notes chosen", "", root.chosen.length)
        }
        MenuCard {
            id: bulkMoveMenu

            title: qsTr("Move to")
            enabled: Vault.writable

            Instantiator {
                model: bulkMenu.notebooks

                MenuEntry {
                    required property string modelData
                    text: modelData === "" ? qsTr("Top of the vault") : root.notebookLabel(
                                                 modelData)
                    onTriggered: Vault.moveAll(root.chosen, modelData)
                }
                onObjectAdded: (index, object) => bulkMoveMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => bulkMoveMenu.removeItem(object)
            }
        }
        MenuEntry {
            objectName: "bulkAddFavorites"
            text: qsTr("Add to favorites")
            enabled: Vault.writable && !bulkMenu.allFavorite
            onTriggered: Vault.setFavoriteAll(root.chosen, true)
        }
        MenuEntry {
            objectName: "bulkRemoveFavorites"
            text: qsTr("Remove from favorites")
            enabled: Vault.writable && bulkMenu.anyFavorite
            onTriggered: Vault.setFavoriteAll(root.chosen, false)
        }
        MenuCard {
            id: addTagMenu

            title: qsTr("Add a tag")
            enabled: Vault.writable

            MenuEntry {
                text: qsTr("New tag...")
                onTriggered: tagPrompt.open()
            }
            Instantiator {
                model: Vault.tags

                MenuEntry {
                    required property string modelData
                    text: "#" + modelData
                    onTriggered: Vault.tagAll(root.chosen, modelData, true)
                }
                onObjectAdded: (index, object) => addTagMenu.insertItem(index + 1, object)
                onObjectRemoved: (index, object) => addTagMenu.removeItem(object)
            }
        }
        MenuCard {
            id: removeTagMenu

            title: qsTr("Remove a tag")
            enabled: Vault.writable && bulkMenu.removable.length > 0

            Instantiator {
                model: bulkMenu.removable

                MenuEntry {
                    required property string modelData
                    text: "#" + modelData
                    onTriggered: Vault.tagAll(root.chosen, modelData, false)
                }
                onObjectAdded: (index, object) => removeTagMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => removeTagMenu.removeItem(object)
            }
        }
        MenuEntry {
            text: qsTr("Hide them")
            enabled: Vault.writable
            onTriggered: {
                Vault.setHiddenAll(root.chosen, true)
                root.chosen = []
            }
        }
        MenuSeparator {
            contentItem: Rectangle {
                implicitHeight: 1
                color: Theme.border
            }
        }
        MenuEntry {
            text: qsTr("Move to trash...")
            enabled: Vault.writable
            onTriggered: root.askToTrashChosen()
        }
    }

    ConfirmDialog {
        id: bulkTrash
    }

    // The name of a tag to give the notes chosen, one not used yet.
    Popup {
        id: tagPrompt

        anchors.centerIn: Overlay.overlay
        width: Theme.searchWidth
        padding: Theme.space4
        modal: true
        focus: true
        onOpened: {
            tagField.text = ""
            tagField.forceActiveFocus()
        }

        Overlay.modal: Scrim {}

        background: Rectangle {
            radius: Theme.radiusXl
            color: Theme.surface
            border.color: Theme.border
        }
        contentItem: Field {
            id: tagField

            objectName: "bulkTagField"
            placeholderText: qsTr("A tag for the notes chosen, as #rope")
            onAccepted: {
                if (text.trim() !== "")
                    Vault.tagAll(root.chosen, text, true)
                tagPrompt.close()
            }
        }
    }
}
