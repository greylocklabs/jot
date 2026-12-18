pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick
import QtQuick.Controls

/// Searches the whole vault, with a guide under the box to the filter the cursor is in. An empty
/// box offers recent searches and examples to start from. The note list follows as it is typed;
/// Escape puts the list back as it was.
Popup {
    id: root

    /// The note list's search and scope as this opened.
    property var before: ({})
    /// Closed by running the search, so the list keeps it.
    property bool keep: false
    /// What is highlighted: in an empty box, one of `starters`; otherwise a to-do, then a note
    /// after those. -1 for none.
    property int chosen: -1
    /// The filter key the cursor is in, as `guides` has it: "property" for a front matter key,
    /// "" for words.
    property string key
    /// That key as typed.
    property string keyText

    readonly property bool empty: input.text.trim() === ""
    readonly property int toDoCount: empty ? 0 : Vault.searchTasks.count
    readonly property int resultCount: empty ? 0 : toDoCount + Vault.notes.count
    readonly property string thisMonth: Qt.formatDate(new Date(), "yyyy-MM")
    readonly property var examples: [
        {
            "text": "ferry OR dock",
            "about": qsTr("either word")
        },
        {
            "text": "#calls is:open",
            "about": qsTr("open to-dos with a tag")
        },
        {
            "text": "due:..friday p:<3",
            "about": qsTr("urgent to-dos due by Friday")
        },
        {
            "text": "in:Projects -#draft",
            "about": qsTr("a notebook, leaving out a tag")
        },
        {
            "text": "created:-7d.. sort:created",
            "about": qsTr("made this past week, newest first")
        }
    ]
    /// Recent searches, then examples, for an empty box.
    readonly property var starters: Vault.recentSearches.map(text => ({
        "text": text,
        "about": "",
        "recent": true
    })).concat(examples.map(example => Object.assign({
        "recent": false
    }, example)))
    /// For each filter, what it finds and examples to put in its place.
    readonly property var guides: ({
                                       "tag": {
                                           "about": qsTr(
                                                        "Notes and to-dos with a tag, or a tag nested in it."),
                                           "examples": [["#calls", qsTr("a tag")],
                                               ["tag:work/clients", qsTr("a nested tag")],
                                               ["-#draft", qsTr("without a tag")]]
                                       },
                                       "in": {
                                           "about": qsTr(
                                                        "Notes in a notebook and the notebooks inside it."),
                                           "examples": [["in:Projects", qsTr("a notebook")],
                                               ["-in:Archive", qsTr("outside one")]]
                                       },
                                       "title": {
                                           "about": qsTr(
                                                        "The start of words in a note's title or one of its aliases."),
                                           "examples": [["title:ferry", qsTr(
                                                             "a title with a word starting so")]]
                                       },
                                       "type": {
                                           "about": qsTr("Notes of a type."),
                                           "examples": [["type:character", qsTr("a type")],
                                               ["-type:character", qsTr("any other")]]
                                       },
                                       "is": {
                                           "about": qsTr(
                                                        "To-dos by state. Done ones are found only when asked for."),
                                           "examples": [["is:open", qsTr("not done")], ["is:done",
                                                                                        qsTr("done")],
                                               ["is:overdue", qsTr("past their day")]]
                                       },
                                       "has": {
                                           "about": qsTr(
                                                        "Notes with an attachment, of a kind or with a file ending."),
                                           "examples": [["has:attachment", qsTr("any")],
                                               ["has:image", qsTr("a picture")], ["has:pdf", qsTr(
                                                                                      "a PDF")],
                                               ["has:.docx", qsTr("a file ending")]]
                                       },
                                       "due": {
                                           "about": qsTr(
                                                        "To-dos and notes by the day they are due."),
                                           "examples": [["due:today", qsTr("today")],
                                               ["due:..friday", qsTr("by Friday")], ["due:monday..",
                                                                                     qsTr("from Monday")],
                                               ["due:<today", qsTr("before today")], ["due:<=+7d",
                                                                                      qsTr("within a week")],
                                               ["due:" + thisMonth, qsTr("this month")]]
                                       },
                                       "created": {
                                           "about": qsTr(
                                                        "Notes and to-dos by the day they were made."),
                                           "examples": [["created:today", qsTr("today")],
                                               ["created:-7d..", qsTr("this past week")],
                                               ["created:" + thisMonth, qsTr("this month")]]
                                       },
                                       "p": {
                                           "about": qsTr(
                                                        "To-dos by priority, from 1, the most urgent, to 4."),
                                           "examples": [["p:1", qsTr("urgent")], ["p:<3", qsTr(
                                                                                      "1 and 2")],
                                               ["p:none", qsTr("no priority")]]
                                       },
                                       "sort": {
                                           "about": qsTr(
                                                        "The order of what is found, rather than the best matches first."),
                                           "examples": [["sort:due", qsTr("soonest due")],
                                               ["sort:priority", qsTr("most urgent")],
                                               ["sort:created", qsTr("newest")], ["sort:title", qsTr(
                                                                                      "A to Z")]]
                                       },
                                       "property": {
                                           "about": qsTr(
                                                        "A front matter key, matching its value in any case."),
                                           "examples": []
                                       }
                                   })
    readonly property var guide: guides[key] ?? null

    /// Asks for the search syntax guide.
    signal guideRequested
    /// The search was run to be listed in the note list.
    signal listRequested

    /// Finds the filter the cursor is in, for the guide.
    function findKey() {
        const at = Vault.searchWordAt(input.text, input.cursorPosition)
        key = at.key
        keyText = at.typed
    }

    /// Puts `text` in the box and searches for it, with the cursor at `cursor`.
    function setSearch(text, cursor) {
        input.text = text
        input.cursorPosition = cursor
        searchTyped()
    }

    function searchTyped() {
        Vault.notes.query = input.text
        findKey()
        // The guide's examples stand for the values of filters that take no names from the vault.
        completions.items = guide && guide.examples.length > 0 && !["tag", "in", "type"].includes(
                    key) ? [] : Vault.searchSuggestions(input.text, input.cursorPosition)
        completions.highlighted = -1
        chosen = empty ? -1 : 0
    }

    /// Puts an example in place of the word the cursor is in.
    function useExample(text) {
        const changed = Vault.searchWithWord(input.text, input.cursorPosition, text)
        setSearch(changed.search, changed.cursor)
        input.forceActiveFocus()
    }

    /// Starts from a recent search or an example.
    function useStarter(index) {
        const starter = starters[index]
        if (!starter)
            return
        setSearch(starter.text, starter.text.length)
        input.forceActiveFocus()
    }

    /// Puts the suggestion at `index` in place of the word it finishes.
    function suggest(index) {
        const item = completions.items[index]
        setSearch(item.search, item.cursor)
    }

    /// Moves the highlight by `step`, through the suggestions while they show.
    function move(step) {
        if (completions.visible) {
            completions.highlighted = Math.max(0, Math.min(completions.items.length - 1,
                                                           completions.highlighted + step))
            return
        }
        const count = empty ? starters.length : resultCount
        if (count === 0)
            return
        chosen = Math.max(0, Math.min(count - 1, chosen + step))
        if (empty)
            return
        if (chosen < toDoCount)
            toDoList.positionViewAtIndex(chosen, ListView.Contain)
        else
            results.positionViewAtIndex(chosen - toDoCount, ListView.Contain)
    }

    /// Opens what is highlighted: a to-do where it is, or a note.
    function openResult(index) {
        if (index < 0 || index >= resultCount)
            return
        Vault.rememberSearch(input.text)
        keep = true
        if (index < toDoCount) {
            Vault.openAt(Vault.searchTasks.pathAt(index), Vault.searchTasks.lineAt(index))
        } else {
            Vault.current = Vault.notes.pathAt(index - toDoCount)
        }
        close()
    }

    /// Leaves the search in the note list.
    function list() {
        if (empty)
            return
        Vault.rememberSearch(input.text)
        keep = true
        close()
        listRequested()
    }

    function accept(modifiers) {
        if (completions.visible && completions.highlighted >= 0)
            suggest(completions.highlighted)
        else if (empty)
            useStarter(chosen)
        else if (modifiers & Qt.ControlModifier || chosen < 0)
            list()
        else
            openResult(chosen)
    }

    // The overlay, not the parent: in a LazyPopup the parent is a loader with no size.
    x: ((Overlay.overlay ? Overlay.overlay.width : 0) - width) / 2
    y: AppTheme.titleBarHeight + Theme.space6
    width: Math.min(Overlay.overlay ? Overlay.overlay.width - 2 * Theme.space6 : Theme.searchWidth,
                    Theme.searchWidth)

    padding: Theme.space3
    modal: true
    focus: true
    onOpened: {
        keep = false
        before = {
            "query": Vault.notes.query,
            "notebook": Vault.notes.notebook,
            "tag": Vault.notes.tag,
            "favorites": Vault.notes.favorites
        }
        // The whole vault; in: narrows it.
        Vault.notes.notebook = ""
        Vault.notes.tag = ""
        Vault.notes.favorites = false
        input.text = before.query
        searchTyped()
        completions.items = []
        input.selectAll()
        input.forceActiveFocus()
    }
    onClosed: {
        completions.items = []
        if (keep)
            return
        Vault.notes.notebook = before.notebook
        Vault.notes.tag = before.tag
        Vault.notes.favorites = before.favorites
        Vault.notes.query = before.query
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

                objectName: "advancedSearchBox"
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - closeButton.width - parent.spacing
                placeholderText: qsTr("Words, #tags, and filters such as due:..friday")
                Accessible.name: qsTr("Advanced search")
                onTextEdited: root.searchTyped()
                onCursorPositionChanged: root.findKey()
                onActiveFocusChanged: {
                    if (!activeFocus)
                        completions.items = []
                }
                Keys.onUpPressed: root.move(-1)
                Keys.onDownPressed: root.move(1)
                Keys.onTabPressed: {
                    if (completions.visible)
                        root.suggest(Math.max(0, completions.highlighted))
                }
                Keys.onReturnPressed: event => root.accept(event.modifiers)
                Keys.onEnterPressed: event => root.accept(event.modifiers)
                Keys.onEscapePressed: {
                    if (completions.visible)
                        completions.items = []
                    else
                        root.close()
                }
                Keys.onPressed: event => {
                    // In an empty box, ? is a question rather than a search.
                    if (event.text === "?" && text === "") {
                        event.accepted = true
                        root.guideRequested()
                    }
                }

                SuggestionPopup {
                    id: completions

                    objectName: "advancedSearchCompletions"
                    wanted: input.activeFocus
                    onPicked: index => root.suggest(index)
                }
            }
            CloseButton {
                id: closeButton
                anchors.verticalCenter: parent.verticalCenter
                onClicked: root.close()
            }
        }

        // What the filter at the cursor finds, or the main operators.
        Item {
            width: parent.width
            height: Math.max(hint.implicitHeight, guideButton.height)

            Text {
                id: hint

                objectName: "advancedSearchHint"
                anchors {
                    left: parent.left
                    leftMargin: Theme.space4
                    right: guideButton.left
                    rightMargin: Theme.space3
                    verticalCenter: parent.verticalCenter
                }
                text: root.guide ? root.keyText + " " + root.guide.about : qsTr(
                                       "Words match the start of words. %1, OR between terms, - to leave out, quotes for a phrase.").arg(
                                       "#tag in: title: has: due: is: p: sort:")
                wrapMode: Text.Wrap
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textSm
            }
            StickerButton {
                id: guideButton

                objectName: "searchGuideButton"
                anchors {
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                }
                text: qsTr("Syntax guide")
                onClicked: root.guideRequested()
            }
        }
        Flow {
            objectName: "advancedSearchExamples"
            visible: root.guide !== null && root.guide.examples.length > 0
            x: Theme.space4
            width: parent.width - Theme.space4
            spacing: Theme.space4

            Repeater {
                model: root.guide ? root.guide.examples : []

                // An example, put in place of the filter when clicked, and what it finds.
                AbstractButton {
                    id: example

                    required property var modelData

                    objectName: "searchExample"
                    padding: 0
                    hoverEnabled: true
                    focusPolicy: Qt.NoFocus
                    Accessible.name: modelData[0]
                    onClicked: root.useExample(modelData[0])

                    HoverHandler {
                        cursorShape: Qt.PointingHandCursor
                    }

                    background: null
                    contentItem: Row {
                        spacing: Theme.space2

                        Text {
                            text: example.modelData[0]
                            textFormat: Text.PlainText
                            color: Theme.accent
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textSm
                            font.underline: example.hovered
                        }
                        Text {
                            text: example.modelData[1]
                            color: Theme.textFaint
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textSm
                        }
                    }
                }
            }
        }
        // What the search cannot read, and why.
        Text {
            objectName: "advancedSearchProblems"
            x: Theme.space4
            width: parent.width - Theme.space4
            visible: !root.empty && Vault.notes.problems.length > 0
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

        // An empty box: recent searches and examples.
        Column {
            objectName: "searchStarters"
            visible: root.empty
            width: parent.width

            Item {
                visible: Vault.recentSearches.length > 0
                width: parent.width
                height: Theme.listRowHeight

                Text {
                    x: Theme.space4
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Recent")
                    color: Theme.textFaint
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.textXs
                    font.weight: Theme.weightBold
                    font.capitalization: Font.AllUppercase
                }
                AbstractButton {
                    id: forget

                    objectName: "forgetSearches"
                    anchors {
                        right: parent.right
                        rightMargin: Theme.space4
                        verticalCenter: parent.verticalCenter
                    }
                    padding: 0
                    hoverEnabled: true
                    focusPolicy: Qt.NoFocus
                    text: qsTr("Clear")
                    onClicked: Vault.forgetSearches()

                    HoverHandler {
                        cursorShape: Qt.PointingHandCursor
                    }

                    background: null
                    contentItem: Text {
                        text: forget.text
                        color: forget.hovered ? Theme.text : Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                        font.underline: forget.hovered
                    }
                }
            }
            Repeater {
                model: root.starters

                Column {
                    id: starter

                    required property var modelData
                    required property int index

                    width: parent.width

                    Text {
                        // The examples start under a heading of their own.
                        visible: !starter.modelData.recent && (starter.index === 0
                                                               || root.starters[starter.index
                                                                                - 1].recent)
                        x: Theme.space4
                        height: Theme.listRowHeight
                        verticalAlignment: Text.AlignVCenter
                        text: qsTr("Try")
                        color: Theme.textFaint
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textXs
                        font.weight: Theme.weightBold
                        font.capitalization: Font.AllUppercase
                    }
                    SwitcherRow {
                        objectName: starter.modelData.recent ? "recentSearch" : "searchStarter"
                        width: parent.width
                        current: root.chosen === starter.index
                        text: starter.modelData.text
                        detail: starter.modelData.about
                        onClicked: root.useStarter(starter.index)
                    }
                }
            }
        }

        // What the search finds: to-dos, then notes.
        Text {
            objectName: "advancedSearchCount"
            visible: !root.empty
            x: Theme.space4
            text: {
                const count = Vault.notes.count
                const notes = Vault.notes.limited ? qsTr("%L1+ notes").arg(count) : count === 1
                                                    ? qsTr("1 note") : qsTr("%L1 notes").arg(count)
                const toDos = root.toDoCount === 1 ? qsTr("1 to-do") : qsTr("%L1 to-dos").arg(
                                                         root.toDoCount)
                return root.toDoCount > 0 ? qsTr("%1, %2").arg(toDos).arg(notes) : notes
            }
            color: Theme.textFaint
            font.family: Theme.fontFamily
            font.pixelSize: Theme.textSm
        }
        ListView {
            id: toDoList

            objectName: "advancedSearchToDos"
            visible: root.toDoCount > 0
            width: parent.width
            height: Math.min(contentHeight, Theme.listRowHeight * 4)
            clip: true
            model: root.empty ? null : Vault.searchTasks
            currentIndex: root.chosen < root.toDoCount ? root.chosen : -1
            highlightFollowsCurrentItem: false
            boundsBehavior: Flickable.StopAtBounds

            delegate: SwitcherRow {
                required property int index
                required property string title
                required property string note
                required property string due

                objectName: "advancedSearchToDo"
                width: ListView.view.width
                current: root.chosen === index
                text: title
                detail: due !== "" ? qsTr("%1, %2").arg(note).arg(due) : note
                onClicked: root.openResult(index)
            }
        }
        ListView {
            id: results

            objectName: "advancedSearchResults"
            visible: !root.empty
            width: parent.width
            height: Math.min(contentHeight, Theme.listRowHeight * 10)
            clip: true
            model: root.empty ? null : Vault.notes
            currentIndex: Math.max(-1, root.chosen - root.toDoCount)
            highlightFollowsCurrentItem: false
            boundsBehavior: Flickable.StopAtBounds

            delegate: SwitcherRow {
                required property int index
                required property string title
                required property string notebook

                objectName: "advancedSearchNote"
                width: ListView.view.width
                current: root.chosen === index + root.toDoCount
                text: title
                detail: notebook
                onClicked: root.openResult(index + root.toDoCount)
            }
        }
    }
}
