pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick
import QtQuick.Controls

/// The notebooks and the tags below them, each as a tree that folds. Choosing either fills
/// the note list. Notes and notebooks dropped on a notebook move into it; a notebook is
/// renamed by double-clicking it.
Rectangle {
    id: root

    /// The notebook whose name is being typed, or "".
    property string renamingPath
    /// The task view shown before Inbox, which Tasks goes back to.
    property string viewBeforeInbox: "today"

    /// A note was made from a notebook's menu, and is shown; its title should take the typing.
    signal noteMade
    /// Import from Joplin was chosen for the notebook at `folder`.
    signal joplinImportRequested(string folder)
    signal todoistImportRequested
    /// A notebook, tag, Tasks or Trash opened from the keyboard, so its list takes the keys.
    signal entered

    /// Makes a notebook at the top of the vault, ready to name.
    function newNotebook() {
        root.renamingPath = Vault.newNotebook()
    }

    /// The rows the keyboard moves through, top to bottom: Tasks, Favorites, notebooks, tags and
    /// Trash.
    function rows() {
        const found = []
        const walk = item => {
            for (const child of item.children) {
                if (child.isSidebarRow === true && child.visible)
                    found.push(child)
                else
                    walk(child)
            }
        }
        walk(root)
        // The trash sits at the foot, below everything that scrolls.
        const trash = found.indexOf(trashEntry)
        if (trash >= 0)
            found.push(found.splice(trash, 1)[0])
        return found
    }

    /// Whether the keyboard is on one of the sidebar's rows.
    function hasKeys() {
        return rows().some(row => row.activeFocus)
    }

    /// Puts the keyboard on the row shown, or the first.
    function focusRows() {
        const all = rows()
        const shown = all.find(row => row.selected) ?? all[0]
        if (shown)
            shown.forceActiveFocus()
    }

    /// Moves the keyboard to the next, previous, first or last row, by KeyRouter's action id.
    function step(id) {
        const all = rows()
        if (all.length === 0)
            return
        let at = all.findIndex(row => row.activeFocus)
        if (id === "firstNote" || at < 0)
            at = 0
        else if (id === "lastNote")
            at = all.length - 1
        else if (id === "nextNote")
            at = Math.min(at + 1, all.length - 1)
        else
            at = Math.max(at - 1, 0)
        all[at].forceActiveFocus()
    }

    /// The notebooks chosen to move or change together; empty for none.
    property var chosenNotebooks: []

    /// Adds the notebook at `path` to those chosen, or takes it away, as Ctrl+click does.
    function chooseNotebook(path) {
        chosenNotebooks = chosenNotebooks.includes(path) ? chosenNotebooks.filter(each => each
                                                                                          !== path) :
                                                           chosenNotebooks.concat([path])
    }

    /// Chooses the notebooks listed from the one shown to the one at `path`, as Shift+click.
    function chooseNotebooksTo(path) {
        const all = [""].concat(Vault.notebookPaths())
        const from = Math.max(0, all.indexOf(Vault.notes.notebook))
        const to = all.indexOf(path)
        const found = chosenNotebooks.slice()
        for (let at = Math.min(from, to); at <= Math.max(from, to); ++at) {
            if (all[at] !== "" && !found.includes(all[at]))
                found.push(all[at])
        }
        chosenNotebooks = found
    }

    /// Moves what was dropped, a note or a notebook, into the notebook at `path`.
    function dropInto(path, drop) {
        // Several, one to a line, move together as one step to undo.
        const format = drop.formats.includes("application/x-jot-note") ? "application/x-jot-note" :
                                                                         drop.formats.includes(
                                                                             "application/x-jot-notebook")
                                                                         ? "application/x-jot-notebook" :
                                                                           ""
        if (format !== "") {
            const paths = drop.getDataAsString(format).split("\n").filter(each => each !== "")
            if (paths.length > 1)
                Vault.moveAll(paths, path)
            else if (format === "application/x-jot-note")
                Vault.moveNoteTo(paths[0], path)
            else
                Vault.moveNotebook(paths[0], path)
            root.chosenNotebooks = []
        }
        drop.accept(Qt.MoveAction)
    }

    color: Theme.surface

    KeyRouter {
        id: shortcuts
    }

    // A section's heading, which folds its rows away on a click, as a notebook with children
    // does; each vault remembers which are folded on this computer.
    component Heading: AbstractButton {
        id: heading

        /// What remembers it folded: "notebooks" or "tags".
        required property string section
        readonly property bool folded: Vault.foldedSidebar.includes(section)

        implicitWidth: implicitContentWidth + leftPadding + rightPadding
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        leftPadding: Theme.space4
        topPadding: Theme.space5
        bottomPadding: Theme.space2
        hoverEnabled: true
        focusPolicy: Qt.NoFocus
        Accessible.name: text
        Accessible.checkable: true
        Accessible.checked: !folded
        onClicked: Vault.foldedSidebar = folded ? Vault.foldedSidebar.filter(each => each
                                                                                     !== section) :
                                                  Vault.foldedSidebar.concat([section])

        HoverHandler {
            cursorShape: Qt.PointingHandCursor
        }
        background: null
        contentItem: Row {
            spacing: Theme.space1

            Glyph {
                anchors.verticalCenter: parent.verticalCenter
                name: heading.folded ? "chevron-right" : "chevron-down"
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
    }

    /// A row's emoji and name, the emoji drawn on its own at AppTheme.emojiSize.
    component RowLabel: Item {
        id: rowLabel

        property string emoji
        property string text
        property bool selected
        /// Where the name starts, past the emoji and the room after it.
        readonly property real nameX: rowName.x

        implicitWidth: rowName.x + rowName.implicitWidth
        implicitHeight: Math.max(rowEmoji.implicitHeight, rowName.implicitHeight)

        Text {
            id: rowEmoji

            anchors.verticalCenter: parent.verticalCenter
            width: visible ? AppTheme.emojiBox : 0
            visible: rowLabel.emoji !== ""
            text: rowLabel.emoji
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: AppTheme.emojiSize
        }
        Text {
            id: rowName

            anchors {
                left: rowEmoji.right
                leftMargin: rowEmoji.visible ? Theme.space2 : 0
                right: parent.right
                verticalCenter: parent.verticalCenter
            }
            text: rowLabel.text
            elide: Text.ElideRight
            color: rowLabel.selected ? Theme.text : Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.textMd
            font.weight: rowLabel.selected ? Theme.weightBold : Theme.weightStrong
        }
    }

    component Entry: AbstractButton {
        id: row

        property bool selected: false
        /// Among the notebooks chosen to move or change together.
        property bool chosen: false
        property string label
        readonly property bool isSidebarRow: true

        height: Theme.listRowHeight
        hoverEnabled: true
        Accessible.name: label
        // Enter, or l in vi mode, opens the row and gives its list the keyboard.
        Keys.onReturnPressed: {
            row.clicked()
            root.entered()
        }
        Keys.onEnterPressed: {
            row.clicked()
            root.entered()
        }
        Keys.onPressed: event => {
            if (Settings.viMode && event.text === "l" && event.modifiers === Qt.NoModifier) {
                row.clicked()
                root.entered()
                event.accepted = true
            } else if (event.key === Qt.Key_Escape && event.modifiers === Qt.NoModifier
                       && root.chosenNotebooks.length > 0) {
                root.chosenNotebooks = []
                event.accepted = true
            }
        }

        HoverHandler {
            cursorShape: Qt.PointingHandCursor
        }
        background: Rectangle {
            anchors.fill: parent
            anchors.leftMargin: Theme.space3
            anchors.rightMargin: Theme.space3
            radius: Theme.radiusSm
            color: row.selected || row.chosen ? Theme.tint(Theme.accent, 0.18) : row.hovered
                                                ? Theme.surfaceAlt : "transparent"

            border.width: row.chosen || row.activeFocus ? 1 : 0
            border.color: row.chosen ? Theme.tint(Theme.accent, 0.6) : Theme.accent
        }
    }

    ScrollView {
        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
            bottom: trashEntry.top
        }
        contentWidth: availableWidth

        Column {
            width: parent.width
            // Room between the title bar and the first entry.
            topPadding: Theme.space3

            Entry {
                id: tasks

                width: root.width
                label: qsTr("Tasks")
                // The inbox's own view is Inbox's while that is listed.
                selected: Vault.showingTasks && Vault.tasks.tag === "" && (Vault.tasks.view
                                                                           !== "inbox" ||
                                                                           !inbox.visible)
                onClicked: {
                    Vault.showingTasks = true
                    Vault.tasks.tag = ""
                    if (Vault.tasks.view === "inbox")
                        Vault.tasks.view = root.viewBeforeInbox
                }

                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: eventPoint => {
                        viewMenu.view = "tasks"
                        viewMenu.popup(tasks, eventPoint.position.x, eventPoint.position.y)
                    }
                }

                contentItem: Item {
                    RowLabel {
                        anchors {
                            left: parent.left
                            // In line with the notebooks' names, past where their folds go.
                            leftMargin: Theme.space4 + Theme.smallGlyphSize + Theme.space3
                            verticalCenter: parent.verticalCenter
                        }
                        emoji: Vault.viewEmoji.tasks ?? ""
                        text: tasks.label
                        selected: tasks.selected
                    }
                    Text {
                        anchors {
                            right: parent.right
                            rightMargin: Theme.space5
                            verticalCenter: parent.verticalCenter
                        }
                        // What is due today or overdue, as the badge on a to-do app does.
                        visible: Vault.tasks.todayCount > 0
                        text: Vault.tasks.todayCount
                        color: Theme.accent
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textXs
                        font.weight: Theme.weightBold
                    }
                }
            }

            // The to-dos quick add put in the inbox note and that are still there, so they are not
            // lost among the views; listed only while there are some.
            Entry {
                id: inbox

                objectName: "inbox"
                width: root.width
                visible: Vault.tasks.inboxCount > 0
                label: qsTr("Inbox")
                selected: Vault.showingTasks && Vault.tasks.tag === "" && Vault.tasks.view
                          === "inbox"
                onClicked: {
                    if (Vault.tasks.view !== "inbox")
                        root.viewBeforeInbox = Vault.tasks.view
                    Vault.showingTasks = true
                    Vault.tasks.tag = ""
                    Vault.tasks.view = "inbox"
                }

                contentItem: Item {
                    RowLabel {
                        anchors {
                            left: parent.left
                            leftMargin: Theme.space4 + Theme.smallGlyphSize + Theme.space3
                            verticalCenter: parent.verticalCenter
                        }
                        text: inbox.label
                        selected: inbox.selected
                    }
                    Text {
                        anchors {
                            right: parent.right
                            rightMargin: Theme.space5
                            verticalCenter: parent.verticalCenter
                        }
                        text: Vault.tasks.inboxCount
                        color: Theme.textFaint
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textXs
                    }
                }
            }

            // The favorite notes, listed like a notebook's in the order given.
            Entry {
                id: favorites

                objectName: "favorites"
                width: root.width
                label: qsTr("Favorites")
                selected: !Vault.showingTasks && !Vault.showingTrash && Vault.shownTag === ""
                          && Vault.notes.favorites
                onClicked: {
                    Vault.dropTag()
                    Vault.showingTasks = false
                    Vault.showingTrash = false
                    Vault.notes.favorites = true
                }

                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: eventPoint => {
                        viewMenu.view = "favorites"
                        viewMenu.popup(favorites, eventPoint.position.x, eventPoint.position.y)
                    }
                }
                // A note dropped here becomes a favorite.
                DropArea {
                    id: dropFavorite
                    anchors.fill: parent
                    keys: ["application/x-jot-note"]
                    enabled: Vault.writable
                    onDropped: drop => {
                        Vault.setFavoriteAll(drop.getDataAsString("application/x-jot-note").split(
                                                 "\n").filter(each => each !== ""), true)
                        drop.accept(Qt.CopyAction)
                    }
                }

                contentItem: Item {
                    Rectangle {
                        anchors {
                            fill: parent
                            leftMargin: Theme.space3
                            rightMargin: Theme.space3
                        }
                        visible: dropFavorite.containsDrag
                        radius: Theme.radiusSm
                        color: "transparent"
                        border.color: Theme.accent
                        border.width: 2
                    }
                    RowLabel {
                        anchors {
                            left: parent.left
                            leftMargin: Theme.space4 + Theme.smallGlyphSize + Theme.space3
                            verticalCenter: parent.verticalCenter
                        }
                        emoji: Vault.viewEmoji.favorites ?? ""
                        text: favorites.label
                        selected: favorites.selected
                    }
                    Text {
                        anchors {
                            right: parent.right
                            rightMargin: Theme.space5
                            verticalCenter: parent.verticalCenter
                        }
                        visible: Vault.favorites.length > 0
                        text: Vault.favorites.length
                        color: Theme.textFaint
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textXs
                        font.weight: Theme.weightBold
                    }
                }
            }

            Item {
                width: root.width
                height: notebooksHeading.height

                Heading {
                    id: notebooksHeading

                    objectName: "notebooksHeading"
                    section: "notebooks"
                    text: qsTr("Notebooks")
                }
                AbstractButton {
                    id: addNotebook

                    objectName: "addNotebook"

                    anchors {
                        right: parent.right
                        rightMargin: Theme.space4
                        bottom: parent.bottom
                        bottomMargin: Theme.space1
                    }
                    width: Theme.listRowHeight - Theme.space2
                    height: width
                    visible: Vault.writable
                    focusPolicy: Qt.NoFocus
                    Accessible.name: qsTr("New notebook")
                    onClicked: root.newNotebook()

                    HoverHandler {
                        cursorShape: Qt.PointingHandCursor
                    }
                    background: Rectangle {
                        radius: Theme.radiusSm
                        color: addNotebook.hovered ? Theme.surfaceAlt : Theme.tint(Theme.surfaceAlt,
                                                                                   0)
                    }
                    contentItem: Item {
                        Glyph {
                            anchors.centerIn: parent
                            width: Theme.smallGlyphSize
                            height: Theme.smallGlyphSize
                            name: "plus"
                            color: addNotebook.hovered ? Theme.text : Theme.textFaint
                            stroke: Theme.smallGlyphStroke
                        }
                    }
                    Tip {
                        visible: addNotebook.hovered
                        text: {
                            void shortcuts.actions
                            const key = shortcuts.keyText("newNotebook")
                            return key === "" ? addNotebook.Accessible.name : qsTr("%1 (%2)").arg(
                                                    addNotebook.Accessible.name).arg(key)
                        }
                        delay: Theme.durSlow * 2
                    }
                }
            }

            Repeater {
                model: Vault.notebooks

                Entry {
                    id: notebook

                    required property string path
                    required property string name
                    required property int depth
                    required property bool hasChildren
                    required property bool expanded
                    required property int count

                    readonly property string emoji: Vault.notebookEmoji[path] ?? ""
                    readonly property bool renaming: root.renamingPath !== "" && root.renamingPath
                                                     === path

                    width: root.width
                    visible: !notebooksHeading.folded
                    chosen: root.chosenNotebooks.length > 1 && root.chosenNotebooks.includes(path)
                    label: name
                    selected: !Vault.showingTasks && !Vault.showingTrash && Vault.shownTag === ""
                              && Vault.notes.tag === "" && !Vault.notes.favorites
                              && Vault.notes.notebook === path
                    /// The keys held when it was pressed: Ctrl chooses one more, Shift a run.
                    property int pressedWith: Qt.NoModifier

                    onClicked: {
                        if (path !== "" && (pressedWith & Qt.ControlModifier)) {
                            if (root.chosenNotebooks.length === 0 && Vault.notes.notebook !== ""
                                    && Vault.notes.notebook !== path)
                                root.chosenNotebooks = [Vault.notes.notebook]
                            root.chooseNotebook(path)
                            // So Escape lets them go.
                            notebook.forceActiveFocus()
                            return
                        }
                        if (path !== "" && (pressedWith & Qt.ShiftModifier)) {
                            root.chooseNotebooksTo(path)
                            notebook.forceActiveFocus()
                            return
                        }
                        root.chosenNotebooks = []
                        Vault.dropTag()
                        Vault.showingTasks = false
                        Vault.showingTrash = false
                        Vault.notes.notebook = path
                    }
                    TapHandler {
                        grabPermissions: PointerHandler.ApprovesTakeOverByAnything
                        onPressedChanged: if (pressed)
                                              notebook.pressedWith = point.modifiers
                    }
                    TapHandler {
                        acceptedButtons: Qt.RightButton
                        // At the click, which Wayland does not share as a cursor position.
                        onTapped: eventPoint => {
                            // On one of several chosen, what can be done to them all.
                            if (notebook.chosen) {
                                notebooksMenu.notebooks = [""].concat(Vault.notebookPaths())
                                notebooksMenu.popup(notebook, eventPoint.position.x,
                                                    eventPoint.position.y)
                                return
                            }
                            notebookMenu.path = notebook.path
                            notebookMenu.templates = Vault.templates()
                            notebookMenu.popup(notebook, eventPoint.position.x,
                                               eventPoint.position.y)
                        }
                    }

                    // Delete on the notebook clicked asks before it goes to the trash.
                    Keys.onDeletePressed: event => {
                        if (notebook.path !== "" && Vault.writable && !notebook.renaming) {
                            trashConfirm.askForNotebook(notebook.path)
                            event.accepted = true
                        }
                    }

                    // "All notes" is the vault itself, which has no name to change.
                    onDoubleClicked: {
                        if (path !== "" && Vault.writable)
                            root.renamingPath = path
                    }

                    // A notebook drags onto another to go inside it.
                    // It floats under the pointer as a picture of the row, as notes do.
                    DragHandler {
                        id: notebookDrag
                        target: null
                        enabled: notebook.path !== "" && Vault.writable && !notebook.renaming
                        onActiveChanged: {
                            if (!active) {
                                notebook.Drag.active = false
                                return
                            }
                            const grabbed = centroid.pressPosition
                            notebook.grabToImage(result => {
                                if (!notebookDrag.active)
                                    return
                                notebook.Drag.imageSource = result.url
                                notebook.Drag.hotSpot = grabbed
                                notebook.Drag.active = true
                            })
                        }
                    }
                    Drag.dragType: Drag.Automatic
                    Drag.supportedActions: Qt.MoveAction
                    // Several chosen drag together, one path to a line.
                    Drag.mimeData: ({
                                        "application/x-jot-notebook": notebook.chosen
                                                                      ? root.chosenNotebooks.join(
                                                                            "\n") : notebook.path
                                    })

                    DropArea {
                        id: dropHere
                        anchors.fill: parent
                        keys: ["application/x-jot-note", "application/x-jot-notebook"]
                        enabled: Vault.writable
                        onDropped: drop => root.dropInto(notebook.path, drop)
                    }

                    Rectangle {
                        anchors {
                            fill: parent
                            leftMargin: Theme.space3
                            rightMargin: Theme.space3
                        }
                        visible: dropHere.containsDrag
                        radius: Theme.radiusSm
                        color: "transparent"
                        border.width: 2
                        border.color: Theme.accent
                    }

                    // Typing a new name, in the row's place and shape, its text where the name
                    // was: Return or leaving keeps it, Escape does not.
                    Loader {
                        anchors {
                            fill: parent
                            // Where the name is drawn, past its emoji, less the field's own padding.
                            leftMargin: notebook.contentItem.x + nameLabel.x + nameLabel.nameX
                                        - Theme.space2
                            rightMargin: Theme.space3
                            topMargin: Theme.space1
                            bottomMargin: Theme.space1
                        }
                        active: notebook.renaming
                        sourceComponent: Field {
                            id: nameField

                            property bool done: false

                            function finish(keep) {
                                if (done)
                                    return
                                done = true
                                if (keep && text.trim() !== "" && text !== notebook.name)
                                    Vault.renameNotebook(notebook.path, text)
                                root.renamingPath = ""
                            }

                            objectName: "notebookName"
                            text: notebook.name
                            topPadding: 0
                            bottomPadding: 0
                            leftPadding: Theme.space2
                            font.pixelSize: Theme.textMd
                            background: Rectangle {
                                radius: Theme.radiusSm
                                color: Theme.surface
                                border.width: 1
                                border.color: Theme.accent
                            }
                            Accessible.name: qsTr("Name of %1").arg(notebook.name)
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

                            // A press anywhere else keeps the name, though the click itself
                            // takes no focus, as on the sidebar's empty space.
                            Item {
                                parent: nameField.Window.window
                                        ? nameField.Window.window.contentItem : nameField
                                anchors.fill: parent
                                z: 1000

                                PointHandler {
                                    onActiveChanged: {
                                        if (!active)
                                            return
                                        const at = nameField.mapFromItem(null, point.scenePosition)
                                        if (!nameField.contains(at))
                                            nameField.finish(true)
                                    }
                                }
                            }
                        }
                    }

                    contentItem: Item {
                        AbstractButton {
                            id: fold

                            x: Theme.space4 + notebook.depth * AppTheme.treeIndent
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.smallGlyphSize + Theme.space3
                            height: parent.height
                            visible: notebook.hasChildren
                            Accessible.name: notebook.expanded ? qsTr("Fold %1").arg(notebook.name) :
                                                                 qsTr("Open %1").arg(notebook.name)
                            onClicked: Vault.notebooks.toggle(notebook.path)

                            contentItem: Glyph {
                                name: notebook.expanded ? "chevron-down" : "chevron-right"
                                color: Theme.textFaint
                                stroke: Theme.smallGlyphStroke
                                implicitWidth: Theme.smallGlyphSize
                                implicitHeight: Theme.smallGlyphSize
                            }
                        }
                        RowLabel {
                            id: nameLabel

                            anchors {
                                left: fold.right
                                right: countLabel.left
                                rightMargin: Theme.space3
                                verticalCenter: parent.verticalCenter
                            }
                            emoji: notebook.emoji
                            // Renaming, only the emoji stays, beside the name being typed.
                            text: notebook.renaming ? "" : notebook.name
                            selected: notebook.selected
                        }
                        Text {
                            id: countLabel

                            anchors {
                                right: parent.right
                                rightMargin: Theme.space5
                                verticalCenter: parent.verticalCenter
                            }
                            text: notebook.count
                            color: Theme.textFaint
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textXs
                            font.features: {
                                "tnum": 1
                            }
                        }
                    }
                }
            }

            Heading {
                id: tagsHeading

                objectName: "tagsHeading"
                visible: Vault.tagTree.count > 0
                section: "tags"
                text: qsTr("Tags")
            }

            // Nested tags fold as notebooks do.
            Repeater {
                model: Vault.tagTree

                Entry {
                    id: tagRow

                    required property string tag
                    required property string name
                    required property int depth
                    required property bool hasChildren
                    required property bool expanded
                    required property int count

                    width: root.width
                    visible: !tagsHeading.folded
                    label: "#" + tag
                    // In Tasks, a tag narrows the to-dos; elsewhere it lists its notes.
                    // A tag shows its notes and to-dos together; again, it goes back.
                    selected: Vault.shownTag === tag
                    onClicked: Vault.shownTag = Vault.shownTag === tag ? "" : tag

                    contentItem: Item {
                        AbstractButton {
                            id: tagFold

                            x: Theme.space4 + tagRow.depth * AppTheme.treeIndent
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.smallGlyphSize + Theme.space3
                            height: parent.height
                            visible: tagRow.hasChildren
                            Accessible.name: tagRow.expanded ? qsTr("Fold #%1").arg(tagRow.tag) :
                                                               qsTr("Open #%1").arg(tagRow.tag)
                            onClicked: Vault.tagTree.toggle(tagRow.tag)

                            contentItem: Glyph {
                                name: tagRow.expanded ? "chevron-down" : "chevron-right"
                                color: Theme.textFaint
                                stroke: Theme.smallGlyphStroke
                                implicitWidth: Theme.smallGlyphSize
                                implicitHeight: Theme.smallGlyphSize
                            }
                        }
                        Text {
                            anchors {
                                left: tagFold.right
                                right: tagCount.left
                                rightMargin: Theme.space3
                                verticalCenter: parent.verticalCenter
                            }
                            // A nested tag shows its last part, under the tag it is in.
                            text: "#" + tagRow.name
                            elide: Text.ElideRight
                            color: tagRow.selected ? Theme.text : Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textMd
                            font.weight: tagRow.selected ? Theme.weightBold : Theme.weightStrong
                        }
                        Text {
                            id: tagCount

                            anchors {
                                right: parent.right
                                rightMargin: Theme.space5
                                verticalCenter: parent.verticalCenter
                            }
                            text: tagRow.count
                            color: Theme.textFaint
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textXs
                            font.features: {
                                "tnum": 1
                            }
                        }
                    }
                }
            }
        }
    }

    // At the foot, below everything that scrolls.
    Entry {
        id: trashEntry

        objectName: "trashEntry"
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            bottomMargin: Theme.space3
        }
        label: qsTr("Trash")
        selected: Vault.showingTrash
        onClicked: Vault.showingTrash = true

        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: eventPoint => {
                viewMenu.view = "trash"
                viewMenu.popup(trashEntry, eventPoint.position.x, eventPoint.position.y)
            }
        }

        contentItem: Item {
            RowLabel {
                anchors {
                    left: parent.left
                    // In line with the notebooks' names, past where their folds go.
                    leftMargin: Theme.space4 + Theme.smallGlyphSize + Theme.space3
                    verticalCenter: parent.verticalCenter
                }
                emoji: Vault.viewEmoji.trash ?? ""
                text: trashEntry.label
                selected: trashEntry.selected
            }
        }
    }

    // For Tasks and Trash, which are no notebooks.
    MenuCard {
        id: viewMenu

        property string view

        MenuEntry {
            text: qsTr("Choose an emoji...")
            enabled: Vault.writable
            onTriggered: emojiPicker.chooseForView(viewMenu.view)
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

    // How many notebooks are chosen, what can be done to them, and a way to let them go.
    ChoiceToast {
        objectName: "notebookChoiceToast"
        wanted: root.chosenNotebooks.length > 1 && root.visible
        what: qsTr("%n notebooks chosen", "", root.chosenNotebooks.length)
        onCleared: root.chosenNotebooks = []
        onActionsRequested: button => {
            notebooksMenu.notebooks = [""].concat(Vault.notebookPaths())
            notebooksMenu.popup(button, 0, 0)
        }
    }

    // What can be done to several notebooks chosen together, each as one step to undo.
    MenuCard {
        id: notebooksMenu

        objectName: "notebooksMenu"
        property var notebooks: []

        MenuEntry {
            enabled: false
            text: qsTr("%n notebooks chosen", "", root.chosenNotebooks.length)
        }
        MenuCard {
            id: notebooksMoveMenu

            title: qsTr("Move into")
            enabled: Vault.writable

            Instantiator {
                model: notebooksMenu.notebooks

                MenuEntry {
                    required property string modelData
                    text: modelData === "" ? qsTr("Top of the vault") : modelData
                    // Never into one of them, or a notebook inside one.
                    enabled: !root.chosenNotebooks.some(each => modelData === each
                                                                || modelData.startsWith(each + "/"))
                    onTriggered: {
                        Vault.moveAll(root.chosenNotebooks, modelData)
                        root.chosenNotebooks = []
                    }
                }
                onObjectAdded: (index, object) => notebooksMoveMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => notebooksMoveMenu.removeItem(object)
            }
        }
        MenuEntry {
            text: qsTr("Hide them")
            enabled: Vault.writable
            onTriggered: {
                Vault.setHiddenAll(root.chosenNotebooks, true)
                root.chosenNotebooks = []
            }
        }
        MenuEntry {
            text: qsTr("Move to trash...")
            enabled: Vault.writable
            onTriggered: {
                const paths = root.chosenNotebooks.slice()
                notebooksTrash.ask(qsTr("Move %n notebooks to the trash?", "", paths.length), qsTr(
                                       "The notes in them go too. Undo brings them all back."), qsTr(
                                       "Move to trash"), () => {
                                           Vault.trashAll(paths)
                                           root.chosenNotebooks = []
                                       })
            }
        }
    }
    ConfirmDialog {
        id: notebooksTrash
    }

    MenuCard {
        id: notebookMenu

        /// The notebook it is for; "" is All notes, the vault itself.
        property string path
        /// The vault's templates, read as it opens.
        property var templates: []

        MenuEntry {
            text: qsTr("New note")
            enabled: Vault.writable
            onTriggered: {
                Vault.showingTasks = false
                Vault.showingTrash = false
                Vault.dropTag()
                Vault.notes.tag = ""
                Vault.notes.notebook = notebookMenu.path
                if (Vault.newNote() !== "")
                    root.noteMade()
            }
        }
        // A note made from one of the vault's templates, in this notebook.
        MenuCard {
            title: qsTr("New from template")
            enabled: Vault.writable && notebookMenu.templates.length > 0
            minimumWidth: 160

            Repeater {
                model: notebookMenu.templates

                MenuEntry {
                    required property var modelData
                    text: modelData.title
                    onTriggered: {
                        Vault.showingTasks = false
                        Vault.showingTrash = false
                        Vault.dropTag()
                        Vault.notes.tag = ""
                        Vault.notes.notebook = notebookMenu.path
                        if (Vault.newNoteFromTemplate(modelData.path) !== "")
                            root.noteMade()
                    }
                }
            }
        }
        // A note of one of the vault's types, in this notebook.
        MenuCard {
            title: qsTr("New note of a type")
            enabled: Vault.writable && Vault.noteTypes.length > 0
            minimumWidth: 160

            Repeater {
                model: Vault.noteTypes

                MenuEntry {
                    required property var modelData
                    text: modelData.name
                    glyph: modelData.icon || "note"
                    glyphColor: AppTheme.typeColor(modelData.color)
                    onTriggered: {
                        Vault.showingTasks = false
                        Vault.showingTrash = false
                        Vault.dropTag()
                        Vault.notes.tag = ""
                        Vault.notes.notebook = notebookMenu.path
                        if (Vault.newNoteOfType(modelData.name) !== "")
                            root.noteMade()
                    }
                }
            }
        }
        // A data file that opens as a table, in this notebook.
        MenuCard {
            title: qsTr("New file")
            enabled: Vault.writable
            minimumWidth: 160

            Repeater {
                model: Vault.dataKinds

                MenuEntry {
                    required property var modelData
                    text: modelData.label
                    onTriggered: {
                        Vault.showingTasks = false
                        Vault.showingTrash = false
                        Vault.dropTag()
                        Vault.notes.tag = ""
                        Vault.notes.notebook = notebookMenu.path
                        if (Vault.newFile(modelData.kind) !== "")
                            root.noteMade()
                    }
                }
            }
        }
        MenuEntry {
            text: notebookMenu.path === "" ? qsTr("New notebook") : qsTr("New notebook inside")
            enabled: Vault.writable
            onTriggered: root.renamingPath = Vault.newNotebook(notebookMenu.path)
        }
        MenuEntry {
            text: qsTr("Rename")
            visible: notebookMenu.path !== ""
            height: visible ? implicitHeight : 0
            enabled: Vault.writable
            onTriggered: root.renamingPath = notebookMenu.path
        }
        MenuEntry {
            text: qsTr("Choose an emoji...")
            visible: notebookMenu.path !== ""
            height: visible ? implicitHeight : 0
            enabled: Vault.writable
            onTriggered: emojiPicker.choose(notebookMenu.path)
        }
        MenuEntry {
            text: qsTr("Word target...")
            visible: notebookMenu.path !== ""
            height: visible ? implicitHeight : 0
            enabled: Vault.writable
            onTriggered: notebookTarget.openFor(notebookMenu.path)
        }
        MenuEntry {
            text: notebookMenu.path === "" ? qsTr("Import from Joplin...") : qsTr(
                                                 "Import from Joplin into here...")
            enabled: Vault.writable
            onTriggered: root.joplinImportRequested(notebookMenu.path)
        }
        MenuEntry {
            // Todoist's projects always go to Task Lists, so only from the top.
            visible: notebookMenu.path === ""
            height: visible ? implicitHeight : 0
            text: qsTr("Import from Todoist...")
            enabled: Vault.writable
            onTriggered: root.todoistImportRequested()
        }
        MenuEntry {
            text: qsTr("Show in Files")
            onTriggered: Vault.showInFiles(notebookMenu.path)
        }
        MenuEntry {
            objectName: "hideNotebook"
            text: qsTr("Hide this notebook")
            visible: notebookMenu.path !== ""
            height: visible ? implicitHeight : 0
            enabled: Vault.writable
            onTriggered: Vault.setHidden(notebookMenu.path, true)
        }
        MenuEntry {
            objectName: "ignoreNotebook"
            text: qsTr("Ignore this notebook")
            visible: notebookMenu.path !== ""
            height: visible ? implicitHeight : 0
            enabled: Vault.writable
            onTriggered: Vault.ignoreNotebook(notebookMenu.path)
        }
        MenuEntry {
            text: qsTr("Move to trash...")
            visible: notebookMenu.path !== ""
            height: visible ? implicitHeight : 0
            enabled: Vault.writable
            onTriggered: trashConfirm.askForNotebook(notebookMenu.path)
        }
    }

    EmojiPicker {
        id: emojiPicker
    }

    NotebookTarget {
        id: notebookTarget
    }

    TrashConfirm {
        id: trashConfirm
    }
}
