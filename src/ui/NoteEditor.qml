pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs

/// The note shown, to read and to write. Its title renames the file; its body is the
/// Markdown itself, styled as it is typed, with a row of formatting over it. Ctrl+click
/// follows a link, and a click on a task's box ticks it.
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

    /// Where the leader key goes from the note in vi mode.
    property KeyRouter router: null
    /// Only the note shows, without its format row or tabs.
    property bool distractionFree: false

    /// Escape in vi's normal mode: the keyboard is done with the note.
    signal leftNote
    /// The selection or a section is to be moved to another note, picked by the window.
    signal moveToNoteRequested

    // A link that fits more than one note equally well asks which is meant, and the one chosen
    // is written into it, so it is plain from then on.
    Connections {
        target: Vault
        function onLinkAmbiguous(target, choices) {
            whichNote.target = target
            whichNote.choices = choices
            whichNote.popup()
        }
    }

    /// Writes `path` into every link written as `target` in the note, then opens it.
    function chooseLinkTarget(target, path) {
        const to = Vault.linkTargetFor(target, path)
        if (!body.readOnly && !root.dataFile)
            styler.retargetLinks(target, to)
        Vault.follow(to)
    }

    MenuCard {
        id: whichNote

        objectName: "whichNote"
        property string target
        property var choices: []

        title: qsTr("Which note?")
        minimumWidth: 240

        MenuEntry {
            enabled: false
            text: qsTr("More than one note is called %1").arg(decodeURIComponent(whichNote.target))
        }
        Repeater {
            model: whichNote.choices

            MenuEntry {
                required property string modelData
                text: modelData
                onTriggered: root.chooseLinkTarget(whichNote.target, modelData)
            }
        }
    }

    /// What startMove() is moving, `{start, end, text}`, until finishMove() takes it.
    property var pendingMove: null

    /// Starts moving the selection, or the section under the cursor's heading, to another note:
    /// false when there is neither.
    function startMove() {
        if (body.readOnly || root.readShown || root.dataFile)
            return false
        const range = body.selectionStart !== body.selectionEnd ? {
                                                                      "start": body.selectionStart,
                                                                      "end": body.selectionEnd
                                                                  } : styler.sectionAt(
                                                                        body.cursorPosition)
        if (range.start === undefined || range.end <= range.start)
            return false
        pendingMove = {
            "start": range.start,
            "end": range.end,
            "text": body.getText(range.start, range.end)
        }
        moveToNoteRequested()
        return true
    }

    /// Adds what startMove() took to the end of the note at `path`, or of a new one titled
    /// `title`, and takes it from here, leaving a link to that note with `leaveLink`, as one step
    /// to undo.
    function finishMove(path, title, leaveLink) {
        const move = pendingMove
        pendingMove = null
        // The text may have changed meanwhile, as by a sync.
        if (!move)
            return false
        if (body.getText(move.start, move.end) !== move.text) {
            Vault.problem = qsTr("The text changed while a note was picked, so nothing was moved.")
            return false
        }
        const moved = Vault.moveTextTo(move.text, path, title)
        if (moved.path === undefined)
            return false
        const tail = move.text.endsWith("\n") ? "\n" : ""
        styler.replace(move.start, move.end, leaveLink ? moved.link + tail : "")
        body.cursorPosition = move.start
        return true
    }

    /// Puts the cursor in the title, all selected, as for a note just made.
    function editTitle() {
        title.forceActiveFocus()
        title.selectAll()
    }

    // Leaving Source for a mode that shows a table, by the switch or its keys, reads the text
    // as it is now. Any change of mode keeps the line that was at the top of the view there.
    Connections {
        target: Settings
        function onSourceModeChanged() {
            root.keepTopLine()
            root.readTable()
        }
        function onReadModeChanged() {
            root.keepTopLine()
            root.readTable()
        }
    }

    /// What is at the top of the view as it scrolls, each noted only while it is shown, as
    /// switching can scroll the other: a place in the note's text, as turning it into a line costs
    /// more, and a line of Read's, as its places change each time it draws the note again.
    property int topInText: 0
    property int topLineInRead: 1
    /// The note's line, from 1, to put back at the top once the mode just chosen is laid out.
    property int lineToKeep: 0
    /// Whether the view last showed Read, to tell which the top line comes from.
    property bool lastReadShown: readShown

    function noteTopPlace() {
        if (lineToKeep > 0)
            return
        const view = readShown ? reader : body
        const top = flick.contentY - page.y - view.y
        const position = top <= 0 ? 0 : view.positionAt(view.leftPadding + 1, top + 1)
        if (readShown)
            topLineInRead = position <= 0 ? 1 : reading.lineAtPosition(position)
        else
            topInText = position
    }
    /// The line at the top, as the mode before had it, kept to put back.
    function keepTopLine() {
        // From the mode before: Read's drawing when going to the text, the text otherwise.
        const fromRead = lastReadShown && !readShown
        lastReadShown = readShown
        if (dataFile || !Vault.isOpen)
            return
        // A line still being put back, as the mode changed again so soon, is the one at the top.
        lineToKeep = lineToKeep > 0 ? lineToKeep : fromRead ? topLineInRead : topInText <= 0 ? 1 :
                                                                                               styler.lineAtPosition(
                                                                                                   topInText)
        // Read is given the note as it is shown, so draws it, and puts the line back then; the
        // text is placed at once, and kept a moment while its layout settles.
        topLineTimer.stop()
        readDrawn = false
        if (!readShown) {
            Qt.callLater(placeTopLine)
            topLineTimer.restart()
        }
    }
    /// Whether Read has drawn the note since the mode changed, so its places can be trusted.
    property bool readDrawn: false
    Timer {
        id: topLineTimer
        interval: Theme.durMed
        onTriggered: root.putTopLine()
    }
    /// Puts the line kept back at the top, and stops keeping it.
    function putTopLine() {
        placeTopLine()
        lineToKeep = 0
        noteTopPlace()
    }
    /// Puts the line kept at the top of the view, as the mode shown lays it out now.
    function placeTopLine() {
        const line = lineToKeep
        if (line <= 0)
            return
        if (line === 1) {
            flick.contentY = 0
        } else if (readShown) {
            const rect = reader.positionToRectangle(reading.positionOfLine(line))
            flick.contentY = Math.max(0, page.y + reader.y + rect.y)
        } else {
            const rect = body.positionToRectangle(styler.positionOfLine(line))
            flick.contentY = Math.max(0, page.y + body.y + rect.y)
        }
    }
    function readTable() {
        if (!dataFile || (Settings.sourceMode && !Settings.readMode))
            return
        tableModel.text = body.text
        keptAsText = !tableModel.table
    }

    /// Puts the cursor at the end of the body.
    function editBody() {
        Settings.readMode = false
        body.forceActiveFocus()
        body.cursorPosition = body.length
        vi.mode = "insert"
    }

    /// Shows the find bar over the note, with the replace row when `replace`. A table is shown as
    /// its text, which is what is searched.
    /// The find bar was opened by vi's /, so Return goes back to the note rather than on.
    property bool findFromVi: false

    function find(replace) {
        findFromVi = false
        // Read mode finds in the note as drawn, and replaces nothing.
        if (!root.readShown) {
            Settings.readMode = false
            if (root.tableShown)
                root.keptAsText = true
        }
        findBar.show(replace && Vault.writable && !root.readShown)
    }

    /// The start of a longer vi key typed in Read mode, such as "g" before "gg".
    property string readPending: ""

    /// Vi mode's keys in Read mode; says whether `event` was one of them.
    function readKey(event) {
        if (event.modifiers & ~(Qt.ShiftModifier | Qt.KeypadModifier))
            return false
        const name = event.key === Qt.Key_Escape ? "Esc" : event.text
        if (name === "")
            return false
        if (root.router && root.readPending === "" && (root.router.pending === "leader" || name
                                                       === root.router.leaderKey)) {
            root.router.press(name)
            return true
        }
        const found = shortcuts.readAction(root.readPending + name)
        if (found.id === "" && found.partial) {
            root.readPending += name
            readPendingTimer.restart()
            return true
        }
        const wasPending = root.readPending !== ""
        root.readPending = ""
        if (found.id === "")
            return wasPending && root.readKey(event)
        const step = reader.font.pixelSize * 3
        switch (found.id) {
        case "readDown":
            flick.glideTo(Math.min(flick.settledY + step, flick.contentHeight - flick.height))
            break
        case "readUp":
            flick.glideTo(flick.settledY - step)
            break
        case "readTop":
            flick.glideTo(0)
            break
        case "readEnd":
            flick.glideTo(flick.contentHeight - flick.height)
            break
        case "readFind":
            root.find(false)
            break
        case "readNext":
        case "readPrevious":
            if (findBar.visible)
                findBar.step(found.id === "readPrevious")
            break
        case "readFoldAll":
        case "readUnfoldAll":
            root.foldAll(found.id === "readFoldAll")
            break
        case "readCopy":
            if (reader.selectedText !== "")
                reading.copy(reader.selectionStart, reader.selectionEnd)
            break
        case "readLeave":
            if (findBar.visible)
                findBar.close()
            else
                root.leftNote()
            break
        }
        return true
    }

    Timer {
        id: readPendingTimer
        interval: 1000
        onTriggered: root.readPending = ""
    }

    /// Puts the cursor back in the body where it was, to type, out of reading.
    function write() {
        Settings.readMode = false
        body.forceActiveFocus()
        vi.mode = "insert"
    }

    /// Formats the selection, or the word or line at the cursor, and keeps the cursor in
    /// the note. Says whether anything was done.
    function format(action, argument) {
        if (action === "schedule")
            return schedule()
        if (action === "cancelTask")
            return cancelTask()
        if (action === "record")
            return record()
        if (action === "attach")
            return attach()
        if (action === "source") {
            Settings.readMode = false
            Settings.sourceMode = !Settings.sourceMode
            return true
        }
        if (body.readOnly)
            return false
        const from = body.selectionStart
        const to = body.selectionEnd
        const after = styler.format(action, from, to, argument)
        body.forceActiveFocus()
        if (after.start === undefined)
            return false
        body.select(after.start, after.end)
        return true
    }

    /// Cancels the to-do at the cursor, or opens it again when it is cancelled, as one step to
    /// undo.
    function cancelTask() {
        if (body.readOnly || root.readShown)
            return false
        const edit = Vault.cancelledLineAt(body.text, body.cursorPosition)
        if (edit.start === undefined)
            return false
        const offset = body.cursorPosition - edit.start
        styler.replace(edit.start, edit.end, edit.text)
        body.cursorPosition = edit.start + Math.min(offset, edit.text.length)
        return true
    }

    /// Sets the day and repeat of the to-do at the cursor: from what its words say, such as
    /// "every week", or else from a popup to type or pick them in. A line that is no to-do
    /// becomes one first.
    function schedule() {
        if (body.readOnly)
            return false
        let at = Vault.taskWordsAt(body.text, body.cursorPosition)
        if (at.start === undefined) {
            styler.format("task", body.cursorPosition, body.cursorPosition, "")
            at = Vault.taskWordsAt(body.text, body.cursorPosition)
            if (at.start === undefined)
                return false
        }
        body.forceActiveFocus()
        const said = Vault.scheduledFromWords(at.words)
        if (said !== "") {
            styler.replace(at.start, at.end, said)
            return true
        }
        scheduler.place = at
        scheduler.openFor(at.words)
        return true
    }

    color: Theme.bg

    /// The font notes are written in, as Settings and the theme choose it.
    readonly property string noteFamily: {
        // Read again when the theme changes.
        void Theme.name
        return AppTheme.noteFontFamily(Settings.noteFont)
    }

    readonly property string monoFamily: {
        void Theme.name
        return AppTheme.noteFontFamily("mono")
    }
    /// A data file shows as a table in Styled and Read, and as its text in Source. Text that is
    /// not a table when it opens, or when a mode is picked, stays text while it is typed into,
    /// until a mode that shows a table is picked again.
    property bool keptAsText: false
    /// The headings folded away in the note shown, as headingKeys() names them.
    property var folded: []

    /// `items`, each with a `position` in the note, without those in a folded section or, while
    /// one section is focused on, outside it.
    function unfolded(items) {
        void styler.folds
        void styler.focus
        return items.filter(each => !styler.isFolded(each.position) && styler.inFocus(
                                        each.position))
    }

    /// Folds the heading or list item named `key` away, or shows what is under it again, and
    /// keeps that. Its line stays where it is on screen.
    function setFold(key, fold) {
        changeFold(key, fold, false)
    }

    /// As setFold(), but with `scroll` the view may follow the cursor rather than hold the line.
    function changeFold(key, fold, scroll) {
        const view = readShown ? reader : body
        const at = (readShown ? reading.folds : styler.folds).find(each => each.key === key)
        // A callout folded until opened is remembered when open.
        const kept = at?.closed ? !fold : fold
        if (folded.includes(key) === kept)
            return
        if (!scroll && at)
            holdLine(view, at.position)
        folded = kept ? folded.concat([key]) : folded.filter(each => each !== key)
        Vault.setFolds(Vault.current, folded)
        keepCursorShown()
    }

    /// Folds every heading with something under it, or none, keeping the cursor's line where it
    /// is on screen when it is in view, and the top line otherwise.
    function foldAll(fold) {
        const view = readShown ? reader : body
        const top = flick.contentY - page.y - view.y
        const cursorTop = view.cursorRectangle.y
        const cursorShown = !readShown && cursorTop >= top && cursorTop < top + flick.height
        if (cursorShown)
            holdLine(view, view.cursorPosition)
        else
            holdHeading(view, view.positionAt(0, top + 1))
        // Unfolded, every callout folded until opened is remembered open, those inside another
        // fold too.
        folded = fold ? styler.folds.filter(each => !each.closed).map(each => each.key) :
                        styler.closedCallouts
        Vault.setFolds(Vault.current, folded)
        keepCursorShown()
    }

    /// While a fold opens or closes: the line kept in place, and where on screen it is.
    property var held: null

    /// Keeps the line at `position` in `view` where it is on screen while the folds change, and
    /// the view from following the cursor meanwhile.
    function holdLine(view, position) {
        held = {
            "view": view,
            "position": position,
            "screenY": page.y + view.y + view.positionToRectangle(Math.min(position, view.length)).y
                       - flick.contentY
        }
        holdTimer.restart()
    }

    /// As holdLine(), for the heading or list item nearest at or above `position`, known by its
    /// key, as folding all can hide what is at the top, and Read draws folded text anew; text
    /// before any of them stays as it is.
    function holdHeading(view, position) {
        const folds = readShown ? reading.folds : styler.folds
        const above = folds.filter(each => each.position <= position).map(each => each.key)
        if (above.length === 0) {
            holdLine(view, position)
            return
        }
        holdLine(view, folds.find(each => each.key === above[above.length - 1]).position)
        held.keys = above.reverse()
    }
    /// Where the line held is now: a heading's, the nearest still shown, as it is drawn now.
    function heldPosition() {
        if (!held.keys)
            return held.position
        const folds = held.view === reader ? reading.folds : styler.folds
        for (const key of held.keys) {
            const found = folds.find(each => each.key === key)
            if (found)
                return found.position
        }
        return 0
    }

    function placeHeld() {
        if (!held)
            return
        const y = page.y + held.view.y + held.view.positionToRectangle(Math.min(heldPosition(),
                                                                                held.view.length)).y
        flick.stopGliding()
        flick.contentY = Math.max(0, Math.min(y - held.screenY, flick.contentHeight - flick.height))
    }

    // Read draws its folds a moment later, so the line is placed again as the height changes,
    // until this goes off.
    Timer {
        id: holdTimer
        interval: Theme.durMed
        onTriggered: {
            root.placeHeld()
            root.held = null
        }
    }

    /// Moves the cursor out of a fold that just hid it, to the folded heading's line, as vi does,
    /// so the fold is not opened again by the cursor that is still in it.
    function keepCursorShown() {
        const key = styler.foldAt(body.cursorPosition)
        const heading = styler.folds.find(each => each.key === key)
        if (heading)
            body.cursorPosition = heading.position
    }

    /// Whether `position` is in what is focused on: its end is the start of a hidden line, unless
    /// it is the note's end.
    function inFocus(position) {
        return styler.inFocus(position)
    }

    /// The slash commands, as `{id, text, detail, words}`, the vault's templates among them,
    /// each named by its `slash:` key or its title.
    function slashCatalog() {
        const commands = [
                  {
                      "id": "h1",
                      "text": qsTr("Heading 1"),
                      "words": "h1 heading title"
                  },
                  {
                      "id": "h2",
                      "text": qsTr("Heading 2"),
                      "words": "h2 heading"
                  },
                  {
                      "id": "h3",
                      "text": qsTr("Heading 3"),
                      "words": "h3 heading"
                  },
                  {
                      "id": "task",
                      "text": qsTr("To-do"),
                      "words": "todo to-do task checkbox"
                  },
                  {
                      "id": "table",
                      "text": qsTr("Table"),
                      "words": "table"
                  },
                  {
                      "id": "codeblock",
                      "text": qsTr("Code block"),
                      "words": "code block fence"
                  },
                  {
                      "id": "quote",
                      "text": qsTr("Quote"),
                      "words": "quote blockquote"
                  },
                  {
                      "id": "callout",
                      "argument": "note",
                      "text": qsTr("Callout: note"),
                      "words": "callout note",
                      "phrase": "callout note"
                  },
                  {
                      "id": "callout",
                      "argument": "tip",
                      "text": qsTr("Callout: tip"),
                      "words": "callout tip",
                      "phrase": "callout tip"
                  },
                  {
                      "id": "callout",
                      "argument": "important",
                      "text": qsTr("Callout: important"),
                      "words": "callout important",
                      "phrase": "callout important"
                  },
                  {
                      "id": "callout",
                      "argument": "warning",
                      "text": qsTr("Callout: warning"),
                      "words": "callout warning",
                      "phrase": "callout warning"
                  },
                  {
                      "id": "callout",
                      "argument": "caution",
                      "text": qsTr("Callout: caution"),
                      "words": "callout caution",
                      "phrase": "callout caution"
                  },
                  {
                      "id": "divider",
                      "text": qsTr("Divider"),
                      "words": "divider rule line hr"
                  },
                  {
                      "id": "date",
                      "text": qsTr("Today's date"),
                      "words": "date today"
                  },
                  {
                      "id": "today",
                      "text": qsTr("Link to today's note"),
                      "words": "today daily link"
                  }
              ]
        for (const each of Vault.templates())
            commands.push({
                              "id": "template",
                              "path": each.path,
                              "text": each.slash !== "" ? each.slash : each.title,
                              "detail": qsTr("Template"),
                              "words": (each.slash + " " + each.title + " template").toLowerCase()
                          })
        return commands
    }

    /// Does what the slash command `item` from slashCatalog() asks, at the cursor.
    function runSlash(item) {
        switch (item.id) {
        case "divider":
            body.insertBlock(body.cursorPosition, "---")
            break
        case "date":
            body.insert(body.cursorPosition, Qt.formatDate(new Date(), "yyyy-MM-dd"))
            break
        case "today":
            body.insert(body.cursorPosition, Vault.dailyNoteLink())
            break
        case "template":
            body.insertBlock(body.cursorPosition, Vault.templateBody(item.path))
            break
        default:
            format(item.id, item.argument ?? "")
        }
    }

    /// Shows only the section or list item known by `key`, as if it were the whole note, with the
    /// cursor in it.
    function focusOn(key) {
        if (root.readShown || Settings.sourceMode)
            return false
        styler.focused = key
        const focus = styler.focus
        if (focus.start === undefined)
            return false
        if (!inFocus(body.cursorPosition))
            body.cursorPosition = focus.start
        body.forceActiveFocus()
        return true
    }

    /// Focuses on the section or list item at the cursor, or shows the whole note again.
    function toggleFocus() {
        if (styler.focused !== "") {
            styler.focused = ""
            return true
        }
        const fold = foldAtCursor()
        return fold ? focusOn(fold.key) : false
    }

    /// The heading the cursor is under, as `{key, folded}`, or nothing, for vi's za.
    function foldAtCursor() {
        const at = root.readShown ? -1 : body.cursorPosition
        let found = null
        for (const each of styler.folds) {
            // A list item's or callout's, only on it or the lines under it; a heading's, below it.
            if (each.position <= at && ((!each.list && !each.callout) || at < each.until))
                found = each
        }
        return found
    }

    /// Shows any folded section `position`, in the text, is in.
    function unfoldAt(position) {
        // Outermost first: a section folded inside another shows up once that one opens.
        for (let key = styler.foldAt(position), last = ""; key !== "" && key !== last; last = key,
             key = styler.foldAt(position))
            changeFold(key, false, true)
    }

    /// The note drawn to read, rather than its text to write in.
    readonly property bool readShown: Settings.readMode && !dataFile
    /// The note's text size: the theme's, zoomed as Settings says.
    readonly property int noteSize: Math.round((dataFile ? Theme.textBase : Theme.textLg) * Settings.noteZoom
                                               / 100)

    /// How wide the note's text runs, for the line width the vault or the app asks for: exactly
    /// so many characters in Source mode, and an ordinary line that long in Styled and Read.
    readonly property real columnWidth: {
        const source = Settings.sourceMode && !Settings.readMode
        return AppTheme.columnWidth(Vault.lineWidth, Qt.font({
                                                                 "family": source ? monoFamily :
                                                                                    noteFamily,
                                                                 "pixelSize": noteSize
                                                             }), source)
    }

    readonly property bool tableShown: dataFile && (Settings.readMode || !Settings.sourceMode) &&
                                       !keptAsText && tableModel.table
    /// A data file, such as JSON or CSV, is edited as plain text, without Markdown's styling.
    readonly property bool dataFile: Vault.currentKind !== "markdown"
    /// The note's `type:` as written, or empty.
    /// The note's text and its styler, for what has its own `body` and `styler`.
    readonly property alias editorBody: body
    readonly property alias editorStyler: styler
    readonly property string noteType: dataFile ? "" : (styler.frontMatter.type ?? "")

    // The editor holds the text; the vault hears of each change and saves it shortly after.
    // A note loaded from disk replaces the text without counting as an edit.
    property bool loading: false
    /// Another note is on its way in, rather than this one changed on disk or renamed.
    property bool fresh: true
    /// The file the editor's text came from. Until the next one is loaded, a change the editor
    /// reports, as when its font changes, belongs to no other file.
    property string loaded

    /// Asks for files to attach, which go in where the cursor is as the picker opens, as a drop
    /// puts them in.
    function attach() {
        if (body.readOnly)
            return false
        attachPicker.at = body.cursorPosition
        attachPicker.note = Vault.current
        attachPicker.open()
        return true
    }

    FileDialog {
        id: attachPicker

        /// Where they go, and in which note, as the picker opened.
        property int at: 0
        property string note

        objectName: "attachPicker"
        title: qsTr("Attach files")
        fileMode: FileDialog.OpenFiles
        onAccepted: {
            // Another note opened meanwhile has them added at its end, as a recording does.
            if (Vault.current !== note) {
                const failed = Array.from(selectedFiles).filter(file => !Vault.attachToNoteEnd(note,
                                                                                               file))
                if (failed.length > 0)
                    attachProblem.text = failed.length === 1 ? qsTr(
                                                                   "A file could not be added to %1.").arg(
                                                                   Vault.titleOf(note)) : qsTr(
                                                                   "%1 files could not be added to %2.").arg(
                                                                   failed.length).arg(Vault.titleOf(
                                                                                          note))
                return
            }
            const markdown = Vault.attachFiles(selectedFiles)
            if (markdown !== "")
                body.insertBlock(Math.min(at, body.length), markdown)
        }
    }

    /// Starts recording from the microphone, or stops and puts the recording in at the cursor.
    function record() {
        if (recorder.recording) {
            recorder.stop()
            return true
        }
        if (!recorder.available || body.readOnly)
            return false
        recordNote = Vault.current
        recordLeft = false
        recorder.start(qsTr("Recording %1").arg(new Date().toLocaleString(Qt.locale(),
                                                                          "yyyy-MM-dd HHmmss")))
        return true
    }
    /// Whether there is a microphone to record from, and whether it is recording, for the
    /// command palette to know.
    readonly property bool canRecord: recorder.available
    readonly property bool recording: recorder.recording
    /// The note the recording goes in: the one it began in, under its name now, or none once
    /// the notes folder changed. It goes in at the cursor as it is when the recording ends, as
    /// what was typed meanwhile moves where it began.
    property string recordNote
    /// Another note was opened while recording, which stops it.
    property bool recordLeft: false

    AudioRecorder {
        id: recorder

        // In the note it began in, at the cursor, or at that note's end once another is shown.
        onFinished: url => {
            const note = root.recordNote
            root.recordNote = ""
            root.recordLeft = false
            if (note === "") {
                attachProblem.text = qsTr(
                            "The recording was not kept, as the notes folder changed.")
                return
            }
            if (Vault.current !== note) {
                if (!Vault.attachToNoteEnd(note, url))
                    attachProblem.text = qsTr("The recording could not be added to %1.").arg(
                                Vault.titleOf(note))
                return
            }
            const markdown = Vault.attachFiles([url])
            if (markdown !== "")
                body.insertBlock(body.cursorPosition, markdown)
        }
        onFailed: why => attachProblem.text = qsTr("Could not record: %1").arg(why)
    }
    // Leaving the note stops recording into it.
    Connections {
        target: Vault
        function onOpening() {
            if (!recorder.recording)
                return
            root.recordLeft = true
            recorder.stop()
        }
        // A rename keeps the note, so the recording follows it.
        function onCurrentChanged() {
            if (root.recordNote !== "" && !root.recordLeft && Vault.current !== "")
                root.recordNote = Vault.current
        }
        function onOpenChanged() {
            if (!recorder.recording)
                return
            root.recordNote = ""
            recorder.stop()
        }
    }

    /// Brings the heading numbered `index`, from 0, to the top, with the cursor at its start
    /// when writing.
    function goToHeading(index) {
        if (Settings.readMode) {
            const position = reading.headingPosition(index)
            if (position >= 0) {
                scrollTo(reader.y + reader.positionToRectangle(Math.min(position, reader.length)).y)
            } else if (styler.headings[index] && styler.isFolded(styler.headings[index].position)) {
                // Folded away: shown again first, and gone to once the note is drawn again.
                root.headingAfterUnfold = index
                root.unfoldAt(styler.headings[index].position)
            }
            return
        }
        const heading = styler.headings[index]
        if (!heading)
            return
        body.forceActiveFocus()
        body.cursorPosition = heading.position
        scrollTo(body.y + body.positionToRectangle(Math.min(heading.position, body.length)).y)
    }

    /// A heading to go to once Read mode has drawn the note with it unfolded, or -1.
    property int headingAfterUnfold: -1

    Connections {
        target: reading
        function onFoldsChanged() {
            const index = root.headingAfterUnfold
            root.headingAfterUnfold = -1
            if (index >= 0)
                root.goToHeading(index)
        }
    }

    /// Scrolls so `y`, in the page, is near the top.
    function scrollTo(y) {
        flick.glideTo(Math.min(page.y + y - Theme.space6, flick.contentHeight - flick.height))
    }

    /// Opens what a link in the reading view leads to: a note, a tag's view, or anything
    /// else with the desktop.
    function openLink(link) {
        if (link.startsWith("jot-tag:")) {
            Vault.shownTag = decodeURIComponent(link.slice("jot-tag:".length))
        } else if (link.startsWith("jot-sound:")) {
            Vault.follow(decodeURIComponent(link.slice("jot-sound:".length)))
        } else if (link.startsWith("jot-video:")) {
            Vault.follow(decodeURIComponent(link.slice("jot-video:".length)))
        } else if (link.startsWith("jot-web-video:")) {
            // Where no card could be drawn, as in a table, the video opens in the browser.
            Qt.openUrlExternally(decodeURIComponent(link.slice("jot-web-video:".length)))
        } else if (link.startsWith("jot-footnote:")) {
            // A footnote's mark scrolls its note, in the list at the end, into view.
            const position = reading.footnotePosition(Number(link.slice("jot-footnote:".length)))
            if (position >= 0)
                scrollTo(reader.y + reader.positionToRectangle(position).y)
        } else if (link.startsWith("jot-heading:")) {
            // A table of contents entry scrolls its heading to the top.
            goToHeading(Number(link.slice("jot-heading:".length)))
        } else {
            Vault.follow(link)
        }
    }

    /// Keeps the cursor and the selection in the body while the front matter is hidden, so
    /// nothing typed or deleted reaches it unseen.
    property bool addingBodyLine: false

    function keepOutOfFrontMatter() {
        if (!styler.hideFrontMatter)
            return
        // A note that is only front matter gets a line after it to type on, rather than the
        // hidden closing fence's.
        if (body.activeFocus && styler.bodyStart >= body.length && !body.text.endsWith("\n")) {
            // Once: the insert moves the cursor, which asks again before the text has settled.
            if (!addingBodyLine) {
                addingBodyLine = true
                body.insert(body.length, "\n")
                addingBodyLine = false
            }
            return
        }
        if (body.selectionStart >= styler.bodyStart)
            return
        if (body.selectionStart === body.selectionEnd)
            body.cursorPosition = Math.min(styler.bodyStart, body.length)
        else
            body.select(Math.min(styler.bodyStart, body.length), Math.max(body.selectionEnd,
                                                                          styler.bodyStart))
    }

    /// Offers to add the template sections of the type the note shown was just given.
    function offerTypeTemplate() {
        templateOffer.note = Vault.current
    }

    function load() {
        loading = true
        propertiesPanel.adding = false
        // Another note starts at its top, or where it was left when gone back to; the same one,
        // reloaded, stays where it was.
        const another = fresh
        fresh = false
        if (another) {
            root.folded = Vault.foldsOf(Vault.current)
            styler.focused = ""
        }
        const cursor = another ? Vault.openingCursor : Vault.movedCursor(body.text,
                                                                         body.cursorPosition)

        // Swapping a whole note in under a live highlighter leaves the TextEdit blank, so
        // the styling comes off for the swap and goes back on after.
        styler.document = null
        dataStyler.document = null
        body.text = Vault.currentText
        if (dataFile)
            dataStyler.document = body.textDocument
        else
            styler.document = body.textDocument
        // The kind first, so the text is read as what it is, not as the last file was.
        tableModel.kind = dataFile ? Vault.currentKind : ""
        tableModel.text = Vault.currentText
        // What opens as text stays text while it is typed into, until a table is asked for.
        if (another)
            keptAsText = !tableModel.table
        loaded = Vault.current
        // A note opened at its top starts in its body, below the front matter the properties
        // show, rather than in it.
        const top = cursor === 0 && !Settings.sourceMode && styler.properties.length > 0
              ? styler.bodyStart : 0
        body.cursorPosition = Math.min(Math.max(cursor, top), body.length)
        title.show(Vault.currentTitle)
        if (another) {
            // Nothing is kept from the note before, though it switched mode a moment ago.
            topLineTimer.stop()
            lineToKeep = 0
            flick.contentY = 0
            vi.mode = "normal"
            if (body.cursorPosition > 0)
                Qt.callLater(() => flick.reveal(body.cursorRectangle))
        }
        Vault.cursorPosition = body.cursorPosition
        loading = false
    }

    // The note's text as the editor holds it, which turns \r\n into plain lines.
    function shown(text) {
        return text.replace(/\r\n/g, "\n")
    }

    Connections {
        target: Vault
        function onOpening() {
            root.fresh = true
        }
        function onCurrentChanged() {
            if (root.fresh || root.shown(Vault.currentText) !== body.text || Vault.currentTitle
                    !== title.text)
                root.load()
            else
                root.loaded = Vault.current
            // moved, with nothing in it changed
        }
        // As when its `title:` key is edited, here or on disk. Left alone only while something
        // else is being typed in it, so a stale title is never there to be saved back.
        function onCurrentTitleChanged() {
            if (!title.activeFocus || title.text === title.shown)
                title.show(Vault.currentTitle)
        }
        // A to-do ticked from the task view, made here as an edit so the editor's undo history
        // keeps it, and what came before, instead of the whole text being swapped.
        function onCurrentPatched(start, length, text) {
            if (root.loading)
                return
            const patched = body.text.slice(0, start) + text + body.text.slice(start + length)
            if (patched !== root.shown(Vault.currentText))
                return
            styler.replace(start, start + length, text)
        }
        // As a to-do opened from a list, in the middle of the view.
        function onRevealPosition(position) {
            body.forceActiveFocus()
            body.cursorPosition = Math.min(position, body.length)
            flick.centering = true
            centerTimer.restart()
            Qt.callLater(() => flick.center(body.cursorRectangle))
        }
    }
    Component.onCompleted: load()

    /// What Return, Tab or Shift+Tab with no other keys would do in a list, or "".
    function listKey(event) {
        const others = event.modifiers & ~(Qt.ShiftModifier | Qt.KeypadModifier)
        if (others !== 0)
            return ""
        const shift = (event.modifiers & Qt.ShiftModifier) !== 0
        if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && !shift)
            return "newline"
        if (event.key === Qt.Key_Tab && !shift)
            return "indent"
        if (event.key === Qt.Key_Backtab)
            return "outdent"
        return ""
    }

    /// The formatting a key press asks for, or "", by the shortcuts chosen in Settings. Keys
    /// match by key, so they are the same on every layout, and punctuation with Shift or without,
    /// so layouts that need Shift for the slash (Shift+7 in German) work too.
    function formatKey(event) {
        const action = shortcuts.noteAction(event.key, event.modifiers)
        if (action !== "")
            return ({
                        "sourceMode": "source",
                        "checkbox": "task"
                    })[action] || action
        // The headings keep their keys, one for each level.
        if (event.modifiers === Qt.ControlModifier && event.key >= Qt.Key_1 && event.key
                <= Qt.Key_3)
            return "h" + (event.key - Qt.Key_0)
        return ""
    }

    Text {
        anchors.centerIn: parent
        visible: Vault.current === ""
        horizontalAlignment: Text.AlignHCenter
        text: {
            void shortcuts.actions
            const make = shortcuts.keyText("newNote")
            const find = shortcuts.keyText("goTo")
            if (Vault.noteCount === 0)
                return make === "" ? qsTr("This vault has no notes yet.") : qsTr(
                                         "This vault has no notes yet.\nPress %1 to make one.").arg(
                                         make)
            return find === "" ? qsTr("Choose a note.") : qsTr(
                                     "Choose a note, or press %1 to find one.").arg(find)
        }
        color: Theme.textFaint
        font.family: Theme.fontFamily
        font.pixelSize: Theme.textBase
    }

    NoteTabs {
        id: noteTabs

        objectName: "noteTabs"
        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
        }
        visible: Vault.tabs.length > 1 && !root.distractionFree
        height: visible ? implicitHeight : 0
    }

    FormatBar {
        id: formatBar

        objectName: "formatBar"
        anchors {
            left: parent.left
            right: parent.right
            top: noteTabs.bottom
        }
        visible: Vault.current !== "" && !root.distractionFree
        canRecord: recorder.available
        recording: recorder.recording
        dataFile: root.dataFile
        tableShown: root.tableShown
        tableReady: tableModel.table
        whyNotTable: tableModel.why
        frontMatterProblems: styler.frontMatterProblems
        // In Read, the note is shown to edit first, as there is no cursor to move there.
        // A line of the front matter is shown as text in Source, as the properties hide it.
        onProblemPicked: line => {
            if (Settings.readMode)
                Settings.readMode = false
            if (styler.hideFrontMatter && styler.lineStart(line - 1) < styler.bodyStart)
                Settings.sourceMode = true
            body.cursorPosition = styler.lineStart(line - 1)
            body.forceActiveFocus()
        }
        // A callout's type comes after its action, as callout:tip.
        onFormatRequested: action => root.format(action.split(":")[0], action.split(":")[1] ?? "")
        // Text kept as text is read again even when the mode was already set.
        onModePicked: root.readTable()
        // Other notes' links to its attachments are worth a question first.
        onTrashRequested: trashConfirm.askForNote(Vault.current)
    }

    // While a section is focused on, the note and the headings it sits under; a click shows the
    // whole note again.
    AbstractButton {
        id: focusBar

        objectName: "focusBar"
        anchors {
            left: parent.left
            right: parent.right
            top: formatBar.visible ? formatBar.bottom : noteTabs.bottom
        }
        visible: styler.focus.start !== undefined && !root.readShown
        height: visible ? implicitHeight : 0
        padding: Theme.space2
        leftPadding: Theme.space6
        focusPolicy: Qt.NoFocus
        Accessible.name: qsTr("Show the whole note")
        onClicked: styler.focused = ""

        HoverHandler {
            cursorShape: Qt.PointingHandCursor
        }

        background: Rectangle {
            color: focusBar.hovered ? Theme.surfaceAlt : Theme.surface
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: Theme.hairline
            }
        }
        contentItem: Row {
            spacing: Theme.space2

            Glyph {
                anchors.verticalCenter: parent.verticalCenter
                name: "chevron-left"
                color: Theme.textMuted
            }
            Text {
                objectName: "focusTrail"
                anchors.verticalCenter: parent.verticalCenter
                width: focusBar.availableWidth - Theme.space7
                elide: Text.ElideMiddle
                textFormat: Text.PlainText
                text: [Vault.currentTitle].concat(styler.focus.trail ?? []).join("  /  ")
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textSm
            }
        }
    }

    Flickable {
        id: flick

        objectName: "scroll"

        anchors {
            left: parent.left
            right: outline.visible && !outline.floating ? outline.left : parent.right
            top: focusBar.visible ? focusBar.bottom : formatBar.visible ? formatBar.bottom :
                                                                          noteTabs.bottom

            bottom: wordCount.visible ? wordCount.top : statusLine.visible ? statusLine.top :
                                                                             parent.bottom
        }
        visible: Vault.current !== ""
        contentWidth: width
        contentHeight: page.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        // A note that grows under the cursor, as with Return on its last line, is centered
        // again once its new height is known.
        onContentYChanged: root.noteTopPlace()
        onContentHeightChanged: {
            if (root.lineToKeep > 0 && (!root.readShown || root.readDrawn))
                root.placeTopLine()
            else if (root.held)
                root.placeHeld()
            else if (centering)
                center(body.cursorRectangle)
            else if (Settings.typewriter)
                follow(body.cursorRectangle)
        }
        /// Scrolls so the cursor stays in view while typing. Not before the editor has a
        /// height, when every line would count as out of view.
        function follow(rect) {
            if (!body.activeFocus || root.held)
                return
            // Typewriter scrolling keeps the line being written in the middle.
            if (Settings.typewriter && !root.dataFile && height > 0)
                glideTo(Math.min(page.y + body.y + rect.y + rect.height / 2 - height / 2,
                                 contentHeight - height))
            else
                reveal(rect)
        }
        /// Scrolls so `rect`, in `item` or else the body, is in view.
        function reveal(rect, item) {
            if (height <= 0)
                return
            const top = page.y + (item ?? body).y + rect.y
            const bottom = top + rect.height
            // In vi mode, lines are kept between the cursor and the edges, as vim's scrolloff,
            // up to half the view; otherwise the view moves once the cursor leaves it. Not for a
            // click, which would move the text from under the pointer.
            const lines = Settings.viMode && !bodyPointer.active ? Settings.viScrollMargin : 0
            const margin = Math.max(0, Math.min(lines * rect.height, height / 2 - rect.height))
            const edge = Settings.viMode ? 0 : Theme.space6
            if (top - margin < settledY)
                glideTo(top - margin - edge)
            else if (bottom + margin > settledY + height)
                // The cursor's line always, the margin's lines no further than the note's
                // end, which they give way to, as in vim.
                glideTo(Math.max(bottom + edge - height, Math.min(bottom + margin + edge - height,
                                                                  contentHeight - height)))
        }
        /// Whether a line just put in the middle is kept there a moment, while a note opened
        /// for it is laid out.
        property bool centering: false
        Timer {
            id: centerTimer
            interval: Theme.durMed
            onTriggered: flick.centering = false
        }
        /// Scrolls so `rect`, in the body, is in the middle of the view.
        function center(rect) {
            if (height > 0)
                glideTo(Math.min(page.y + body.y + rect.y + rect.height / 2 - height / 2,
                                 contentHeight - height))
        }
        /// Where the view is going, or is.
        readonly property real settledY: glide.running ? glide.to : contentY
        /// Whether the view is gliding to where it was sent, rather than scrolled by hand.
        readonly property bool gliding: glide.running

        /// Scrolls to `y`, no higher than the top, gliding there unless Settings says not to.
        /// Callers that must stop at the end say so, as the height may not be laid out yet.
        function glideTo(y) {
            const to = Math.max(0, y)
            glide.stop()
            if (!Settings.smoothScroll || Math.abs(to - contentY) < 1) {
                contentY = to
                return
            }
            glide.from = contentY
            glide.to = to
            glide.start()
        }
        function stopGliding() {
            glide.stop()
        }

        NumberAnimation {
            id: glide

            target: flick
            property: "contentY"
            duration: Theme.durFast
            easing.type: Easing.OutCubic
        }

        Column {
            id: page

            /// Room kept on the right for comments in the margin, when the note has some.
            readonly property real marginRoom: !root.dataFile && styler.comments.length > 0
                                               && flick.width >= 640 ? 260 : 0

            width: root.dataFile ? flick.width : Math.min(flick.width - marginRoom,
                                                          root.columnWidth + leftPadding
                                                          + rightPadding)
            x: Math.max(0, Math.min((flick.width - width) / 2, flick.width - width - marginRoom))
            padding: Theme.space7
            // Line numbers sit in the margin on the left, which is never too narrow for them.
            leftPadding: lineNumbers.visible ? Math.max(Theme.space7, lineNumbers.width
                                                        + Theme.space5) : Theme.space7
            // Room under the last line for typewriter scrolling to bring it to the middle.
            bottomPadding: Settings.typewriter && !root.dataFile ? Math.max(Theme.space7,
                                                                            flick.height / 2) :
                                                                   Theme.space7
            spacing: Theme.space5

            Row {
                width: parent.width - parent.leftPadding - parent.rightPadding
                spacing: Theme.space3

                // The buttons beside the title line up with its first line's letters, not the
                // middle of the whole title, which a long one wraps and the font's descent pulls
                // down.
                FontMetrics {
                    id: titleMetrics
                    font: title.font
                }
                // The title at its full size, which a long word makes smaller.
                readonly property font titleFont: Qt.font({
                                                              "family": Theme.displayFontFamily,
                                                              "pixelSize": Theme.text2xl,
                                                              "weight": Theme.weightBold
                                                          })
                readonly property real firstLineMiddle: {
                    const letters = titleMetrics.tightBoundingRect("H")
                    return title.y + titleMetrics.ascent + letters.y + letters.height / 2
                }

                TextInput {
                    id: title
                    objectName: "title"

                    /// The title as last shown, to tell one typed in from one only clicked into.
                    property string shown

                    function show(value) {
                        text = value
                        shown = value
                    }

                    width: parent.width
                    readOnly: !Vault.writable
                    wrapMode: TextInput.Wrap
                    color: Theme.text
                    selectionColor: Theme.tint(Theme.accent, 0.4)
                    selectedTextColor: Theme.text
                    font.family: parent.titleFont.family
                    // Smaller, down to the next size, when a word would not fit whole.
                    font.pixelSize: AppTheme.fittingPixelSize(text, parent.titleFont, width,
                                                              Theme.textXl)
                    font.weight: parent.titleFont.weight
                    selectByMouse: true
                    Accessible.name: qsTr("Title")
                    onEditingFinished: {
                        if (text.trim() === "" || text === shown)
                            show(Vault.currentTitle)
                        else if (text !== Vault.currentTitle)
                            Vault.renameCurrent(text)
                    }
                    Keys.onReturnPressed: root.editBody()
                    Keys.onEscapePressed: {
                        show(Vault.currentTitle)
                        root.editBody()
                    }
                    // With no typing of its own left to undo, a rename is taken back, or done
                    // again.
                    Keys.onPressed: event => {
                        if (event.matches(StandardKey.Undo) && !canUndo && Vault.undoRenames()) {
                            Vault.undo()
                            event.accepted = true
                        } else if (event.matches(StandardKey.Redo) && !canRedo && Vault.redoRenames(
                                       )) {
                            Vault.redo()
                            event.accepted = true
                        }
                    }
                }
            }

            // The note's file in the vault, for debugging, with developer mode on.
            Row {
                objectName: "notePath"
                visible: Settings.developerMode && Vault.current !== ""
                width: parent.width - parent.leftPadding - parent.rightPadding
                spacing: Theme.space2

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - copyPath.width - parent.spacing
                    text: Vault.current
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    color: Theme.textMuted
                    font.family: Theme.monoFontFamily
                    font.pixelSize: Theme.textXs
                }
                PillButton {
                    id: copyPath
                    anchors.verticalCenter: parent.verticalCenter
                    label: qsTr("Copy")
                    Accessible.name: qsTr("Copy the path")
                    onClicked: Support.copyText(Vault.current)
                }
            }

            // Another version of this note was kept beside it, and waits to be looked at.
            Rectangle {
                id: conflictBanner

                objectName: "conflictBanner"
                readonly property var copies: Vault.currentConflicts
                readonly property var first: copies.length > 0 ? copies[0] : null

                width: parent.width - parent.leftPadding - parent.rightPadding
                height: bannerRow.implicitHeight + 2 * Theme.space3
                visible: first !== null
                radius: Theme.radiusMd
                color: Theme.tint(Theme.accent, 0.15)
                border.color: Theme.accent

                Row {
                    id: bannerRow

                    anchors {
                        left: parent.left
                        right: parent.right
                        verticalCenter: parent.verticalCenter
                        margins: Theme.space3
                    }
                    spacing: Theme.space3

                    Text {
                        width: parent.width - compare.width - parent.spacing
                        anchors.verticalCenter: parent.verticalCenter
                        wrapMode: Text.Wrap
                        text: {
                            const banner = conflictBanner
                            if (!banner.first)
                                return ""
                            const where = [banner.first.from !== "" ? qsTr("from %1").arg(
                                                                          banner.first.from) : "",
                                           banner.first.when].filter(part => part !== "").join(", ")
                            const kept = banner.copies.length === 1 ? qsTr(
                                                                          "Another version of this note was kept beside it") :
                                                                      qsTr("%1 other versions of this note were kept beside it").arg(
                                                                          banner.copies.length)
                            return where !== "" ? kept + " (" + where + ")." : kept + "."
                        }
                        // Names in it come from file names, which another computer may have chosen.
                        textFormat: Text.PlainText
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    StickerButton {
                        id: compare

                        objectName: "compareConflict"
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Compare...")
                        onClicked: resolver.openFor(conflictBanner.first)
                    }
                }
            }

            // The type just given to a note that has text of its own offers its template's
            // sections, rather than adding them unasked.
            Rectangle {
                id: templateOffer

                /// The note it was offered for, so it goes when another is shown.
                property string note

                objectName: "templateOffer"
                width: parent.width - parent.leftPadding - parent.rightPadding
                height: offerRow.implicitHeight + 2 * Theme.space3
                visible: note !== "" && note === Vault.current && root.noteType !== ""
                radius: Theme.radiusMd
                color: Theme.tint(Theme.accent, 0.15)
                border.color: Theme.accent

                Row {
                    id: offerRow

                    anchors {
                        left: parent.left
                        right: parent.right
                        verticalCenter: parent.verticalCenter
                        margins: Theme.space3
                    }
                    spacing: Theme.space3

                    Text {
                        width: parent.width - addSections.width - notNow.width - 2 * parent.spacing
                        anchors.verticalCenter: parent.verticalCenter
                        wrapMode: Text.Wrap
                        text: qsTr("%1 has a template with sections this note could take.").arg(
                                  root.noteType)
                        textFormat: Text.PlainText
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    StickerButton {
                        id: addSections

                        objectName: "addTemplateSections"
                        anchors.verticalCenter: parent.verticalCenter
                        accent: true
                        text: qsTr("Add the sections")
                        onClicked: {
                            templateOffer.note = ""
                            Vault.applyTypeTemplate()
                        }
                    }
                    StickerButton {
                        id: notNow

                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Not now")
                        onClicked: templateOffer.note = ""
                    }
                }
            }

            // The note's properties, in place of the front matter they are written in, which
            // Source shows as text.
            PropertiesPanel {
                id: propertiesPanel

                // The text below moves at once, before anything scrolls to a place in it.
                onVisibleChanged: page.forceLayout()
                onHeightChanged: page.forceLayout()

                width: parent.width - parent.leftPadding - parent.rightPadding
                // On every note to be changed, with its type to set when it has no front matter
                // yet; Read shows it only when there is some. Focused on a section, the note's
                // own properties are put away with the rest.
                visible: !root.dataFile && !Settings.sourceMode && (rows.length > 0 || !readOnly)
                         && styler.focus.start === undefined
                rows: styler.properties
                readOnly: root.readShown || !Vault.writable
                onTypePicked: name => {
                    if (Vault.setType(name).offerTemplate)
                        root.offerTypeTemplate()
                }
                onTextRequested: Settings.sourceMode = true
            }

            Text {
                width: parent.width - parent.leftPadding - parent.rightPadding
                visible: Vault.problem !== ""
                text: Vault.problem
                wrapMode: Text.WordWrap
                color: Theme.danger
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textMd
                font.weight: Theme.weightStrong
            }

            // Where a data file stops reading as its kind; a click goes there.
            Text {
                id: dataProblem

                objectName: "dataProblem"
                width: parent.width - parent.leftPadding - parent.rightPadding
                visible: root.dataFile && dataStyler.problem.line !== undefined
                text: visible ? qsTr("Line %1, column %2: %3").arg(dataStyler.problem.line).arg(
                                    dataStyler.problem.column).arg(dataStyler.problem.message) : ""
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
                color: Theme.danger
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textSm
                font.weight: Theme.weightStrong

                TapHandler {
                    onTapped: {
                        body.forceActiveFocus()
                        body.cursorPosition = Math.min(dataStyler.problemPosition(), body.length)
                    }
                }
                HoverHandler {
                    cursorShape: Qt.PointingHandCursor
                }
            }

            DataTableView {
                id: tableView

                objectName: "tableView"
                visible: root.tableShown
                editable: Vault.writable && !Settings.readMode
                width: parent.width - parent.leftPadding - parent.rightPadding
                // The rest of the window below the title, scrolled inside the table.
                height: Math.max(240, flick.height - title.height - 2 * page.padding - page.spacing)
                records: tableModel
            }

            // The note drawn to read, in place of the text to write in.
            TextEdit {
                id: reader

                objectName: "reader"
                visible: Settings.readMode && !root.dataFile
                width: parent.width - parent.leftPadding - parent.rightPadding
                readOnly: true
                // NoteReader draws the document itself; the TextEdit only shows it.
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                color: Theme.text
                selectionColor: Theme.tint(Theme.accent, 0.4)
                selectedTextColor: Theme.text
                font.family: root.noteFamily
                font.pixelSize: root.noteSize
                selectByMouse: true
                // Read, not written: the keys select, and nothing they type changes the note.
                selectByKeyboard: true
                Accessible.name: qsTr("Note, to read")
                onLinkActivated: link => root.openLink(link)
                // A match found, or a selection moved by the keys, is scrolled to. A click leaves
                // the view where it is, as there is no cursor to show; a drag past its edge follows.
                onCursorRectangleChanged: {
                    if (visible && !root.held && !pointing)
                        flick.reveal(cursorRectangle, reader)
                }
                /// Whether the mouse is down on the text, within the view.
                readonly property bool pointing: readPointer.active && flick.contains(
                                                     flick.mapFromItem(reader,
                                                                       readPointer.point.position))
                PointHandler {
                    id: readPointer

                    acceptedButtons: Qt.LeftButton
                }
                // Ctrl+/ goes back to writing, in the mode it switches to, as it does there.
                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Slash && event.modifiers === Qt.ControlModifier) {
                        root.format("source", "")
                        event.accepted = true
                    } else if (event.matches(StandardKey.Copy) && reader.selectedText !== "") {
                        // Without the characters standing in for task boxes and pictures.
                        reading.copy(reader.selectionStart, reader.selectionEnd)
                        event.accepted = true
                    } else if (Settings.viMode && root.readKey(event)) {
                        event.accepted = true
                    }
                }

                NoteReader {
                    id: reading
                    objectName: "reading"
                    folded: root.folded
                    attachmentShows: Settings.attachmentShows
                    // Drawn, the line kept from writing goes back at the top.
                    onRendered: {
                        if (root.lineToKeep > 0 && root.readShown) {
                            root.readDrawn = true
                            root.placeTopLine()
                            topLineTimer.restart()
                        }
                    }

                    document: reader.textDocument
                    text: Settings.readMode && !root.dataFile ? Vault.currentText : ""
                    fontFamily: root.noteFamily
                    pixelSize: reader.font.pixelSize
                    pixelRatio: Screen.devicePixelRatio
                    width: reader.width
                }
                /// Whether `point`, in the reader, is on a to-do's checkbox, left of its text.
                function onCheckbox(point) {
                    const task = reading.taskAt(positionAt(point.x, point.y))
                    return task.line !== undefined && point.x < positionToRectangle(Math.min(task.textStart,
                                                                                             length)).x
                }

                // Reading is not typing: the arrow, and the hand over what a click acts on.
                HoverHandler {
                    id: readHover
                    objectName: "readHover"
                    cursorShape: reader.hoveredLink !== "" || (Vault.writable && reader.onCheckbox(
                                                                   readHover.point.position))
                                 ? Qt.PointingHandCursor : Qt.ArrowCursor
                }
                CodeBackdrops {
                    view: reader
                    runs: reading.codeRuns
                    padding: reading.codePadding
                }
                QuoteBars {
                    view: reader
                    runs: reading.quoteRuns
                    indent: reading.quoteIndent
                }
                CalloutIcons {
                    view: reader
                    callouts: reading.callouts
                }
                FoundMarks {
                    view: reader
                    matches: reading.found
                }
                FoldArrows {
                    view: reader
                    folds: reading.folds
                    room: page.x + page.leftPadding
                    onToggled: (key, fold) => root.setFold(key, fold)
                }
                // A sound embedded on a line of its own plays there, as in the editor.
                Repeater {
                    id: readPlayers

                    readonly property var sounds: reading.sounds.filter(each => !each.video &&
                                                                                !each.web &&
                                                                                !each.card)

                    model: sounds.length

                    AudioPlayer {
                        required property int index
                        readonly property var sound: readPlayers.sounds[index] ?? ({})
                        readonly property rect line: {
                            void reader.width
                            void reader.contentHeight
                            return reader.positionToRectangle(Math.min(sound.position ?? 0,
                                                                       reader.length))
                        }

                        objectName: "readAudioPlayer"
                        x: line.x
                        y: line.y + (line.height - height) / 2
                        width: sound.width ?? 0
                        height: sound.height ?? 0
                        source: sound.source ?? ""
                    }
                }
                // A video too.
                Repeater {
                    id: readVideos

                    readonly property var videos: reading.sounds.filter(each => each.video)

                    model: videos.length

                    VideoPlayer {
                        required property int index
                        readonly property var video: readVideos.videos[index] ?? ({})
                        readonly property rect line: {
                            void reader.width
                            void reader.contentHeight
                            return reader.positionToRectangle(Math.min(video.position ?? 0,
                                                                       reader.length))
                        }

                        objectName: "readVideoPlayer"
                        x: line.x
                        y: line.y + (line.height - height) / 2
                        width: video.width ?? 0
                        height: video.height ?? 0
                        source: video.source ?? ""
                    }
                }
                // A video on the web too, as a card until played.
                Repeater {
                    id: readWebVideos

                    readonly property var videos: reading.sounds.filter(each => each.web)

                    model: videos.length

                    WebVideo {
                        required property int index
                        readonly property var video: readWebVideos.videos[index] ?? ({})
                        readonly property rect line: {
                            void reader.width
                            void reader.contentHeight
                            return reader.positionToRectangle(Math.min(video.position ?? 0,
                                                                       reader.length))
                        }

                        objectName: "readWebVideo"
                        x: line.x
                        y: line.y + (line.height - height) / 2
                        width: video.width ?? 0
                        height: video.height ?? 0
                        site: video.site ?? ""
                        link: video.link ?? ""
                        embed: video.embed ?? ""
                    }
                }
                // An attachment shown as a card, as in the editor.
                Repeater {
                    id: readCards

                    readonly property var cards: reading.sounds.filter(each => each.card)

                    model: cards.length

                    AttachmentCard {
                        required property int index
                        readonly property var card: readCards.cards[index] ?? ({})
                        readonly property rect line: {
                            void reader.width
                            void reader.contentHeight
                            return reader.positionToRectangle(Math.min(card.position ?? 0,
                                                                       reader.length))
                        }

                        objectName: "readAttachmentCard"
                        x: line.x
                        y: line.y + (line.height - height) / 2
                        width: card.width ?? 0
                        height: card.height ?? 0
                        path: card.path ?? ""
                        kind: card.kind ?? ""
                        name: card.name ?? ""
                        type: card.type ?? ""
                        size: card.size ?? ""
                    }
                }
                // A click on a checkbox, left of its text, moves it on in the note: open, done,
                // cancelled, open again.
                TapHandler {
                    enabled: Vault.writable
                    onTapped: point => {
                        if (!reader.onCheckbox(point.position))
                            return
                        const task = reading.taskAt(reader.positionAt(point.position.x,
                                                                      point.position.y))
                        Vault.cycleTask(Vault.current, task.line, task.text)
                    }
                }
                // A right click offers what reading allows: copying.
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: point => readMenu.popup(reader, point.position.x, point.position.y)
                }
                MenuCard {
                    id: readMenu

                    objectName: "readMenu"
                    minimumWidth: 200

                    MenuEntry {
                        objectName: "readCopy"
                        text: qsTr("Copy")
                        enabled: reader.selectedText !== ""
                        onTriggered: reading.copy(reader.selectionStart, reader.selectionEnd)
                    }
                    MenuEntry {
                        objectName: "readSelectAll"
                        text: qsTr("Select all")
                        onTriggered: reader.selectAll()
                    }
                }
            }

            TextEdit {
                id: body

                objectName: "body"
                visible: (!Settings.readMode || root.dataFile) && !root.tableShown

                width: parent.width - parent.leftPadding - parent.rightPadding
                readOnly: !Vault.writable
                wrapMode: TextEdit.Wrap
                textFormat: TextEdit.PlainText
                color: Theme.text
                selectionColor: Theme.tint(Theme.accent, 0.4)
                selectedTextColor: Theme.text
                font.family: root.dataFile ? root.monoFamily : root.noteFamily
                font.pixelSize: root.noteSize

                selectByMouse: true
                persistentSelection: true
                // While the mouse is down on the text, the cursor goes where it points.
                PointHandler {
                    id: bodyPointer

                    acceptedButtons: Qt.LeftButton
                }
                // As wide as the indent Settings chooses, in the note's own spaces.
                tabStopDistance: noteSpaces.advanceWidth(" ") * Settings.indentWidth
                Accessible.name: qsTr("Note")
                /// The text as last heard of. Restyling, as when the spelling dictionary
                /// arrives, says the text changed too, though none of it did.
                property string heard
                onTextChanged: {
                    if (text === heard)
                        return
                    heard = text
                    styler.cursorLineDrawn = false
                    // An edit along the cursor's line opens its link; one that adds or takes
                    // away lines, as deleting one does, leaves the next line's picture drawn.
                    const lines = styler.lineAt(length)
                    if (styler.lineAt(cursorPosition) === lastLine && lines === editedLines)
                        styler.embedOpen = true
                    editedLines = lines
                    if (root.loading || root.loaded !== Vault.current)
                        return
                    Vault.edit(text)
                    if (root.dataFile && !root.tableShown)
                        tableCheck.restart()
                    // Once the cursor has moved too, so it is read where the typing ended. Only for
                    // typing: a change vi makes in normal mode, as cw does before insert mode,
                    // offers nothing.
                    if (typing)
                        Qt.callLater(findSuggestions)
                }
                // The find bar's match is shown though the find field has the keys.
                onCursorRectangleChanged: {
                    if (activeFocus || !findBar.visible)
                        flick.follow(cursorRectangle)
                    else if (!root.held)
                        flick.reveal(cursorRectangle)
                }
                onActiveFocusChanged: {
                    // A note that is only front matter gets its line to type on as it is gone
                    // into, with the cursor already at its end.
                    root.keepOutOfFrontMatter()
                    if (!activeFocus && vi.mode === "visual")
                        vi.mode = "normal"
                    // Leaving the note tidies the line, as leaving the line does.
                    if (!activeFocus && cursorLine >= 0 && !readOnly && !root.loading)
                        styler.tidyTaskLine(cursorLine)
                }
                // One cursor for every vi mode, never swapped for the built-in one, which can be
                // left drawn where it was.
                cursorDelegate: Settings.viMode ? blockCursor : null
                onContentHeightChanged: layoutTick++
                onWidthChanged: layoutTick++

                /// Bumped when lines may have moved, so the images find their lines again.
                property int layoutTick: 0

                /// Where the link target being typed starts, or -1, and the one Escape put away.
                property int linkStart: -1
                property int dismissedLink: -1

                /// Offers notes for the link target being typed at the cursor, if any. Only typing
                /// asks, so moving through an existing link leaves Return and Tab alone.
                function findLink() {
                    const query = typing && selectionStart === selectionEnd ? styler.linkTargetAt(
                                                                                  cursorPosition) : (
                                                                                  {})
                    linkStart = query.start === undefined ? -1 : query.start
                    if (linkStart < 0 || linkStart === dismissedLink) {
                        if (linkStart < 0)
                            dismissedLink = -1
                        linkPopup.items = []
                        return
                    }
                    Vault.linkSuggestions.query = query.text
                    // Days, as Today or next friday, link to their daily notes, made or not.
                    linkPopup.items = Vault.daySuggestions(query.text).concat(
                                Vault.linkSuggestions.suggestions(8))
                    linkPopup.highlighted = 0
                }

                function pickLink(index) {
                    const item = linkPopup.items[index]
                    if (item)
                        root.format("linkTarget", Vault.linkTargetTo(item.path) + "\n" + item.text)
                }

                /// Where the emoji name being typed starts, at its colon, or -1, and the one
                /// Escape put away.
                property int emojiStart: -1
                property int dismissedEmoji: -1

                /// Offers emoji for the name being typed after a colon, as for links.
                function findEmoji() {
                    const query = typing && selectionStart === selectionEnd && linkStart < 0
                          ? styler.emojiAt(cursorPosition) : ({})
                    emojiStart = query.start === undefined ? -1 : query.start
                    if (emojiStart < 0 || emojiStart === dismissedEmoji) {
                        if (emojiStart < 0)
                            dismissedEmoji = -1
                        emojiPopup.items = []
                        return
                    }
                    emojiPopup.items = Emoji.suggestions(query.text, 8).map(each => ({
                        "text": each.emoji,
                        "detail": each.name
                    }))
                    emojiPopup.highlighted = 0
                }

                /// Where the to-do marker being typed starts, at its @, or -1, and the one Escape
                /// put away.
                property int markerStart: -1
                property int dismissedMarker: -1

                /// Offers to-do markers, @weekly, @due and the rest, after an @ on a to-do's line.
                function findMarker() {
                    const query = typing && selectionStart === selectionEnd && linkStart < 0
                          && emojiStart < 0 ? styler.markerAt(cursorPosition) : ({})
                    markerStart = query.start === undefined ? -1 : query.start
                    if (markerStart < 0 || markerStart === dismissedMarker) {
                        if (markerStart < 0)
                            dismissedMarker = -1
                        markerPopup.items = []
                        return
                    }
                    markerPopup.items = styler.markerSuggestions(query.text).map(each => ({
                        "text": each.shown,
                        "detail": each.detail,
                        "marker": each.text
                    }))
                    markerPopup.highlighted = 0
                }

                /// Where the slash command being typed starts, at its /, or -1, the one Escape put
                /// away, and the commands it offers, read when it starts.
                property int slashStart: -1
                property int dismissedSlash: -1
                property var slashCommands: []

                /// Offers slash commands after a / at a line's start or after a space.
                function findSlash() {
                    const query = typing && selectionStart === selectionEnd && linkStart < 0
                          && emojiStart < 0 && markerStart < 0 && !root.dataFile ? styler.slashAt(
                                                                                       cursorPosition) :
                                                                                   ({})
                    const start = query.start === undefined ? -1 : query.start
                    if (start !== slashStart && start >= 0)
                        slashCommands = root.slashCatalog()
                    slashStart = start
                    if (slashStart < 0 || slashStart === dismissedSlash) {
                        if (slashStart < 0)
                            dismissedSlash = -1
                        slashPopup.items = []
                        return
                    }
                    const typed = query.text.toLowerCase()
                    // `/callout tip` names a callout's type after the word.
                    slashPopup.items = slashCommands.filter(each => typed === "" || each.words.split(
                                                                        " ").some(word
                                                                                  => word.startsWith(
                                                                                         typed))
                                                                    || each.text.toLowerCase(
                                                                        ).includes(typed) || (
                                                                        each.phrase
                                                                        ?? "").startsWith(typed))
                    slashPopup.highlighted = 0
                }

                /// Takes the / and what was typed after it away, then does what was picked.
                function pickSlash(index) {
                    const item = slashPopup.items[index]
                    if (!item)
                        return
                    const start = slashStart
                    slashPopup.items = []
                    dismissedSlash = -1
                    styler.replace(start, cursorPosition, "")
                    cursorPosition = start
                    root.runSlash(item)
                }

                /// Where the footnote label being typed starts, just after its [^, or -1, and the
                /// one Escape put away.
                property int footnoteStart: -1
                property int dismissedFootnote: -1

                /// Offers the note's footnote labels after a [^.
                function findFootnote() {
                    const query = typing && selectionStart === selectionEnd && linkStart < 0
                          && emojiStart < 0 && markerStart < 0 ? styler.footnoteAt(cursorPosition) :
                                                                 ({})
                    footnoteStart = query.start === undefined ? -1 : query.start
                    if (footnoteStart < 0 || footnoteStart === dismissedFootnote) {
                        if (footnoteStart < 0)
                            dismissedFootnote = -1
                        footnotePopup.items = []
                        return
                    }
                    footnotePopup.items = styler.footnoteSuggestions(query.text).map(each => ({
                        "text": each.label,
                        "detail": each.text,
                        "label": each.label
                    }))
                    footnotePopup.highlighted = 0
                }

                /// Writes the label chosen and closes the mark, over a ] already there.
                function pickFootnote(index) {
                    const item = footnotePopup.items[index]
                    if (!item)
                        return
                    const start = footnoteStart
                    const close = getText(cursorPosition, cursorPosition + 1) === "]" ? 1 : 0
                    footnotePopup.items = []
                    dismissedFootnote = start
                    styler.replace(start, cursorPosition + close, item.label + "]")
                    cursorPosition = start + item.label.length + 1
                }

                /// Text is being typed: the note has the keys, can change, and in vi mode is in
                /// insert mode, so suggestions are offered only then.
                readonly property bool typing: activeFocus && !readOnly && (!Settings.viMode
                                                                            || vi.mode === "insert")

                /// Looks again for what to suggest, as after a keystroke.
                function findSuggestions() {
                    findLink()
                    findEmoji()
                    findMarker()
                    findSlash()
                    findFootnote()
                    findFrontMatter()
                }

                /// Where the front matter key or value being typed starts, or -1, and the one
                /// Escape put away.
                property int frontMatterStart: -1
                property int dismissedFrontMatter: -1
                property string frontMatterKind

                /// Offers keys at the start of a front matter line, and values after one.
                function findFrontMatter() {
                    const query = typing && !root.dataFile && selectionStart === selectionEnd
                          && linkStart < 0 && emojiStart < 0 && markerStart < 0 ? styler.frontMatterAt(
                                                                                      cursorPosition) :
                                                                                  ({})
                    frontMatterStart = query.start === undefined ? -1 : query.start
                    if (frontMatterStart < 0 || frontMatterStart === dismissedFrontMatter) {
                        if (frontMatterStart < 0)
                            dismissedFrontMatter = -1
                        frontMatterPopup.items = []
                        return
                    }
                    frontMatterKind = query.kind
                    let items = []
                    if (query.kind === "value" && query.key === "lang") {
                        const typed = query.text.toLowerCase()
                        items = styler.languages().filter(lang => lang.toLowerCase().startsWith(
                                                                      typed) && lang.toLowerCase()
                                                                  !== typed).slice(0, 8).map(lang
                                                                                             => ({
                                                                                                 "text": lang,
                                                                                                 "detail": ""
                                                                                             }))
                    } else {
                        items = Vault.frontMatterSuggestions(query.kind, query.key ?? "",
                                                             query.text)
                        // A day other than today is picked from a month, before one is typed.
                        if (query.kind === "value" && query.key === "created" && query.text === "")
                            items.push({
                                           "text": qsTr("Pick a date..."),
                                           "detail": "",
                                           "action": "date"
                                       })
                    }
                    frontMatterPopup.items = items
                    frontMatterPopup.highlighted = 0
                }

                /// Writes the key chosen, with its colon, or the value.
                function pickFrontMatter(index) {
                    const item = frontMatterPopup.items[index]
                    if (!item)
                        return
                    const start = frontMatterStart
                    if (item.action === "date") {
                        frontMatterPopup.items = []
                        dismissedFrontMatter = start
                        createdPicker.clicked()
                        return
                    }
                    const written = frontMatterKind === "key" ? item.text + ": " : item.text
                    frontMatterPopup.items = []
                    dismissedFrontMatter = start
                    styler.replace(start, cursorPosition, written)
                    cursorPosition = start + written.length
                }

                /// Writes the marker chosen, with a space after a whole one.
                function pickMarker(index) {
                    const item = markerPopup.items[index]
                    if (!item)
                        return
                    const start = markerStart
                    const marker = item.marker.endsWith(" ") ? item.marker : item.marker + " "
                    markerPopup.items = []
                    dismissedMarker = start
                    styler.replace(start, cursorPosition, marker)
                    cursorPosition = start + marker.length
                }

                /// Puts the emoji itself in place of the colon and name, not a shortcode.
                function pickEmoji(index) {
                    const item = emojiPopup.items[index]
                    if (!item)
                        return
                    const start = emojiStart
                    emojiPopup.items = []
                    styler.replace(start, cursorPosition, item.text)
                    cursorPosition = start + item.text.length
                }

                /// Handles a key while `popup` offers something; says whether it did.
                function suggestionKey(event, popup, pick, dismiss) {
                    const count = popup.items.length
                    switch (event.key) {
                    case Qt.Key_Down:
                        popup.highlighted = (popup.highlighted + 1) % count
                        return true
                    case Qt.Key_Up:
                        popup.highlighted = (popup.highlighted + count - 1) % count
                        return true
                    case Qt.Key_Return:
                    case Qt.Key_Enter:
                    case Qt.Key_Tab:
                        if (event.modifiers !== Qt.NoModifier && event.modifiers
                                !== Qt.KeypadModifier)
                            return false
                        pick(popup.highlighted)
                        return true
                    case Qt.Key_Escape:
                        dismiss()
                        return true
                    }
                    return false
                }

                // Moving out of the link being typed puts its notes away.
                /// The line the cursor was on, to tidy once it leaves it.
                property int cursorLine: -1

                /// Writes a to-do's days said in words, such as "@done yesterday", as dates on
                /// the line just left, where nothing moves under the cursor.
                function tidyLeftLine() {
                    const line = styler.lineAt(cursorPosition)
                    if (cursorLine >= 0 && line !== cursorLine && !readOnly && !root.loading)
                        styler.tidyTaskLine(cursorLine)
                    cursorLine = line
                }

                // A selection, as Select All makes, also stays out of the hidden front matter.
                onSelectionStartChanged: root.keepOutOfFrontMatter()
                /// The cursor moves only to stay in view of a scroll, so its line keeps its
                /// pictures rather than opening them to their text under the pointer.
                property bool followingView: false
                /// The line the cursor was last on and how many lines the note had then, and
                /// how many it had at the last edit, for opening a picture's link.
                property int lastLine: -1
                property int lastLines: -1
                property int editedLines: -1
                onCursorPositionChanged: {
                    if (!followingView)
                        styler.cursorLineDrawn = false
                    followingView = false
                    // A picture or card the cursor arrives on stays drawn, so passing over it
                    // moves nothing; a click, or moving or typing along its line, opens its link.
                    const line = styler.lineAt(cursorPosition)
                    const lines = styler.lineAt(length)
                    styler.embedOpen = line === lastLine && lines === lastLines
                            || bodyPointer.active
                    lastLine = line
                    lastLines = lines
                    root.keepOutOfFrontMatter()
                    // Going outside what is focused on shows the whole note again.
                    if (styler.focus.start !== undefined && !root.inFocus(cursorPosition))
                        styler.focused = ""
                    // Nothing typed or gone to stays out of sight.
                    if (!root.readShown)
                        root.unfoldAt(cursorPosition)
                    tidyLeftLine()
                    if (!root.loading)
                        Vault.cursorPosition = cursorPosition
                    if (linkPopup.items.length > 0 && styler.linkTargetAt(cursorPosition).start
                            !== linkStart)
                        linkPopup.items = []
                    if (emojiPopup.items.length > 0 && styler.emojiAt(cursorPosition).start
                            !== emojiStart)
                        emojiPopup.items = []
                    if (markerPopup.items.length > 0 && styler.markerAt(cursorPosition).start
                            !== markerStart)
                        markerPopup.items = []
                    if (footnotePopup.items.length > 0 && styler.footnoteAt(cursorPosition).start
                            !== footnoteStart)
                        footnotePopup.items = []
                    if (slashPopup.items.length > 0 && styler.slashAt(cursorPosition).start
                            !== slashStart)
                        slashPopup.items = []
                    if (frontMatterPopup.items.length > 0 && styler.frontMatterAt(
                                cursorPosition).start !== frontMatterStart)
                        frontMatterPopup.items = []
                }

                /// Puts `markdown` on lines of its own at `position`.
                function insertBlock(position, markdown) {
                    const place = Vault.placeBlock(text, position, markdown)
                    insert(place.position, place.text)
                    cursorPosition = place.cursor
                }

                Keys.onPressed: event => {
                    // Backspace at the start of the body would join it to the hidden front
                    // matter's closing line.
                    if (event.key === Qt.Key_Backspace && styler.hideFrontMatter && selectionStart
                            === selectionEnd && cursorPosition <= styler.bodyStart) {
                        event.accepted = true
                        return
                    }
                    // While notes are offered for a link, the arrows choose one and
                    // Return or Tab puts it in.
                    if (linkPopup.visible && body.suggestionKey(event, linkPopup, body.pickLink, ()
                                                                => {
                                                                    body.dismissedLink
                                                                            = body.linkStart
                                                                    linkPopup.items = []
                                                                })) {
                        event.accepted = true
                        return
                    }
                    // And the same for emoji after a colon.
                    if (emojiPopup.visible && body.suggestionKey(event, emojiPopup, body.pickEmoji, (
                                                                     ) => {
                                                                         body.dismissedEmoji
                                                                                 = body.emojiStart
                                                                         emojiPopup.items = []
                                                                     })) {
                        event.accepted = true
                        return
                    }
                    // And for to-do markers after an @.
                    if (markerPopup.visible && body.suggestionKey(event, markerPopup,
                                                                  body.pickMarker, () => {
                                                                      body.dismissedMarker
                                                                              = body.markerStart
                                                                      markerPopup.items = []
                                                                  })) {
                        event.accepted = true
                        return
                    }
                    // And for slash commands.
                    if (slashPopup.visible && body.suggestionKey(event, slashPopup, body.pickSlash, (
                                                                     ) => {
                                                                         body.dismissedSlash
                                                                                 = body.slashStart
                                                                         slashPopup.items = []
                                                                     })) {
                        event.accepted = true
                        return
                    }
                    // And for footnote labels after a [^.
                    if (footnotePopup.visible && body.suggestionKey(event, footnotePopup,
                                                                    body.pickFootnote, () => {
                                                                        body.dismissedFootnote
                                                                                = body.footnoteStart
                                                                        footnotePopup.items = []
                                                                    })) {
                        event.accepted = true
                        return
                    }
                    // And for front matter keys and values.
                    if (frontMatterPopup.visible && body.suggestionKey(event, frontMatterPopup,
                                                                       body.pickFrontMatter, () => {
                                                                           body.dismissedFrontMatter
                                                                                   = body.frontMatterStart
                                                                           frontMatterPopup.items
                                                                                   = []
                                                                       })) {
                        event.accepted = true
                        return
                    }
                    // Lists carry on and nest; elsewhere these keys do what they always do.
                    const listAction = root.listKey(event)
                    if (listAction !== "" && !body.inputMethodComposing && root.format(listAction,
                                                                                       "")) {
                        event.accepted = true
                        return
                    }
                    const action = root.formatKey(event)
                    if (action !== "") {
                        root.format(action, "")
                        event.accepted = true
                        return
                    }
                    // Ctrl+Shift+V pastes the plain text, as written.
                    if (event.key === Qt.Key_V && event.modifiers === (Qt.ControlModifier
                                                                       | Qt.ShiftModifier)) {
                        if (!readOnly)
                            paste()
                        event.accepted = true
                        return
                    }
                    if (!event.matches(StandardKey.Paste))
                        return
                    event.accepted = pasteFormatted()
                }

                /// Pastes as Ctrl+V does: an image on the clipboard becomes an attachment, a web
                /// page's text comes in as Markdown, and a web address over words links them.
                /// False for anything else, which pastes as plain text.
                function pasteFormatted() {
                    const markdown = Vault.pasteImage()
                    if (markdown === "") {
                        const pasted = Vault.pasteText(selectedText)
                        if (pasted.text === undefined || readOnly)
                            return false
                        const start = selectionStart
                        styler.replace(start, selectionEnd, pasted.text)
                        cursorPosition = start + pasted.text.length
                        return true
                    }
                    insertBlock(cursorPosition, markdown)
                    return true
                }

                FontMetrics {
                    id: noteSpaces
                    font: body.font
                }

                ViEditor {
                    id: vi

                    objectName: "vi"
                    target: body
                    viewport: flick
                    scrollMargin: Settings.viScrollMargin
                    // The view's own glides follow the cursor, so they leave it where it is.
                    holding: root.loading || flick.gliding
                    floor: styler.hideFrontMatter ? styler.bodyStart : 0
                    router: root.router
                    enabled: Settings.viMode
                    busy: linkPopup.visible
                    // As in Read mode, an open find bar goes first.
                    onLeaveRequested: findBar.visible ? findBar.close() : root.leftNote()
                    onFoldRequested: id => {
                        if (id === "toggleFold") {
                            const fold = root.foldAtCursor()
                            if (fold)
                                root.setFold(fold.key, !fold.folded)
                        } else {
                            root.foldAll(id === "noteFoldAll")
                        }
                    }
                    onFindRequested: id => {
                        if (id === "noteFind") {
                            root.find(false)
                            root.findFromVi = true
                        } else if (findBar.visible) {
                            findBar.step(id === "notePrevious")
                        }
                    }
                    onShiftRequested: (left, start, end) => {
                        const visual = vi.mode === "visual"
                        body.select(start, end)
                        root.format(left ? "shiftLeft" : "shiftRight", "")
                        // The cursor at the start of what moved, out of visual mode, as in vi.
                        body.cursorPosition = body.selectionStart
                        if (visual)
                            vi.mode = "normal"
                    }
                    onYanked: (start, end) => styler.flash(start, end)
                    onMatchesChanged: styler.setMatches(matches)
                    onCommandLineRequested: statusLine.openCommand()
                    // Leaving insert mode puts suggestions away; they come again with typing.
                    onFollowingView: {
                        body.followingView = true
                        styler.cursorLineDrawn = true
                    }
                    onModeChanged: {
                        styler.cursorLineDrawn = false
                        if (mode === "insert")
                            styler.embedOpen = true
                        if (mode !== "insert")
                            Qt.callLater(body.findSuggestions)
                    }
                    onHighlightsCleared: {
                        styler.setMatches([])
                        if (findBar.visible)
                            findBar.close()
                    }
                }

                // The text is read for a table once typing pauses, so Edit as table can say
                // whether it would work.
                Timer {
                    id: tableCheck
                    interval: 300
                    onTriggered: {
                        if (root.dataFile && !root.tableShown)
                            tableModel.text = body.text
                    }
                }

                DataTableModel {
                    id: tableModel

                    path: root.dataFile ? Vault.root + "/" + Vault.current : ""
                    // An edit in the table is the file's new text, which the text view shows too.
                    onEdited: text => {
                        root.loading = true
                        body.text = text
                        root.loading = false
                        Vault.edit(text)
                    }
                }

                DataStyler {
                    id: dataStyler

                    kind: root.dataFile ? Vault.currentKind : ""
                }

                // Line numbers in the margin left of the text, for the lines in view: always for a
                // data file, and for a note when asked for. A wrapped line has one number, and the
                // cursor's is in the accent color.
                Item {
                    id: lineNumbers

                    /// The cursor's line, from 1.
                    readonly property int cursorLine: {
                        void body.layoutTick
                        return lineNumbers.visible && body.textDocument ? dataStyler.lineNumberAt(
                                                                              body.textDocument,
                                                                              body.cursorPosition) :
                                                                          0
                    }

                    objectName: "gutter"
                    z: -1
                    visible: root.dataFile || Settings.lineNumbers
                    x: -width - Theme.space4
                    // As wide as the last line's number, which wrapping, and so this width,
                    // cannot change.
                    width: digits.advanceWidth(String(Math.max(body.textDocument
                                                               ? dataStyler.lineNumberAt(
                                                                     body.textDocument,
                                                                     body.length) : 0, 99)))
                    height: body.height

                    FontMetrics {
                        id: digits
                        font.family: Theme.monoFontFamily
                        font.pixelSize: Theme.textSm
                    }
                    FontMetrics {
                        id: lineMetrics
                        font: body.font
                    }
                    Repeater {
                        model: {
                            void body.layoutTick
                            // Lines hidden or shown move the rest, as the front matter does.
                            void styler.hideFrontMatter
                            void styler.folds
                            if (!lineNumbers.visible || !body.textDocument)
                                return []
                            const top = flick.contentY - page.y - body.y
                            return dataStyler.lineTops(body.textDocument, top, top + flick.height)
                        }

                        Text {
                            required property var modelData

                            // None for a line folded away under a drawn diagram or math, and
                            // at the top of one as tall as a drawing.
                            visible: modelData.height >= lineMetrics.height / 2
                            width: lineNumbers.width
                            height: Math.min(modelData.height, 2 * lineMetrics.height)
                            y: body.topPadding + modelData.y
                            horizontalAlignment: Text.AlignRight
                            verticalAlignment: Text.AlignVCenter
                            text: modelData.number
                            color: modelData.number === lineNumbers.cursorLine ? Theme.accent :
                                                                                 Theme.textFaint
                            font.family: Theme.monoFontFamily
                            font.pixelSize: Theme.textSm
                            font.weight: modelData.number === lineNumbers.cursorLine
                                         ? Theme.weightBold : Font.Normal
                        }
                    }
                }

                // The bracket by the cursor and the one it pairs with.
                Repeater {
                    model: root.dataFile && body.activeFocus ? dataStyler.brackets(
                                                                   body.cursorPosition) : []

                    Rectangle {
                        required property int modelData
                        readonly property rect at: {
                            void body.layoutTick
                            return body.positionToRectangle(Math.min(modelData, body.length))
                        }

                        z: -1
                        x: at.x
                        y: at.y
                        width: digits.averageCharacterWidth
                        height: at.height
                        radius: Theme.radiusSm
                        color: Theme.tint(Theme.accent, 0.35)
                    }
                }

                Component {
                    id: blockCursor

                    // A block over the character, or a bar before it while inserting.
                    Rectangle {
                        objectName: "blockCursor"
                        width: vi.mode === "insert" ? 2 : Math.max(2, glyphs.averageCharacterWidth)
                        visible: body.activeFocus
                        color: Theme.accent
                        opacity: vi.mode === "insert" ? 1 : AppTheme.blockCursorOpacity

                        FontMetrics {
                            id: glyphs
                            font: body.font
                        }
                    }
                }

                // The card of notes for a link sits under the cursor, kept inside the note.
                Item {
                    x: Math.max(0, Math.min(body.cursorRectangle.x, body.width - width))
                    y: body.cursorRectangle.y
                    width: Math.min(320, body.width)
                    height: body.cursorRectangle.height

                    SuggestionPopup {
                        id: linkPopup

                        // Notes show their type.

                        iconFor: item => AppTheme.typeIcon(Vault.typeLooks, item)
                        wanted: body.activeFocus
                        onPicked: index => body.pickLink(index)
                    }
                    SuggestionPopup {
                        id: emojiPopup
                        objectName: "emojiPopup"
                        wanted: body.activeFocus
                        onPicked: index => body.pickEmoji(index)
                    }
                    SuggestionPopup {
                        id: markerPopup
                        objectName: "markerPopup"
                        wanted: body.activeFocus
                        onPicked: index => body.pickMarker(index)
                    }
                    SuggestionPopup {
                        id: slashPopup
                        objectName: "slashPopup"
                        wanted: body.activeFocus
                        onPicked: index => body.pickSlash(index)
                    }
                    SuggestionPopup {
                        id: footnotePopup
                        objectName: "footnotePopup"
                        wanted: body.activeFocus
                        onPicked: index => body.pickFootnote(index)
                    }
                    // The month `created:` picks a day from, at the cursor; it writes the day there.
                    DatePicker {
                        id: createdPicker
                        // A day in words, as @due takes them.
                        dayNamed: words => Vault.dayNamed(words)

                        objectName: "createdPicker"
                        opacity: 0
                        width: 1
                        height: parent.height
                        // Only the month it opens is seen or reached; the button itself takes no
                        // click, which the editor's text under it should have.
                        enabled: false
                        activeFocusOnTab: false
                        focusPolicy: Qt.NoFocus
                        Accessible.ignored: true
                        // The value is read again where the cursor is, as the text may have
                        // changed while the month was open; elsewhere the day is not written.
                        onPicked: day => {
                            const value = styler.frontMatterAt(body.cursorPosition)
                            if (value.kind === "value" && value.key === "created") {
                                const written = day.toLocaleDateString(Qt.locale("C"), "yyyy-MM-dd")
                                styler.replace(value.start, body.cursorPosition, written)
                                body.cursorPosition = value.start + written.length
                            }
                            body.forceActiveFocus()
                        }
                    }
                    SuggestionPopup {
                        id: frontMatterPopup
                        // Notes show their type.
                        iconFor: item => AppTheme.typeIcon(Vault.typeLooks, item)
                        objectName: "frontMatterPopup"
                        wanted: body.activeFocus
                        onPicked: index => body.pickFrontMatter(index)
                    }
                }

                MarkdownStyler {
                    id: styler
                    objectName: "styler"
                    folded: root.folded
                    pixelRatio: Screen.devicePixelRatio
                    indentUnit: Settings.indentText

                    sourceMode: Settings.sourceMode
                    // The properties show the front matter in Styled and Read, so its lines are
                    // hidden there; Source shows them as text. The card also shows on a note with
                    // none, which has nothing to hide.
                    hideFrontMatter: propertiesPanel.visible && propertiesPanel.rows.length > 0
                    onHideFrontMatterChanged: root.keepOutOfFrontMatter()
                    onFrontMatterChanged: root.keepOutOfFrontMatter()
                    focusMode: Settings.focusMode
                    foldComments: margin.room
                    attachmentShows: Settings.attachmentShows
                    spellcheck: Settings.spellcheck && !root.dataFile
                    // The note's own language, else the vault's, else the desktop's.
                    language: styler.frontMatter.lang || (Vault.isOpen ? Vault.vaultSetting(
                                                                             "language") : "")
                    fontFamily: root.noteFamily
                    cursorPosition: body.activeFocus ? body.cursorPosition : -1
                    pixelSize: body.font.pixelSize
                    width: body.width - body.leftPadding
                }

                // The front matter's closing fence, at the top of the room its line keeps below
                // the front matter, written out once the cursor is on it.
                Text {
                    objectName: "frontMatterFence"

                    readonly property int at: root.dataFile || Settings.sourceMode ? -1 :
                                                                                     styler.closingFence
                    readonly property rect line: {
                        void body.layoutTick
                        return body.positionToRectangle(Math.max(0, Math.min(at, body.length)))
                    }

                    // Not while the properties show the front matter in its place.
                    visible: at >= 0 && !styler.hideFrontMatter
                    x: line.x
                    y: line.y
                    text: styler.closingFenceMark
                    color: Theme.textFaint
                    font.family: body.font.family
                    // As the highlighter sizes the rest of the front matter: two below the note's
                    // text, which zooming changes, so no fixed size of the theme's.
                    font.pixelSize: Math.max(body.font.pixelSize - 2, 8)
                }

                // Styled, not Source, where everything shows.
                FoldArrows {
                    view: body
                    folds: !root.dataFile && !Settings.sourceMode ? styler.folds : []
                    gutter: lineNumbers
                    room: page.x + page.leftPadding

                    onToggled: (key, fold) => root.setFold(key, fold)
                    onFocusRequested: key => root.focusOn(key)
                }
                Repeater {
                    model: root.unfolded(styler.images).filter(each => !each.audio && !each.video
                                                                       && !each.web && !each.card)

                    Image {
                        id: picture

                        required property var modelData

                        objectName: "notePicture"
                        /// The width while its corner is dragged, else 0.
                        property real dragWidth: 0

                        readonly property rect line: {
                            void body.layoutTick
                            // An edit can shorten the note before the list catches up.
                            return body.positionToRectangle(Math.min(modelData.position,
                                                                     body.length))
                        }

                        // Math within a line sits where its room is, in the middle of the line,
                        // on a whole pixel of the screen so it is not resampled.
                        x: styler.onPixel(modelData.inline ? line.x : body.leftPadding)
                        y: styler.onPixel(modelData.inline ? line.y + (line.height - height) / 2 :
                                                             line.y)
                        width: dragWidth > 0 ? dragWidth : modelData.width
                        height: dragWidth > 0 ? modelData.height * dragWidth / modelData.width :
                                                modelData.height
                        source: modelData.source
                        // Math is drawn at the screen's ratio, one of its pixels to each there;
                        // a picture is read at twice its size, and mipmapped to scale down well.
                        sourceSize: Qt.size(modelData.width * modelData.ratio, modelData.height
                                            * modelData.ratio)
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        smooth: true
                        mipmap: !modelData.math

                        HoverHandler {
                            id: pictureHover
                        }

                        // Dragging the corner gives the picture a width in its alt text, as |300.
                        Rectangle {
                            objectName: "pictureResize"
                            visible: picture.modelData.resizable === true && Vault.writable && (
                                         pictureHover.hovered || picture.dragWidth > 0)
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            anchors.margins: Theme.space1
                            width: AppTheme.resizeHandle
                            height: AppTheme.resizeHandle
                            radius: Theme.radiusSm
                            color: Theme.surface
                            border.color: Theme.border

                            MouseArea {
                                property real startX
                                property real startWidth

                                anchors.fill: parent
                                anchors.margins: -AppTheme.resizeHandleSlop
                                cursorShape: Qt.SizeFDiagCursor
                                preventStealing: true
                                onPressed: mouse => {
                                    startX = mapToItem(body, mouse.x, 0).x
                                    startWidth = picture.width
                                }
                                onPositionChanged: mouse => {
                                    const room = body.width - body.leftPadding - body.rightPadding
                                    picture.dragWidth = Math.max(AppTheme.imageMinWidth, Math.min(
                                                                     room, startWidth + mapToItem(
                                                                         body, mouse.x, 0).x
                                                                     - startX))
                                }
                                onReleased: {
                                    if (picture.dragWidth > 0)
                                        styler.resizeImage(picture.modelData.position, Math.round(
                                                               picture.dragWidth))
                                    picture.dragWidth = 0
                                }
                                onCanceled: picture.dragWidth = 0
                            }
                        }
                    }
                }

                CalloutIcons {
                    view: body
                    callouts: styler.callouts
                    tick: body.layoutTick
                    editing: true
                }

                // A sound embedded on a line of its own plays there.
                Repeater {
                    id: players

                    /// The sounds, a fresh list after every edit. The players are counted from it
                    /// rather than made from it, so typing elsewhere leaves one playing as it is.
                    readonly property var sounds: root.unfolded(styler.images).filter(each
                                                                                      => each.audio)

                    model: sounds.length

                    AudioPlayer {
                        required property int index
                        readonly property var sound: players.sounds[index] ?? ({})

                        readonly property rect line: {
                            void body.layoutTick
                            return body.positionToRectangle(Math.min(sound.position ?? 0,
                                                                     body.length))
                        }

                        objectName: "audioPlayer"
                        x: body.leftPadding
                        y: line.y
                        width: sound.width ?? 0
                        height: sound.height ?? 0
                        source: sound.source ?? ""
                    }
                }

                // A video embedded on a line of its own plays there, as a sound does.
                Repeater {
                    id: videoPlayers

                    readonly property var videos: root.unfolded(styler.images).filter(each
                                                                                      => each.video)

                    model: videos.length

                    VideoPlayer {
                        required property int index
                        readonly property var video: videoPlayers.videos[index] ?? ({})

                        readonly property rect line: {
                            void body.layoutTick
                            return body.positionToRectangle(Math.min(video.position ?? 0,
                                                                     body.length))
                        }

                        objectName: "videoPlayer"
                        x: body.leftPadding
                        y: line.y
                        width: video.width ?? 0
                        height: video.height ?? 0
                        source: video.source ?? ""
                    }
                }

                // A YouTube or Vimeo video embedded on a line of its own, as a card until played.
                Repeater {
                    id: webVideos

                    readonly property var videos: root.unfolded(styler.images).filter(each
                                                                                      => each.web)

                    model: videos.length

                    WebVideo {
                        required property int index
                        readonly property var video: webVideos.videos[index] ?? ({})

                        readonly property rect line: {
                            void body.layoutTick
                            return body.positionToRectangle(Math.min(video.position ?? 0,
                                                                     body.length))
                        }

                        objectName: "webVideo"
                        x: body.leftPadding
                        y: line.y
                        width: video.width ?? 0
                        height: video.height ?? 0
                        site: video.site ?? ""
                        link: video.link ?? ""
                        embed: video.embed ?? ""
                    }
                }

                // An attachment shown as a card, on a line of its own, opens in its own app.
                Repeater {
                    id: attachmentCards

                    readonly property var cards: root.unfolded(styler.images).filter(each
                                                                                     => each.card)

                    model: cards.length

                    AttachmentCard {
                        required property int index
                        readonly property var card: attachmentCards.cards[index] ?? ({})

                        readonly property rect line: {
                            void body.layoutTick
                            return body.positionToRectangle(Math.min(card.position ?? 0,
                                                                     body.length))
                        }

                        objectName: "attachmentCard"
                        x: body.leftPadding
                        y: line.y
                        width: card.width ?? 0
                        height: card.height ?? 0
                        path: card.path ?? ""
                        kind: card.kind ?? ""
                        name: card.name ?? ""
                        type: card.type ?? ""
                        size: card.size ?? ""
                    }
                }

                // The picture, player or card the cursor rests on is outlined, as its line's text
                // is hidden.
                Rectangle {
                    readonly property var embed: {
                        if (!body.activeFocus)
                            return undefined
                        const line = styler.lineAt(body.cursorPosition)
                        const onLine = each => styler.lineAt(each.position) === line
                        return root.unfolded(styler.images).find(onLine)
                    }
                    readonly property rect line: {
                        void body.layoutTick
                        if (!embed)
                            return Qt.rect(0, 0, 0, 0)
                        return body.positionToRectangle(Math.min(embed.position, body.length))
                    }

                    objectName: "embedCursor"
                    visible: embed !== undefined
                    x: body.leftPadding - 3
                    y: line.y - 3
                    width: (embed?.width ?? 0) + 6
                    height: (embed?.height ?? 0) + 6
                    radius: Theme.radiusMd + 3
                    color: "transparent"
                    border.color: Theme.accent
                    border.width: 2
                }

                // CriticMarkup comments as notes in the margin beside their lines, where the
                // window has room for them; otherwise they stay in the text.
                Item {
                    id: margin

                    readonly property real space: flick.width - (page.x + page.width)
                    readonly property bool room: space >= 180 && !root.dataFile
                    readonly property real noteWidth: Math.min(240, space - Theme.space4)
                    /// Each comment with where it goes, below the one before when they would meet.
                    readonly property var placed: {
                        void body.layoutTick
                        if (!room)
                            return []
                        const out = []
                        let below = -Infinity
                        for (const comment of root.unfolded(styler.comments)) {
                            const line = body.positionToRectangle(Math.min(comment.position,
                                                                           body.length))
                            const lines = Math.min(3, Math.max(1, Math.ceil(noteMetrics.advanceWidth(
                                                                                comment.text) / (
                                                                                noteWidth - 2
                                                                                * Theme.space2))))
                            const height = lines * noteMetrics.height + 2 * Theme.space2
                            const y = Math.max(line.y, below + Theme.space2)
                            out.push({
                                         "y": y,
                                         "height": height,
                                         "text": comment.text,
                                         "position": comment.position
                                     })
                            below = y + height
                        }
                        return out
                    }

                    x: body.width + Theme.space7 + Theme.space3
                    visible: room

                    FontMetrics {
                        id: noteMetrics
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }

                    Repeater {
                        model: margin.placed

                        Rectangle {
                            id: note

                            required property var modelData

                            objectName: "marginNote"
                            y: modelData.y
                            width: margin.noteWidth
                            height: modelData.height
                            radius: Theme.radiusMd
                            color: noteHover.hovered ? Theme.surfaceAlt : Theme.surface
                            border.color: Theme.border
                            Accessible.role: Accessible.Note
                            Accessible.name: modelData.text

                            Text {
                                anchors.fill: parent
                                anchors.margins: Theme.space2
                                wrapMode: Text.Wrap
                                maximumLineCount: 3
                                elide: Text.ElideRight
                                textFormat: Text.PlainText
                                text: note.modelData.text
                                color: Theme.textMuted
                                font: noteMetrics.font
                            }
                            HoverHandler {
                                id: noteHover
                                cursorShape: Qt.PointingHandCursor
                            }
                            Tip {
                                visible: noteHover.hovered
                                text: note.modelData.text
                            }
                            // To the comment, shown in its line to edit.
                            TapHandler {
                                onTapped: {
                                    body.forceActiveFocus()
                                    body.cursorPosition = note.modelData.position + 3
                                }
                            }
                        }
                    }
                }

                // Each table of contents, in the room its marker line keeps.
                Repeater {
                    model: root.unfolded(styler.contents)

                    Column {
                        id: contents

                        required property var modelData

                        readonly property rect line: {
                            void body.layoutTick
                            return body.positionToRectangle(Math.min(modelData.position,
                                                                     body.length))
                        }

                        objectName: "contents"
                        x: body.leftPadding
                        y: line.y
                        width: body.width - body.leftPadding

                        Text {
                            visible: contents.modelData.headings.length === 0
                            height: contents.modelData.rowHeight
                            verticalAlignment: Text.AlignVCenter
                            text: qsTr("The note's headings will be listed here.")
                            color: Theme.textFaint
                            font.family: root.noteFamily
                            font.pixelSize: body.font.pixelSize
                        }
                        Repeater {
                            model: contents.modelData.headings

                            // The whole row takes the click, its indent too.
                            Item {
                                id: entry

                                required property var modelData

                                objectName: "contentsEntry"
                                width: contents.width
                                height: contents.modelData.rowHeight
                                Accessible.role: Accessible.Link
                                Accessible.name: modelData.text

                                Text {
                                    anchors.fill: parent
                                    leftPadding: (entry.modelData.level - 1) * Theme.space5
                                    verticalAlignment: Text.AlignVCenter
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                    text: entry.modelData.text
                                    color: entryHover.hovered ? Theme.accent : Theme.text
                                    font.family: root.noteFamily
                                    font.pixelSize: body.font.pixelSize
                                    font.underline: entryHover.hovered
                                }
                                HoverHandler {
                                    id: entryHover
                                    cursorShape: Qt.PointingHandCursor
                                }
                                TapHandler {
                                    // Holds the press, so the editor under it moves nothing.
                                    gesturePolicy: TapHandler.ReleaseWithinBounds
                                    onTapped: {
                                        body.forceActiveFocus()
                                        body.cursorPosition = entry.modelData.position
                                    }
                                }
                            }
                        }
                    }
                }

                DropArea {
                    anchors.fill: parent
                    enabled: !body.readOnly
                    keys: ["text/uri-list"]
                    onDropped: drop => {
                        const markdown = Vault.attachFiles(drop.urls)
                        if (markdown === "")
                            return
                        body.insertBlock(body.positionAt(drop.x, drop.y), markdown)
                        drop.accept(Qt.CopyAction)
                    }
                }

                // A right click offers what editing the note takes: a misspelled word's
                // corrections first, then undo, the clipboard, and formatting for a selection.
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: point => {
                        const at = body.positionAt(point.position.x, point.position.y)
                        // Clicked outside what is selected, the cursor goes there, as a left
                        // click puts it.
                        if (at < body.selectionStart || at > body.selectionEnd
                                || body.selectionStart === body.selectionEnd)
                            body.cursorPosition = at
                        editMenu.word = styler.misspelledAt(at)
                        editMenu.popup(body, point.position.x, point.position.y)
                    }
                }
                MenuCard {
                    id: editMenu

                    /// The misspelled word clicked on, or nothing.
                    property var word: ({})
                    readonly property bool misspelled: word.word !== undefined
                    readonly property bool picked: body.selectionStart !== body.selectionEnd

                    objectName: "editMenu"
                    minimumWidth: 200

                    Repeater {
                        model: editMenu.misspelled ? (editMenu.word.suggestions || []) : []

                        MenuEntry {
                            required property string modelData
                            text: modelData
                            // A note Jot only reads stays as it is.
                            enabled: !body.readOnly
                            onTriggered: {
                                styler.replace(editMenu.word.start, editMenu.word.end, modelData)
                                body.cursorPosition = editMenu.word.start + modelData.length
                            }
                        }
                    }
                    MenuEntry {
                        visible: editMenu.misspelled && (editMenu.word.suggestions || []).length
                                 === 0
                        height: visible ? implicitHeight : 0
                        enabled: false
                        text: qsTr("No suggestions")
                    }
                    MenuEntry {
                        visible: editMenu.misspelled
                        height: visible ? implicitHeight : 0
                        text: qsTr("Add \"%1\" to the dictionary").arg(editMenu.word.word)
                        onTriggered: styler.acceptWord(editMenu.word.word, false)
                    }
                    MenuEntry {
                        visible: editMenu.misspelled
                        height: visible ? implicitHeight : 0
                        text: qsTr("Ignore it until Jot closes")
                        onTriggered: styler.acceptWord(editMenu.word.word, true)
                    }
                    MenuSeparator {
                        visible: editMenu.misspelled
                        height: visible ? implicitHeight : 0
                        contentItem: Rectangle {
                            implicitHeight: 1
                            color: Theme.border
                        }
                    }
                    MenuEntry {
                        objectName: "editUndo"
                        text: qsTr("Undo")
                        enabled: body.canUndo
                        onTriggered: body.undo()
                    }
                    MenuEntry {
                        objectName: "editRedo"
                        text: qsTr("Redo")
                        enabled: body.canRedo
                        onTriggered: body.redo()
                    }
                    MenuSeparator {
                        contentItem: Rectangle {
                            implicitHeight: 1
                            color: Theme.border
                        }
                    }
                    MenuEntry {
                        objectName: "editCut"
                        text: qsTr("Cut")
                        keys: qsTr("Ctrl+X")
                        enabled: editMenu.picked && !body.readOnly
                        onTriggered: body.cut()
                    }
                    MenuEntry {
                        objectName: "editCopy"
                        text: qsTr("Copy")
                        keys: qsTr("Ctrl+C")
                        enabled: editMenu.picked
                        onTriggered: body.copy()
                    }
                    MenuEntry {
                        objectName: "editPaste"
                        text: qsTr("Paste")
                        keys: qsTr("Ctrl+V")
                        enabled: body.canPaste && !body.readOnly
                        onTriggered: if (!body.pasteFormatted())
                                         body.paste()
                    }
                    MenuEntry {
                        objectName: "editPastePlain"
                        text: qsTr("Paste as plain text")
                        keys: shortcuts.keyText("pastePlain")
                        enabled: body.canPaste && !body.readOnly
                        onTriggered: body.paste()
                    }
                    MenuEntry {
                        objectName: "editSelectAll"
                        text: qsTr("Select all")
                        onTriggered: body.selectAll()
                    }
                    MenuEntry {
                        objectName: "editCancelTask"
                        readonly property var edit: editMenu.opened ? Vault.cancelledLineAt(
                                                                          body.text,
                                                                          body.cursorPosition) : (
                                                                          {})
                        visible: edit.start !== undefined
                        height: visible ? implicitHeight : 0
                        text: edit.text !== undefined && edit.text.includes("[-]") ? qsTr(
                                                                                         "Cancel to-do") :
                                                                                     qsTr("Open to-do again")
                        enabled: !body.readOnly
                        onTriggered: root.cancelTask()
                    }
                    MenuEntry {
                        objectName: "editMoveToNote"
                        text: editMenu.picked ? qsTr("Move selection to note...") : qsTr(
                                                    "Move section to note...")
                        enabled: !body.readOnly && !root.dataFile && (editMenu.picked || styler.sectionAt(
                                                                          body.cursorPosition).start
                                                                      !== undefined)
                        onTriggered: root.startMove()
                    }
                    MenuCard {
                        id: formatMenu

                        objectName: "editFormat"
                        title: qsTr("Format")
                        enabled: editMenu.picked && !body.readOnly && !root.dataFile

                        MenuEntry {
                            text: qsTr("Bold")
                            onTriggered: root.format("bold", "")
                        }
                        MenuEntry {
                            text: qsTr("Italic")
                            onTriggered: root.format("italic", "")
                        }
                        MenuEntry {
                            text: qsTr("Link")
                            onTriggered: root.format("link", "")
                        }
                        MenuEntry {
                            text: qsTr("Code")
                            onTriggered: root.format("code", "")
                        }
                    }
                }
                TapHandler {
                    acceptedModifiers: Qt.ControlModifier
                    onTapped: point => {
                        const hit = styler.hitAt(body.positionAt(point.position.x,
                                                                 point.position.y))

                        if (hit.kind === "link" || hit.kind === "url")
                            Vault.follow(hit.target)
                    }
                }
                TapHandler {
                    /// What was under the press, before the cursor came to its line and showed
                    /// the marks there, which moves what follows.
                    property var pressedHit: ({})

                    acceptedModifiers: Qt.NoModifier
                    onPressedChanged: if (pressed)
                                          pressedHit = styler.hitAt(body.positionAt(point.position.x,
                                                                                    point.position.y))
                    onTapped: point => {
                        // A footnote's mark goes to its definition.
                        if (pressedHit.kind === "footnote" && pressedHit.position >= 0) {
                            body.cursorPosition = pressedHit.position
                            return
                        }
                        if (body.readOnly)
                            return
                        const hit = styler.hitAt(body.positionAt(point.position.x,
                                                                 point.position.y))

                        if (hit.kind !== "task")
                            return
                        // Open to done, done to cancelled, cancelled to open again; the whole line
                        // is written again, with the next one above it when it repeats.
                        const edit = Vault.cycledLineAt(body.text, hit.position)
                        if (edit.start !== undefined)
                            styler.replace(edit.start, edit.end, edit.text)
                    }
                }
                HoverHandler {
                    id: hover

                    cursorShape: Qt.IBeamCursor
                    onPointChanged: previewTimer.restart()
                    onHoveredChanged: {
                        if (!hovered) {
                            previewTimer.stop()
                            preview.close()
                        }
                    }
                }

                // A link the pointer rests on shows the start of its note.
                Timer {
                    id: previewTimer

                    interval: 450
                    onTriggered: {
                        const at = body.positionAt(hover.point.position.x, hover.point.position.y)
                        const hit = styler.hitAt(at)
                        // A footnote's mark shows its text.
                        if (hit.kind === "footnote") {
                            preview.title = qsTr("Footnote")
                            preview.text = hit.target !== "" ? hit.target : qsTr(
                                                                   "Nothing defines this footnote yet.")
                            preview.x = Math.min(hover.point.position.x, body.width - preview.width)
                            preview.y = body.positionToRectangle(at).y + body.positionToRectangle(
                                        at).height + Theme.space2
                            preview.open()
                            return
                        }
                        if (hit.kind !== "link") {
                            preview.close()
                            return
                        }
                        const note = Vault.preview(hit.target)
                        if (!note.path) {
                            preview.close()
                            return
                        }
                        preview.title = note.title
                        preview.text = note.text
                        preview.x = Math.min(hover.point.position.x, body.width - preview.width)
                        preview.y = body.positionToRectangle(at).y + body.positionToRectangle(
                                    at).height + Theme.space2
                        preview.open()
                    }
                }

                LinkPreview {
                    id: preview
                }
            }

            Backlinks {
                width: parent.width - parent.leftPadding - parent.rightPadding
                putAway: styler.focus.start !== undefined
            }
        }
    }

    // While recording: for how long, and a way to stop.
    Rectangle {
        objectName: "recording"
        anchors {
            horizontalCenter: flick.horizontalCenter
            bottom: wordCount.visible ? wordCount.top : statusLine.visible ? statusLine.top :
                                                                             parent.bottom
            bottomMargin: Theme.space3
        }
        visible: recorder.recording || attachProblem.text !== ""
        width: recordingRow.implicitWidth + 2 * Theme.space3
        height: recordingRow.implicitHeight + 2 * Theme.space2
        radius: Theme.radiusLg
        color: Theme.surface
        border.color: recorder.recording ? Theme.danger : Theme.border

        Row {
            id: recordingRow

            anchors.centerIn: parent
            spacing: Theme.space3

            Text {
                id: attachProblem

                objectName: "attachProblem"

                anchors.verticalCenter: parent.verticalCenter
                visible: text !== ""
                color: Theme.danger
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textSm
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: recorder.recording
                text: qsTr("Recording %1").arg(Math.floor(recorder.duration / 60000) + ":" + String(Math.floor(
                                                                                                        recorder.duration
                                                                                                        / 1000) % 60).padStart(
                                                   2, "0"))
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textSm
                font.features: {
                    "tnum": 1
                }
            }
            StickerButton {
                anchors.verticalCenter: parent.verticalCenter
                text: recorder.recording ? qsTr("Stop") : qsTr("OK")
                onClicked: recorder.recording ? recorder.stop() : attachProblem.text = ""
            }
        }
    }

    // How long the note is, or what is picked of it, against its target and the day's goal.
    Text {
        id: wordCount

        readonly property var count: styler.count
        readonly property int picked: body.activeFocus && body.selectedText !== "" ? styler.countOf(
                                                                                         body.selectedText).words :
                                                                                     -1
        readonly property int target: Number(styler.frontMatter.target) || 0

        objectName: "wordCount"
        anchors {
            left: parent.left
            right: outline.visible && !outline.floating ? outline.left : parent.right
            bottom: statusLine.visible ? statusLine.top : parent.bottom
        }
        visible: Vault.current !== "" && !root.dataFile && text !== ""
        topPadding: Theme.space1
        bottomPadding: Theme.space1
        leftPadding: Theme.space4
        rightPadding: Theme.space4
        horizontalAlignment: Text.AlignRight
        elide: Text.ElideLeft
        color: Theme.textFaint
        font.family: Theme.fontFamily
        font.pixelSize: Theme.textXs
        font.features: {
            "tnum": 1
        }
        text: {
            const words = count.words.toLocaleString(Qt.locale(), "f", 0)
            const parts = []
            // With the counts off, only a word target shows.
            if (Settings.showCounts) {
                parts.push(picked >= 0 ? qsTr("%1 of %2 words").arg(picked.toLocaleString(Qt.locale(
                                                                                              ), "f", 0)).arg(
                                             words) : count.words === 1 ? qsTr("1 word") : qsTr(
                                                                              "%1 words").arg(
                                                                              words))
                parts.push(qsTr("%1 characters").arg(count.characters.toLocaleString(Qt.locale(),
                                                                                     "f", 0)))
            }

            if (target > 0)
                parts.push(qsTr("%1% of %2").arg(Math.floor(100 * count.words / target)).arg(
                               target.toLocaleString(Qt.locale(), "f", 0)))
            // The notebook's target, counting this note as it is now.
            if (Vault.currentTarget.words > 0)
                parts.push(Vault.targetProgress(count.words))
            if (!Settings.showCounts)
                return parts.join(", ")
            const today = Vault.wordsToday.toLocaleString(Qt.locale(), "f", 0)
            parts.push(Settings.dailyWordGoal > 0 ? qsTr("today %1 of %2").arg(today).arg(Settings.dailyWordGoal.toLocaleString(
                                                                                              Qt.locale(
                                                                                                  ), "f", 0)) :
                                                    qsTr("today %1").arg(today))
            if (Vault.streak > 1)
                parts.push(qsTr("%1 days in a row").arg(Vault.streak))
            return parts.join(", ")
        }
    }

    // How far the note is zoomed, for a moment after it changes.
    Rectangle {
        objectName: "zoomLabel"
        anchors {
            horizontalCenter: flick.horizontalCenter
            bottom: flick.bottom
            bottomMargin: Theme.space6
        }
        z: 3
        visible: zoomShown.running
        width: zoomText.implicitWidth + 2 * Theme.space4
        height: zoomText.implicitHeight + 2 * Theme.space2
        radius: height / 2
        color: Theme.surface
        border.color: Theme.border

        Text {
            id: zoomText
            anchors.centerIn: parent
            text: qsTr("%1%").arg(Settings.noteZoom)
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.textSm
            font.weight: Theme.weightBold
        }
        Timer {
            id: zoomShown
            interval: Theme.durSlow * 4
        }
        Connections {
            target: Settings
            function onNoteZoomChanged() {
                zoomShown.restart()
            }
        }
    }

    FindBar {
        id: findBar
        // In Read mode it finds in the note as drawn. Through root, as here its own styler and body
        // would be read for the editor's.
        styler: root.readShown ? reading : root.editorStyler
        body: root.readShown ? reader : root.editorBody

        anchors {
            right: flick.right
            top: flick.top
            margins: Theme.space4
        }
        z: 2
        writable: Vault.writable && !root.readShown
        // After vi's /, as in vim, Return goes back to the note, where n and N step.
        backOnReturn: (root.readShown || root.findFromVi) && Settings.viMode

        // Another note, or none, ends the search.
        Connections {
            target: Vault
            function onCurrentChanged() {
                if (findBar.visible)
                    findBar.close()
            }
        }
        // As does going between reading and writing, which searches another text.
        Connections {
            target: root
            function onReadShownChanged() {
                if (findBar.visible)
                    findBar.close()
            }
        }
    }

    // Over the note while the outline lies on it: a click there puts it away.
    Scrim {
        objectName: "outlineBackdrop"
        z: 2
        visible: outline.visible && outline.floating
        anchors {
            left: flick.left
            right: outline.left
            top: flick.top
            bottom: flick.bottom
        }

        MouseArea {
            anchors.fill: parent
            onClicked: Settings.outlineShown = false
        }
    }
    Outline {
        id: outline

        /// Without room for the note beside it, it lies over the note's edge instead.
        readonly property bool floating: root.width < implicitWidth + AppTheme.noteRoomWidth
        /// It took the keys from the note when it opened over it, to give them back.
        property bool holding: false

        objectName: "outline"
        z: floating ? 3 : 0
        // Lying over the note it takes the keys, so Escape puts it away without the editor's
        // own Escape seeing it, and however it is put away gives them back to the note.
        onVisibleChanged: {
            if (visible && floating) {
                holding = true
                forceActiveFocus()
            } else if (!visible && holding) {
                holding = false
                body.forceActiveFocus()
            }
        }
        Keys.onEscapePressed: Settings.outlineShown = false
        anchors {
            right: parent.right
            top: flick.top
            bottom: flick.bottom
        }
        visible: Settings.outlineShown && Vault.current !== "" && !root.dataFile
        width: Math.min(implicitWidth, root.width - 2 * Theme.space7)
        // Read only while shown, as it is the whole note again after each edit.
        headings: visible ? styler.headings : []
        current: Settings.readMode || !body.activeFocus ? -1 : styler.headingAt(headings,
                                                                                body.cursorPosition)
        foldable: styler.folds.length > 0
        onFoldAllRequested: fold => root.foldAll(fold)
        onChosen: index => {
            root.goToHeading(index)
            // Lying over the note, it gets out of the way of the heading it went to.
            if (outline.floating)
                Settings.outlineShown = false
        }

        // Its own ground, so the note does not show through where it lies over it.
        Rectangle {
            z: -1
            visible: outline.floating
            anchors.fill: parent
            color: Theme.bg

            SoftShadow {
                anchors.fill: parent
            }
        }
    }

    ViStatusLine {
        id: statusLine

        objectName: "viStatusLine"
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        // Vi works in the text, so a table shown in its place has no use for the line.
        visible: Settings.viMode && Vault.current !== "" && !root.tableShown
        mode: vi.mode
        pending: vi.pending
        path: Vault.current
        kind: root.tableShown ? "table" : root.dataFile ? "data" : "note"
        showCursor: body.visible
        line: vi.line
        column: vi.column
        pickedLines: vi.pickedLines
        place: vi.percent + "%"
        actionCommands: root.router ? root.router.viCommands() : []
        onRun: typed => {
            body.forceActiveFocus()
            statusLine.say(vi.runCommand(typed))
        }
        onCancelled: body.forceActiveFocus()
    }

    ConflictResolver {
        id: resolver
    }

    TaskSchedule {
        id: scheduler

        /// Where the to-do's words are in the note, to put the new ones in their place.
        property var place

        onChosen: line => {
            styler.replace(place.start, place.end, line)
            body.forceActiveFocus()
        }
        onClosed: body.forceActiveFocus()
    }

    TrashConfirm {
        id: trashConfirm
        objectName: "trashConfirm"
    }
}
