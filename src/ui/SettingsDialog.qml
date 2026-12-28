pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs

/// Jot's preferences. Every change applies and saves at once, so there is
/// nothing to confirm; reset puts everything back.
Popup {
    id: root

    anchors.centerIn: Overlay.overlay
    // One size for every tab, so the dialog does not jump between them; a tab longer than that
    // scrolls.
    width: Math.min(Overlay.overlay ? Overlay.overlay.width - 2 * Theme.space6 : 720, 720)
    height: Math.min(Overlay.overlay ? Overlay.overlay.height - 2 * Theme.space6 : 620, 620)
    padding: 0
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    /// The user wants to edit the theme's colors, which needs the window in view.
    signal editColorsRequested
    signal joplinImportRequested
    signal todoistImportRequested

    /// Which group of settings shows: "general", "writing", "tasks", "sync", "appearance",
    /// "keyboard" or "developer".
    property string tab: "general"

    // Types deleted and the one being edited belong to this showing of the dialog.
    onClosed: {
        typesSection.deleted = []
        typesSection.editing = ""
    }
    /// A sync, or a check of where to sync, is under way: what would start or stop one waits.
    readonly property bool syncBusy: Vault.sync.syncing || Vault.sync.checking
    /// The tab list's width: its longest label's.
    readonly property real tabsWidth: {
        let widest = 0
        for (let i = 0; i < tabRepeater.count; ++i)
            widest = Math.max(widest, tabRepeater.itemAt(i) ? tabRepeater.itemAt(i).implicitWidth :
                                                              0)
        return widest
    }

    Overlay.modal: Scrim {}

    enter: Transition {
        NumberAnimation {
            property: "scale"
            from: 0.94
            to: 1
            duration: Theme.durMed
            easing.type: Theme.easingBounce
            easing.overshoot: Theme.bounce
        }
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: Theme.durFast
        }
    }

    background: Rectangle {
        radius: Theme.radiusXl
        color: Theme.surface
        border.color: Theme.border

        SoftShadow {
            anchors.fill: parent
            radius: parent.radius
        }
    }

    contentItem: Item {
        Item {
            id: header

            x: Theme.space6
            y: Theme.space6
            width: parent.width - 2 * Theme.space6
            height: title.implicitHeight

            Text {
                id: title
                text: qsTr("Settings")
                color: Theme.text
                font.family: Theme.displayFontFamily
                font.pixelSize: Theme.textXl
                font.weight: Theme.weightBold
            }

            CloseButton {
                anchors {
                    right: parent.right
                    verticalCenter: title.verticalCenter
                }
                onClicked: root.close()
            }
        }

        // The tabs down the left, each label starting under the title, its highlight reaching
        // out past it.
        Column {
            id: tabs

            anchors {
                left: parent.left
                leftMargin: Theme.space6 - Theme.space3
                top: header.bottom
                topMargin: Theme.space6
            }
            width: root.tabsWidth
            spacing: Theme.space2

            Repeater {
                id: tabRepeater

                model: [
                    {
                        "id": "general",
                        "label": qsTr("General")
                    },
                    {
                        "id": "files",
                        "label": qsTr("Files")
                    },
                    {
                        "id": "writing",
                        "label": qsTr("Writing")
                    },
                    {
                        "id": "tasks",
                        "label": qsTr("Tasks")
                    },
                    {
                        "id": "types",
                        "label": qsTr("Types")
                    },
                    {
                        "id": "sync",
                        "label": qsTr("Sync")
                    },
                    {
                        "id": "appearance",
                        "label": qsTr("Theme")
                    },
                    {
                        "id": "keyboard",
                        "label": qsTr("Keyboard")
                    },
                    {
                        "id": "developer",
                        "label": qsTr("Developer")
                    }
                ]

                SideTab {
                    required property var modelData

                    objectName: "settingsTab"
                    width: tabs.width
                    label: modelData.label
                    selected: root.tab === modelData.id
                    onClicked: root.tab = modelData.id
                }
            }
        }

        ScrollView {
            id: pane

            objectName: "settingsPane"
            anchors {
                left: tabs.right
                leftMargin: Theme.space6
                right: parent.right
                top: header.bottom
                topMargin: Theme.space6
                bottom: parent.bottom
            }
            contentWidth: availableWidth
            clip: true

            Column {
                width: pane.availableWidth - Theme.space6
                bottomPadding: Theme.space6
                spacing: Theme.space5

                Section {
                    title: qsTr("Notes folder")
                    visible: root.tab === "general"

                    Text {
                        width: parent.width
                        text: Vault.isOpen ? Vault.root : qsTr("No folder chosen yet")
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                        color: Vault.isOpen ? Theme.text : Theme.textMuted
                        font.family: Theme.monoFontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Text {
                        visible: Vault.isOpen && !Vault.writable
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr("Jot can read this folder but not change it.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Flow {
                        width: parent.width
                        spacing: Theme.space2

                        StickerButton {
                            text: qsTr("Change folder...")
                            onClicked: folderDialog.open()
                        }
                        StickerButton {
                            visible: Vault.isOpen
                            text: qsTr("Show in Files")
                            onClicked: Support.openFolder("vault")
                        }
                        StickerButton {
                            visible: Vault.isOpen
                            enabled: Vault.writable
                            text: qsTr("Import from Joplin...")
                            onClicked: root.joplinImportRequested()
                        }
                        StickerButton {
                            visible: Vault.isOpen
                            enabled: Vault.writable
                            text: qsTr("Import from Todoist...")
                            onClicked: root.todoistImportRequested()
                        }
                    }
                    Text {
                        visible: Vault.error !== ""
                        width: parent.width
                        text: Vault.error
                        wrapMode: Text.Wrap
                        color: Theme.danger
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                // The vault's note types, each with how many notes have it and what is wrong.
                Section {
                    id: typesSection

                    /// How many notes have each type and break it, read when the tab is shown.
                    // Read again as the types change, but only while they are shown, as it reads
                    // each typed note.
                    readonly property var use: root.opened && root.tab === "types"
                                               && Vault.noteTypes.length >= 0 ? Vault.typeUse() : (
                                                                                    {})

                    /// The type being edited, by id, or none.
                    property string editing
                    /// Types deleted while the tab is shown, with their files' text, to bring back.
                    property var deleted: []
                    /// The vault's types and those just deleted, in their places by name.
                    readonly property var listed: Vault.noteTypes.concat(deleted.filter(gone =>
                    !Vault.noteTypes.some(type => type.id === gone.id))).sort((a, b)
                                                                              => a.name.localeCompare(
                                                                                     b.name))

                    objectName: "typesSection"
                    title: qsTr("Note types")
                    visible: root.tab === "types" && Vault.isOpen

                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "A note's type gives it an icon, a template and properties of its own, as type: in its front matter names it. Each type is a file in .jot/types.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Repeater {
                        model: typesSection.listed

                        Column {
                            id: typeRow

                            required property var modelData
                            readonly property var counts: typesSection.use[modelData.id] ?? ({})
                            readonly property bool deleted: modelData.deleted === true
                            readonly property bool editing: typesSection.editing === modelData.id
                                                            && !deleted

                            objectName: "typeRow"
                            width: typesSection.width
                            spacing: Theme.space3

                            // The type, and on the right, what to do with it.
                            Item {
                                width: parent.width
                                height: Math.max(typeLeft.implicitHeight,
                                                 typeButtons.implicitHeight)

                                Row {
                                    id: typeLeft

                                    anchors.verticalCenter: parent.verticalCenter
                                    spacing: Theme.space3
                                    opacity: typeRow.deleted ? 0.5 : 1

                                    Glyph {
                                        anchors.verticalCenter: parent.verticalCenter
                                        name: typeRow.modelData.icon || "note"
                                        color: AppTheme.typeColor(typeRow.modelData.color)
                                    }
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 140
                                        text: typeRow.modelData.name
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        color: Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.textMd
                                        font.strikeout: typeRow.deleted
                                    }
                                    Text {
                                        objectName: "typeCounts"
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 200
                                        text: {
                                            if (typeRow.deleted)
                                                return qsTr("Deleted")
                                            const notes = typeRow.counts.notes ?? 0
                                            const parts = [notes === 1 ? qsTr("1 note") : qsTr(
                                                                             "%1 notes").arg(notes)]
                                            if (typeRow.counts.breaking > 0)
                                                parts.push(qsTr("%n with problems", "",
                                                                typeRow.counts.breaking))
                                            if (typeRow.modelData.problems > 0)
                                                parts.push(qsTr("%n in its file", "",
                                                                typeRow.modelData.problems))
                                            return parts.join(", ")
                                        }
                                        color: !typeRow.deleted && (typeRow.counts.breaking > 0
                                                                    || typeRow.modelData.problems
                                                                    > 0) ? Theme.danger :
                                                                           Theme.textMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.textSm
                                    }
                                }
                                Row {
                                    id: typeButtons

                                    anchors {
                                        right: parent.right
                                        verticalCenter: parent.verticalCenter
                                    }
                                    spacing: Theme.space2

                                    StickerButton {
                                        objectName: "editType"
                                        anchors.verticalCenter: parent.verticalCenter
                                        // As wide as Done or Edit, so the button beside it stays put.
                                        width: Math.max(implicitWidth, 72)
                                        enabled: !typeRow.deleted
                                        text: typeRow.editing ? qsTr("Done") : qsTr("Edit")
                                        onClicked: typesSection.editing = typeRow.editing ? "" :
                                                                                            typeRow.modelData.id
                                    }
                                    // Deleted at once, and brought back by the same place.
                                    IconButton {
                                        objectName: typeRow.deleted ? "undoDeleteType" :
                                                                      "deleteType"
                                        anchors.verticalCenter: parent.verticalCenter
                                        enabled: Vault.writable
                                        glyph: typeRow.deleted ? "undo" : "trash"
                                        danger: !typeRow.deleted
                                        Accessible.name: typeRow.deleted ? qsTr("Bring back %1").arg(
                                                                               typeRow.modelData.name) :
                                                                           qsTr("Delete %1").arg(
                                                                               typeRow.modelData.name)
                                        onClicked: {
                                            const type = typeRow.modelData
                                            if (typeRow.deleted) {
                                                if (Vault.writeTypeFile(type.id, type.text))
                                                    typesSection.deleted
                                                            = typesSection.deleted.filter(each
                                                                                          => each.id
                                                                                             !== type.id)
                                                return
                                            }
                                            const text = Vault.typeFileText(type.id)
                                            if (Vault.deleteType(type.id))
                                                typesSection.deleted = typesSection.deleted.concat(
                                                            [Object.assign({}, type, {
                                                                               "deleted": true,
                                                                               "text": text
                                                                           })])
                                        }
                                    }
                                }
                            }
                            Loader {
                                active: typeRow.editing
                                visible: active
                                width: parent.width
                                sourceComponent: TypeEditor {
                                    typeId: typeRow.modelData.id
                                    width: typeRow.width
                                    onYamlRequested: {
                                        root.close()
                                        Vault.openType(typeRow.modelData.id)
                                    }
                                }
                            }
                        }
                    }
                    Row {
                        spacing: Theme.space3

                        Field {
                            id: newTypeName
                            objectName: "newTypeName"
                            width: 200
                            placeholderText: qsTr("New type's name")
                            onAccepted: newTypeButton.clicked()
                        }
                        StickerButton {
                            id: newTypeButton
                            objectName: "newType"
                            anchors.verticalCenter: parent.verticalCenter
                            accent: true
                            enabled: Vault.writable && newTypeName.text.trim() !== ""
                            text: qsTr("New type")
                            onClicked: {
                                const path = Vault.newType(newTypeName.text)
                                newTypeName.text = ""
                                if (path !== "")
                                    typesSection.editing = path.split("/").pop().replace(/\.yaml$/,
                                                                                         "")
                            }
                        }
                        StickerButton {
                            objectName: "restoreTypes"
                            anchors.verticalCenter: parent.verticalCenter
                            enabled: Vault.writable
                            text: qsTr("Restore defaults")
                            onClicked: restoreConfirm.restoring = Vault.defaultTypesToRestore()
                        }
                    }
                    // Restoring writes over the starters as changed, so it says which first.
                    Row {
                        id: restoreConfirm

                        property var restoring: []

                        objectName: "restoreTypesConfirm"
                        visible: restoring.length > 0
                        spacing: Theme.space3

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(implicitWidth, typesSection.width - restoreNow.width
                                            - keepTypes.width - 2 * parent.spacing)
                            wrapMode: Text.Wrap
                            text: qsTr(
                                      "Put back %1 as Jot first wrote them? Changes to them go.").arg(
                                      restoreConfirm.restoring.join(", "))
                            textFormat: Text.PlainText
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textSm
                        }
                        StickerButton {
                            id: restoreNow

                            objectName: "restoreTypesNow"
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Restore")
                            onClicked: {
                                restoreConfirm.restoring = []
                                Vault.restoreDefaultTypes()
                            }
                        }
                        StickerButton {
                            id: keepTypes

                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Keep them")
                            onClicked: restoreConfirm.restoring = []
                        }
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "Restore defaults puts back Character, Location, Group, Item, Scene, Chapter and Event as Jot first wrote them, leaving other types alone.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                // Hidden notes and notebooks, each with a way back.
                Section {
                    objectName: "hiddenSection"
                    title: qsTr("Hidden")
                    visible: root.tab === "files" && Vault.isOpen

                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: Vault.hiddenPaths.length === 0 ? qsTr(
                                                                   "Nothing is hidden. Hide a note or notebook from its menu to keep it out of the lists, search and Tasks; links to it still work.") :
                                                               qsTr("Kept out of the lists, search and Tasks; links to them still work.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Repeater {
                        model: Vault.hiddenPaths

                        Row {
                            id: hiddenRow

                            required property string modelData

                            spacing: Theme.space3

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: hiddenRow.modelData
                                textFormat: Text.PlainText
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.textMd
                            }
                            StickerButton {
                                objectName: "unhide"
                                anchors.verticalCenter: parent.verticalCenter
                                enabled: Vault.writable
                                text: qsTr("Unhide")
                                onClicked: Vault.setHidden(hiddenRow.modelData, false)
                            }
                        }
                    }
                }

                Section {
                    id: ignoreSection

                    /// The patterns and toggle as the vault has them, to tell an edit from them.
                    property string savedPatterns
                    property bool savedGitignore: true

                    function load() {
                        savedPatterns = Vault.ignorePatterns().join("\n")
                        savedGitignore = Vault.respectsGitignore()
                        ignorePatterns.text = savedPatterns
                        respectGitignore.checked = savedGitignore
                    }

                    title: qsTr("Ignored files")
                    visible: root.tab === "files"
                    Component.onCompleted: load()

                    Connections {
                        target: root
                        function onOpened() {
                            ignoreSection.load()
                        }
                    }
                    Connections {
                        target: Vault
                        function onOpenChanged() {
                            ignoreSection.load()
                        }
                    }

                    Text {
                        visible: !Vault.isOpen
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr("Choose a notes folder first, under General.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "Files and folders Jot leaves out of the vault, one pattern a line, written as in a .gitignore: Drafts/ for a folder, *.log for a kind of file, ! to bring one back.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    TextArea {
                        id: ignorePatterns

                        objectName: "ignorePatterns"
                        width: parent.width
                        height: Math.max(implicitHeight, 96)
                        enabled: Vault.writable
                        placeholderText: qsTr("node_modules/")
                        placeholderTextColor: Theme.textFaint
                        wrapMode: TextArea.Wrap
                        color: Theme.text
                        font.family: Theme.monoFontFamily
                        font.pixelSize: Theme.textSm
                        leftPadding: Theme.space4
                        rightPadding: Theme.space4
                        topPadding: Theme.space3
                        bottomPadding: Theme.space3
                        Accessible.name: qsTr("Ignored patterns")

                        background: Rectangle {
                            radius: Theme.radiusLg
                            color: Theme.surfaceAlt
                            border.width: parent.activeFocus ? 2 : 1
                            border.color: parent.activeFocus ? Theme.accent : Theme.border
                        }
                    }
                    Toggle {
                        id: respectGitignore

                        objectName: "respectGitignore"
                        width: parent.width
                        enabled: Vault.writable
                        text: qsTr("Also leave out what the folder's .gitignore files ignore")
                    }
                    StickerButton {
                        objectName: "ignoreSave"
                        accent: true
                        enabled: Vault.writable && (ignorePatterns.text
                                                    !== ignoreSection.savedPatterns
                                                    || respectGitignore.checked
                                                    !== ignoreSection.savedGitignore)
                        text: qsTr("Apply")
                        onClicked: {
                            if (Vault.setIgnore(ignorePatterns.text.split("\n"),
                                                respectGitignore.checked))
                                ignoreSection.load()
                        }
                    }
                }

                Section {
                    id: attachmentSection

                    readonly property var kindNames: ({
                                                          "image": qsTr("Pictures"),
                                                          "audio": qsTr("Sound"),
                                                          "video": qsTr("Video"),
                                                          "pdf": qsTr("PDFs"),
                                                          "other": qsTr("Other files")
                                                      })
                    readonly property var showNames: ({
                                                          "preview": qsTr("Preview"),
                                                          "card": qsTr("Card"),
                                                          "link": qsTr("Link")
                                                      })
                    /// The widest kind's name, so the choices line up.
                    readonly property real labelWidth: Math.max(...Object.values(kindNames).map(
                                                                    name => kindFont.advanceWidth(
                                                                                name)))

                    objectName: "attachmentSection"
                    title: qsTr("Attachments")
                    visible: root.tab === "files"

                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "How attached files show in Styled and Read. A preview draws or plays the file in the note; a card shows its name, type and size and opens it in its own app. The note's text stays as written.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    FontMetrics {
                        id: kindFont

                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textMd
                    }
                    Repeater {
                        model: Settings.attachmentKinds()

                        Row {
                            id: kindRow

                            required property string modelData

                            width: parent.width
                            spacing: Theme.space3

                            Text {
                                width: attachmentSection.labelWidth
                                anchors.verticalCenter: parent.verticalCenter
                                text: attachmentSection.kindNames[kindRow.modelData]
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.textMd
                            }
                            Repeater {
                                model: Settings.attachmentChoices(kindRow.modelData)

                                PillButton {
                                    id: showChoice

                                    required property string modelData

                                    objectName: "attachment-" + kindRow.modelData + "-"
                                                + showChoice.modelData
                                    label: attachmentSection.showNames[showChoice.modelData]
                                    selected: Settings.attachmentShows[kindRow.modelData]
                                              === showChoice.modelData
                                    onClicked: Settings.setAttachmentShow(kindRow.modelData,
                                                                          showChoice.modelData)
                                }
                            }
                        }
                    }
                }

                Section {
                    title: qsTr("Daily notes")
                    visible: root.tab === "writing"

                    Toggle {
                        objectName: "openTodayAtStart"
                        width: parent.width
                        text: qsTr("Open today's note when Jot starts")
                        checked: Settings.openTodayAtStart
                        onToggled: Settings.openTodayAtStart = checked
                    }
                }

                Section {
                    title: qsTr("Saving")
                    visible: root.tab === "writing"

                    Toggle {
                        objectName: "autosave"
                        width: parent.width
                        text: qsTr("Save as you type")
                        checked: Settings.autosave
                        onToggled: Settings.autosave = checked
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: Settings.autosave ? qsTr(
                                                      "Notes are written to their files moments after you stop typing.") :
                                                  qsTr("Notes are written only when you save with Ctrl+S. Jot asks before leaving a note with changes not yet saved, and sync leaves them out.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                Section {
                    id: lineWidthSection

                    objectName: "lineWidthSection"
                    title: qsTr("Line width")
                    visible: root.tab === "writing"

                    /// The open notes folder's own line width, as its .jot/vault.yaml says it, read
                    /// again whenever the line width changes.
                    readonly property string vaultLine: {
                        void Vault.lineWidth
                        return Vault.isOpen ? Vault.vaultSetting("lineWidth").trim().toLowerCase() :
                                              ""
                    }
                    readonly property var widths: [
                        {
                            "id": 80,
                            "label": qsTr("80")
                        },
                        {
                            "id": 100,
                            "label": qsTr("100")
                        },
                        {
                            "id": 120,
                            "label": qsTr("120")
                        },
                        {
                            "id": 0,
                            "label": qsTr("The window")
                        }
                    ]

                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "How many characters a line of a note holds before it wraps, measured in the note's own font and size. Source mode holds exactly that many; Styled and Read hold an ordinary line of that many.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Flow {
                        width: parent.width
                        spacing: Theme.space2

                        Repeater {
                            model: lineWidthSection.widths

                            PillButton {
                                id: widthChoice
                                required property var modelData
                                objectName: "lineWidth-" + widthChoice.modelData.id
                                label: widthChoice.modelData.label
                                selected: Settings.lineWidth === widthChoice.modelData.id
                                onClicked: Settings.lineWidth = widthChoice.modelData.id
                            }
                        }
                    }
                    Text {
                        visible: Vault.isOpen
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr("For this notes folder, on every computer it is opened on:")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textMd
                    }
                    Flow {
                        id: vaultWidths

                        visible: Vault.isOpen
                        width: parent.width
                        spacing: Theme.space2

                        Repeater {
                            model: [
                                {
                                    "id": "",
                                    "label": qsTr("As above")
                                }
                            ].concat(lineWidthSection.widths.map(each => ({
                                "id": each.id === 0 ? "fill" : String(each.id),
                                "label": each.label
                            })))

                            PillButton {
                                id: vaultChoice
                                required property var modelData
                                objectName: "vaultLineWidth-" + (vaultChoice.modelData.id || "app")
                                enabled: Vault.writable
                                label: vaultChoice.modelData.label
                                selected: lineWidthSection.vaultLine === vaultChoice.modelData.id
                                onClicked: Vault.setVaultSetting("lineWidth",
                                                                 vaultChoice.modelData.id
                                                                 === "fill" ? "fill" :
                                                                              vaultChoice.modelData.id
                                                                              === "" ? "" : Number(
                                                                                           vaultChoice.modelData.id))
                            }
                        }
                    }
                }

                Section {
                    title: qsTr("Indents")
                    visible: root.tab === "writing"

                    Row {
                        spacing: Theme.space2

                        Repeater {
                            model: [
                                {
                                    "id": "tab",
                                    "label": qsTr("Tab")
                                },
                                {
                                    "id": "2",
                                    "label": qsTr("2 spaces")
                                },
                                {
                                    "id": "4",
                                    "label": qsTr("4 spaces")
                                }
                            ]

                            PillButton {
                                id: indentChoice
                                required property var modelData
                                objectName: "indent-" + indentChoice.modelData.id
                                label: indentChoice.modelData.label
                                selected: Settings.indent === indentChoice.modelData.id
                                onClicked: Settings.indent = indentChoice.modelData.id
                            }
                        }
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "What Tab puts in, and Shift+Tab takes off, on a line or in code. List items still nest under the item above. A tab shows as wide as four spaces.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                Section {
                    title: qsTr("Writing")
                    visible: root.tab === "writing"

                    Row {
                        spacing: Theme.space3

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Daily word goal")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textMd
                        }
                        Dropdown {
                            objectName: "dailyWordGoal"
                            anchors.verticalCenter: parent.verticalCenter
                            minimumWidth: 160
                            model: [
                                {
                                    "id": 0,
                                    "name": qsTr("No goal")
                                },
                                {
                                    "id": 250,
                                    "name": qsTr("%1 words").arg(Number(250).toLocaleString(
                                                                     Qt.locale(), "f", 0))
                                },
                                {
                                    "id": 500,
                                    "name": qsTr("%1 words").arg(Number(500).toLocaleString(
                                                                     Qt.locale(), "f", 0))
                                },
                                {
                                    "id": 750,
                                    "name": qsTr("%1 words").arg(Number(750).toLocaleString(
                                                                     Qt.locale(), "f", 0))
                                },
                                {
                                    "id": 1000,
                                    "name": qsTr("%1 words").arg(Number(1000).toLocaleString(
                                                                     Qt.locale(), "f", 0))
                                },
                                {
                                    "id": 1500,
                                    "name": qsTr("%1 words").arg(Number(1500).toLocaleString(
                                                                     Qt.locale(), "f", 0))
                                },
                                {
                                    "id": 2000,
                                    "name": qsTr("%1 words").arg(Number(2000).toLocaleString(
                                                                     Qt.locale(), "f", 0))
                                },
                                {
                                    "id": 3000,
                                    "name": qsTr("%1 words").arg(Number(3000).toLocaleString(
                                                                     Qt.locale(), "f", 0))
                                }
                            ]
                            currentValue: Settings.dailyWordGoal
                            Accessible.name: qsTr("Daily word goal")
                            onActivated: value => Settings.dailyWordGoal = value
                        }
                    }
                    Toggle {
                        objectName: "showCounts"
                        width: parent.width
                        text: qsTr("Show word counts under notes")
                        checked: Settings.showCounts
                        onToggled: Settings.showCounts = checked
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "Under each note, its words, those written today and the days in a row you met the goal, on any computer syncing these notes. A note's own target is a target key in its front matter, such as target: 2000.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Toggle {
                        objectName: "spellcheck"
                        width: parent.width
                        text: qsTr("Check spelling")
                        checked: Settings.spellcheck
                        onToggled: Settings.spellcheck = checked
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "In the desktop's language, or a note's own as lang: en_GB in its front matter, or the vault's as language: in .jot/vault.yaml. Right-click a word to correct it.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Toggle {
                        objectName: "focusMode"
                        width: parent.width
                        text: qsTr("Fade all but the paragraph being written")
                        checked: Settings.focusMode
                        onToggled: Settings.focusMode = checked
                    }
                    Toggle {
                        objectName: "smoothScroll"
                        width: parent.width
                        text: qsTr("Glide as the note scrolls to follow the cursor")
                        checked: Settings.smoothScroll
                        onToggled: Settings.smoothScroll = checked
                    }
                    Toggle {
                        objectName: "typewriter"
                        width: parent.width
                        text: qsTr("Keep the line being written in the middle")
                        checked: Settings.typewriter
                        onToggled: Settings.typewriter = checked
                    }
                    Toggle {
                        objectName: "lineNumbers"
                        width: parent.width
                        text: qsTr("Show line numbers beside notes")
                        checked: Settings.lineNumbers
                        onToggled: Settings.lineNumbers = checked
                    }
                }

                Section {
                    title: qsTr("Sync")
                    visible: root.tab === "sync"

                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "Keep these notes the same as a copy elsewhere, in another folder, such as a NAS, a USB drive or a network share, or in an S3 bucket, and so on other computers syncing with it. Jot syncs when it opens, shortly after you write, and every few minutes, unless it is set to sync only when asked. Where both copies changed, it merges them, or keeps both.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Text {
                        visible: !Vault.sync.configured
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "Notes in a folder that Syncthing, Nextcloud or Dropbox already syncs need nothing set up here: when those apps keep two versions of a note, Jot shows both to compare.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Text {
                        visible: Vault.sync.configured
                        width: parent.width
                        text: Vault.sync.remote
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                        color: Theme.text
                        font.family: Theme.monoFontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Text {
                        objectName: "syncSummary"
                        visible: Vault.sync.configured
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: Vault.sync.summary
                        color: Vault.sync.problem !== "" ? Theme.danger : Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Row {
                        visible: Vault.sync.configured
                        spacing: Theme.space3

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Sync")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textMd
                        }
                        Dropdown {
                            objectName: "syncEvery"
                            anchors.verticalCenter: parent.verticalCenter
                            enabled: Vault.writable
                            textRole: "name"
                            valueRole: "id"
                            model: {
                                const minutes = [1, 5, 15, 30, 60]
                                if (Vault.sync.syncEvery > 0 && !minutes.includes(
                                            Vault.sync.syncEvery))
                                    minutes.push(Vault.sync.syncEvery)
                                minutes.sort((a, b) => a - b)
                                // A plain loop: qmlformat cannot lay out an arrow function giving an
                                // object, and mangles the rest of the file trying.
                                const choices = []
                                for (const each of minutes)
                                    choices.push({
                                                     "id": each,
                                                     "name": qsTr("Every %n minute(s)", "", each)
                                                 })
                                choices.push({
                                                 "id": 0,
                                                 "name": qsTr("Only when asked")
                                             })
                                return choices
                            }
                            currentValue: Vault.sync.syncEvery
                            // Five minutes is the default, so it is not written down.
                            onActivated: value => Vault.setVaultSetting("syncEvery", value === 5
                                                                        ? null : value)
                        }
                    }
                    // The SSH key's passphrase, asked for when git was turned away for the want of it.
                    Row {
                        visible: Vault.sync.needsPassphrase
                        width: parent.width
                        spacing: Theme.space2

                        Field {
                            id: sshPassphrase
                            objectName: "sshPassphrase"
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - unlockKey.width - parent.spacing
                            placeholderText: qsTr("SSH key passphrase")
                            echoMode: TextInput.Password
                            onAccepted: unlockKey.clicked()
                        }
                        StickerButton {
                            id: unlockKey
                            objectName: "unlockKey"
                            anchors.verticalCenter: parent.verticalCenter
                            accent: true
                            enabled: sshPassphrase.text !== "" && !Vault.sync.syncing
                            text: qsTr("Unlock")
                            onClicked: {
                                if (!enabled)
                                    return
                                Vault.sync.setSshPassphrase(sshPassphrase.text)
                                sshPassphrase.text = ""
                            }
                        }
                    }
                    Flow {
                        width: parent.width
                        spacing: Theme.space2

                        StickerButton {
                            visible: Vault.sync.configured
                            enabled: !Vault.sync.syncing
                            accent: true
                            text: qsTr("Sync now")
                            onClicked: Vault.sync.syncNow()
                        }
                        StickerButton {
                            objectName: "forgetPassphrase"
                            visible: Vault.sync.hasSshPassphrase
                            text: qsTr("Forget the SSH passphrase")
                            onClicked: Vault.sync.forgetSshPassphrase()
                        }
                        StickerButton {
                            objectName: "gitCommitButton"
                            visible: Vault.sync.manualCommits
                            enabled: Vault.writable && !Vault.sync.syncing
                            text: qsTr("Commit...")
                            onClicked: settingsCommit.open()
                        }
                        StickerButton {
                            objectName: "gitPushButton"
                            visible: Vault.sync.manualPushes
                            enabled: !Vault.sync.syncing
                            text: Vault.sync.unpushed > 0 ? qsTr("Push %n commit(s)", "", Vault.sync.unpushed) :
                                                            qsTr("Push")
                            onClicked: Vault.sync.push()
                        }
                        StickerButton {
                            enabled: Vault.isOpen && Vault.writable && !root.syncBusy
                            text: Vault.sync.configured ? qsTr("Sync with a folder instead...") :
                                                          qsTr("Sync with a folder...")
                            onClicked: syncFolderDialog.open()
                        }
                        StickerButton {
                            objectName: "syncWithDropbox"
                            visible: Vault.sync.dropboxAvailable
                            enabled: Vault.isOpen && Vault.writable && !root.syncBusy
                            text: qsTr("Sync with Dropbox...")
                            onClicked: {
                                dropboxForm.visible = !dropboxForm.visible
                                bucketForm.visible = false
                                driveForm.visible = false
                                gitForm.visible = false
                            }
                        }
                        StickerButton {
                            objectName: "syncWithDrive"
                            visible: Vault.sync.driveAvailable
                            enabled: Vault.isOpen && Vault.writable && !root.syncBusy
                            text: qsTr("Sync with Google Drive...")
                            onClicked: {
                                driveForm.visible = !driveForm.visible
                                bucketForm.visible = false
                                dropboxForm.visible = false
                                gitForm.visible = false
                            }
                        }
                        StickerButton {
                            objectName: "syncWithGit"
                            visible: Vault.sync.gitAvailable
                            enabled: Vault.isOpen && Vault.writable && !root.syncBusy
                            text: qsTr("Sync with git...")
                            onClicked: {
                                gitForm.visible = !gitForm.visible
                                if (gitForm.visible)
                                    gitForm.fillFromOwn()
                                bucketForm.visible = false
                                dropboxForm.visible = false
                                driveForm.visible = false
                            }
                        }
                        StickerButton {
                            objectName: "syncWithBucket"
                            enabled: Vault.isOpen && Vault.writable && !root.syncBusy
                            text: qsTr("Sync with S3...")
                            onClicked: {
                                bucketForm.visible = !bucketForm.visible
                                driveForm.visible = false
                                dropboxForm.visible = false
                                gitForm.visible = false
                            }
                        }
                    }
                    StickerButton {
                        objectName: "stopSyncing"
                        enabled: !root.syncBusy
                        visible: Vault.sync.configured
                        text: qsTr("Stop syncing")
                        onClicked: Vault.sync.stop()
                    }
                    // A git repository anywhere, reached as git reaches it from a terminal.
                    Column {
                        id: gitForm

                        /// The vault's own repository, when it is one: `{exists, origin, branch}`.
                        property var own: ({})

                        function fillFromOwn() {
                            own = Vault.sync.ownRepository()
                            if (!own.exists)
                                return
                            if (gitUrl.text.trim() === "")
                                gitUrl.text = own.origin
                            if (gitBranch.text.trim() === "")
                                gitBranch.text = own.branch
                        }

                        objectName: "gitForm"
                        visible: false
                        width: parent.width
                        spacing: Theme.space2

                        Text {
                            width: parent.width
                            wrapMode: Text.Wrap
                            text: qsTr(
                                      "A git repository on GitHub, GitLab, Codeberg, your own server or a NAS. Jot reaches it as git does from a terminal, with your SSH keys or saved logins, and keeps large files in Git LFS. Each sync is a commit.")
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textSm
                        }
                        Text {
                            readonly property bool usable: gitForm.own.origin !== ""
                                                           && gitForm.own.branch !== ""

                            objectName: "gitOwnRepository"
                            visible: gitForm.own.exists === true
                            width: parent.width
                            wrapMode: Text.Wrap
                            text: {
                                if (gitForm.own.origin === "")
                                    return qsTr(
                                                "This folder is a git repository with no origin. Add one with git remote add origin, then connect to it here.")
                                if (gitForm.own.branch === "")
                                    return qsTr(
                                                "This folder is a git repository on no branch. Check one out, then connect here.")
                                return qsTr(
                                            "This folder is a git repository already, so Jot syncs it on its own origin and branch and leaves how it is set up alone.")
                            }
                            color: usable ? Theme.textMuted : Theme.danger
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textSm
                        }
                        Field {
                            id: gitUrl
                            objectName: "gitUrl"
                            width: parent.width
                            placeholderText: qsTr("Address, such as git@github.com:you/notes.git")
                        }
                        Field {
                            id: gitBranch
                            objectName: "gitBranch"
                            width: parent.width
                            placeholderText: qsTr("Branch (main)")
                        }
                        StickerButton {
                            objectName: "connectGit"
                            accent: true
                            enabled: !root.syncBusy && gitUrl.text.trim() !== ""
                            text: Vault.sync.checking ? qsTr("Checking...") : qsTr("Connect")
                            onClicked: {
                                bucketForm.connecting = true
                                Vault.sync.connectGit(gitUrl.text, gitBranch.text)
                            }
                        }
                    }

                    // Jot's own folder in the user's Dropbox, let in by a code pasted back.
                    Column {
                        id: dropboxForm

                        objectName: "dropboxForm"
                        visible: false
                        width: parent.width
                        spacing: Theme.space2

                        Text {
                            width: parent.width
                            wrapMode: Text.Wrap
                            text: qsTr(
                                      "Jot keeps the notes in a folder of its own in your Dropbox, Apps/Jot, and sees nothing else there. Open Dropbox to let it in, then paste the code Dropbox shows.")
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textSm
                        }
                        StickerButton {
                            text: qsTr("Open Dropbox...")
                            onClicked: Qt.openUrlExternally(Vault.sync.startDropbox())
                        }
                        Field {
                            id: dropboxCode
                            objectName: "dropboxCode"
                            width: parent.width
                            placeholderText: qsTr("The code Dropbox shows")
                        }
                        Field {
                            id: dropboxFolder
                            objectName: "dropboxFolder"
                            width: parent.width
                            placeholderText: qsTr("Folder in Apps/Jot (optional)")
                        }
                        StickerButton {
                            objectName: "connectDropbox"
                            accent: true
                            enabled: !root.syncBusy && dropboxCode.text.trim() !== ""
                            text: Vault.sync.checking ? qsTr("Checking...") : qsTr("Connect")
                            onClicked: {
                                bucketForm.connecting = true
                                Vault.sync.connectDropbox(dropboxCode.text, dropboxFolder.text)
                            }
                        }
                    }

                    // A folder for the vault in Jot's folder in Google Drive.
                    Column {
                        id: driveForm
                        objectName: "driveForm"
                        visible: false
                        width: parent.width
                        spacing: Theme.space2

                        Text {
                            width: parent.width
                            wrapMode: Text.Wrap
                            text: qsTr(
                                      "Jot keeps the notes in a folder of its own in your Drive, Jot, and sees nothing else there. Give this vault the same folder name on each computer.")
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textSm
                        }
                        Field {
                            id: driveFolder
                            objectName: "driveFolder"
                            width: parent.width
                            text: Vault.name
                            placeholderText: qsTr("Folder in Jot")
                        }
                        StickerButton {
                            objectName: "connectDrive"
                            accent: true
                            enabled: !root.syncBusy
                            text: Vault.sync.checking ? qsTr("Waiting for Google...") : qsTr(
                                                            "Sign in to Google...")
                            onClicked: {
                                bucketForm.connecting = true
                                Vault.sync.connectDrive(driveFolder.text)
                            }
                        }
                    }

                    // An S3-compatible bucket: AWS, Cloudflare R2, Backblaze B2, MinIO, Wasabi.
                    Column {
                        id: bucketForm

                        objectName: "bucketForm"

                        /// Connect was pressed, here or for Dropbox, and the check it started has not
                        /// finished.
                        property bool connecting: false

                        visible: false
                        width: parent.width
                        spacing: Theme.space2

                        Text {
                            width: parent.width
                            wrapMode: Text.Wrap
                            text: qsTr(
                                      "An S3-compatible bucket, such as on AWS, Cloudflare R2, Backblaze B2, Wasabi or MinIO. The store must refuse writes over objects it was not told of, which Jot checks first. The key goes in your desktop's keyring.")
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textSm
                        }
                        Field {
                            id: bucketEndpoint
                            objectName: "bucketEndpoint"
                            width: parent.width
                            placeholderText: qsTr(
                                                 "Address, such as https://s3.us-east-1.amazonaws.com")
                        }
                        Row {
                            width: parent.width
                            spacing: Theme.space2

                            Field {
                                id: bucketRegion
                                objectName: "bucketRegion"
                                width: (parent.width - parent.spacing) / 3
                                placeholderText: qsTr("Region, or auto")
                            }
                            Field {
                                id: bucketName
                                objectName: "bucketName"
                                width: (parent.width - parent.spacing) * 2 / 3
                                placeholderText: qsTr("Bucket")
                            }
                        }
                        Field {
                            id: bucketFolder
                            objectName: "bucketFolder"
                            width: parent.width
                            placeholderText: qsTr("Folder in the bucket (optional)")
                        }
                        Field {
                            id: bucketKey
                            objectName: "bucketKey"
                            width: parent.width
                            placeholderText: qsTr("Access key ID")
                        }
                        Field {
                            id: bucketSecret
                            objectName: "bucketSecret"
                            width: parent.width
                            placeholderText: qsTr("Secret access key")
                            echoMode: TextInput.Password
                        }
                        StickerButton {
                            objectName: "connectBucket"
                            accent: true
                            enabled: !root.syncBusy && bucketEndpoint.text !== ""
                                     && bucketRegion.text !== "" && bucketName.text !== ""
                                     && bucketKey.text !== "" && bucketSecret.text !== ""
                            text: Vault.sync.checking ? qsTr("Checking...") : qsTr("Connect")
                            onClicked: {
                                bucketForm.connecting = true
                                Vault.sync.syncWithBucket(bucketEndpoint.text, bucketRegion.text,
                                                          bucketName.text, bucketFolder.text,
                                                          bucketKey.text, bucketSecret.text)
                            }
                        }
                        Connections {
                            target: Vault.sync
                            function onChanged() {
                                // Connected: the form, and the secret typed into it, go. Only once the
                                // check that Connect started is over, not on every change to sync.
                                if (!bucketForm.connecting || Vault.sync.checking)
                                    return
                                bucketForm.connecting = false
                                if (Vault.sync.problem === "") {
                                    bucketSecret.text = ""
                                    dropboxCode.text = ""
                                    bucketForm.visible = false
                                    dropboxForm.visible = false
                                    driveForm.visible = false
                                    gitForm.visible = false
                                }
                            }
                        }
                    }

                    Text {
                        visible: !Vault.sync.configured && Vault.sync.problem !== ""
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: Vault.sync.problem
                        color: Theme.danger
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                // How Jot commits to a git remote; kept in the vault, so every computer agrees.
                Section {
                    id: gitOptions

                    function load() {
                        gitMessage.text = Vault.vaultSetting("gitMessage")
                        gitHooks.checked = ["true", "yes", "on"].includes(Vault.vaultSetting(
                                                                              "gitHooks").toLowerCase(
                                                                              ))
                        gitCommitAuto.checked = Vault.vaultSetting("gitCommit").toLowerCase()
                                !== "manual"
                        gitPushAuto.checked = Vault.vaultSetting("gitPush").toLowerCase()
                                !== "manual"
                        gitPull.currentValue = Vault.vaultSetting("gitPull").toLowerCase()
                                === "merge" ? "merge" : "rebase"
                        const sign = Vault.vaultSetting("gitSign").toLowerCase()
                        gitSign.currentValue = ["true", "yes", "on"].includes(sign) ? "always" : ["false",
                                                                                                  "no", "off"].includes(
                                                                                          sign) ? "never" :
                                                                                                  "git"
                    }

                    objectName: "gitOptions"
                    title: qsTr("Git commits")
                    visible: root.tab === "sync" && Vault.sync.git
                    onVisibleChanged: if (visible)
                                          load()

                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "Kept with the notes, so every computer commits the same way. Commits are made as git's own user, or as Jot when git has none.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Field {
                        id: gitMessage

                        objectName: "gitMessage"
                        width: parent.width
                        enabled: Vault.writable
                        placeholderText: Vault.sync.defaultCommitMessage()
                        Accessible.name: qsTr("Commit message")
                        onEditingFinished: Vault.setVaultSetting("gitMessage", text.trim())
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "{device}, {date} and {time} say where and when; {count} and {files} say what changed.")
                        color: Theme.textFaint
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textXs
                    }
                    Toggle {
                        id: gitCommitAuto

                        objectName: "gitCommitAuto"
                        width: parent.width
                        enabled: Vault.writable
                        text: qsTr("Commit what changed on each sync")
                        onToggled: Vault.setVaultSetting("gitCommit", checked ? null : "manual")
                    }
                    Toggle {
                        id: gitPushAuto

                        objectName: "gitPushAuto"
                        width: parent.width
                        enabled: Vault.writable
                        text: qsTr("Push on each sync")
                        onToggled: Vault.setVaultSetting("gitPush", checked ? null : "manual")
                    }
                    Toggle {
                        id: gitHooks

                        objectName: "gitHooks"
                        width: parent.width
                        enabled: Vault.writable
                        text: qsTr("Run the repository's hooks on each commit")
                        onToggled: Vault.setVaultSetting("gitHooks", checked ? true : null)
                    }
                    Row {
                        spacing: Theme.space3

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Bring in changes by")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textMd
                        }
                        Dropdown {
                            id: gitPull

                            objectName: "gitPull"
                            anchors.verticalCenter: parent.verticalCenter
                            enabled: Vault.writable
                            model: [
                                {
                                    "id": "rebase",
                                    "name": qsTr("Rebasing")
                                },
                                {
                                    "id": "merge",
                                    "name": qsTr("Merging")
                                }
                            ]
                            currentValue: "rebase"
                            onActivated: value => Vault.setVaultSetting("gitPull", value
                                                                        === "merge" ? "merge" :
                                                                                      null)
                        }
                    }
                    Row {
                        spacing: Theme.space3

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Sign commits")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textMd
                        }
                        Dropdown {
                            id: gitSign

                            objectName: "gitSign"
                            anchors.verticalCenter: parent.verticalCenter
                            enabled: Vault.writable
                            model: [
                                {
                                    "id": "git",
                                    "name": qsTr("As git is set up")
                                },
                                {
                                    "id": "always",
                                    "name": qsTr("Always")
                                },
                                {
                                    "id": "never",
                                    "name": qsTr("Never")
                                }
                            ]
                            currentValue: "git"
                            onActivated: value => Vault.setVaultSetting("gitSign", value === "git"
                                                                        ? null : value === "always")
                        }
                    }
                }

                Section {
                    title: qsTr("Updates")
                    visible: root.tab === "general" && !Release.devel

                    Toggle {
                        width: parent.width
                        text: qsTr("Say when a new release is out")
                        checked: Settings.checkForUpdates
                        onToggled: Settings.checkForUpdates = checked
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "Once a day, Jot asks GitHub for its latest release. The app shows it in the ? menu, and the jot command after it runs.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                Section {
                    title: qsTr("Note lists")
                    visible: root.tab === "general"

                    Row {
                        spacing: Theme.space3

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Sort notes")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textMd
                        }
                        Dropdown {
                            objectName: "defaultSort"
                            anchors.verticalCenter: parent.verticalCenter
                            minimumWidth: 200
                            textRole: "name"
                            valueRole: "id"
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
                            ]
                            currentValue: Settings.noteSort.replace(/^-/, "")
                            Accessible.name: qsTr("Default note sort")
                            // The way round stays as it was.
                            onActivated: value => Settings.noteSort = Settings.noteSort.startsWith(
                                                      "-") ? "-" + value : value
                        }
                        // Each order's two ways, in its own words.
                        Dropdown {
                            objectName: "defaultSortDirection"
                            anchors.verticalCenter: parent.verticalCenter
                            minimumWidth: 160
                            model: {
                                const by = Settings.noteSort.replace(/^-/, "")
                                const ways = {
                                    "updated": [qsTr("Newest changes first"), qsTr(
                                            "Oldest changes first")],
                                    "created": [qsTr("Newest first"), qsTr("Oldest first")],
                                    "title": [qsTr("A to Z"), qsTr("Z to A")]
                                }[by]
                                return [
                                            {
                                                "id": by,
                                                "name": ways[0]
                                            },
                                            {
                                                "id": "-" + by,
                                                "name": ways[1]
                                            }
                                        ]
                            }
                            currentValue: Settings.noteSort
                            Accessible.name: qsTr("Which way round")
                            onActivated: value => Settings.noteSort = value
                        }
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "How note lists are sorted, unless a notebook keeps a sort of its own.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                Section {
                    title: qsTr("Trash")
                    visible: root.tab === "general"

                    Row {
                        spacing: Theme.space3

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Keep deleted notes")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textMd
                        }
                        Dropdown {
                            objectName: "trashDays"
                            anchors.verticalCenter: parent.verticalCenter
                            minimumWidth: 260
                            model: [
                                {
                                    "id": 0,
                                    "name": qsTr("Until I delete them")
                                },
                                {
                                    "id": 30,
                                    "name": qsTr("30 days, then in the desktop's trash")
                                }
                            ]
                            currentValue: Settings.trashDays
                            Accessible.name: qsTr("Keep deleted notes")
                            onActivated: value => Settings.trashDays = value
                        }
                    }
                    Toggle {
                        objectName: "searchTrash"
                        width: parent.width
                        text: qsTr("Include the trash in search results")
                        checked: Settings.searchTrash
                        onToggled: Settings.searchTrash = checked
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "Deleted notes go to Jot's own trash, in the .jot/trash folder of your notes, which is never synced.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                Section {
                    title: qsTr("Order")
                    visible: root.tab === "tasks"

                    Row {
                        spacing: Theme.space3

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("List to-dos by")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textMd
                        }
                        Dropdown {
                            objectName: "tasksSort"
                            anchors.verticalCenter: parent.verticalCenter
                            minimumWidth: 160
                            model: [
                                {
                                    "id": "due",
                                    "name": qsTr("Due date")
                                },
                                {
                                    "id": "created",
                                    "name": qsTr("Created")
                                },
                                {
                                    "id": "title",
                                    "name": qsTr("Name")
                                },
                                {
                                    "id": "priority",
                                    "name": qsTr("Priority")
                                }
                            ]
                            currentValue: Settings.tasksSort
                            Accessible.name: qsTr("List to-dos by")
                            onActivated: value => Settings.tasksSort = value
                        }
                        // Each order's two ways, in its own words.
                        Dropdown {
                            objectName: "tasksSortDirection"
                            anchors.verticalCenter: parent.verticalCenter
                            minimumWidth: 160
                            model: {
                                const ways = {
                                    "due": [qsTr("Soonest first"), qsTr("Latest first")],
                                    "created": [qsTr("Oldest first"), qsTr("Newest first")],
                                    "title": [qsTr("A to Z"), qsTr("Z to A")],
                                    "priority": [qsTr("High to low"), qsTr("Low to high")]
                                }[Settings.tasksSort]
                                return [
                                            {
                                                "id": false,
                                                "name": ways[0]
                                            },
                                            {
                                                "id": true,
                                                "name": ways[1]
                                            }
                                        ]
                            }
                            currentValue: Settings.tasksSortDescending
                            Accessible.name: qsTr("Which way round")
                            onActivated: value => Settings.tasksSortDescending = value
                        }
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "By due date, to-dos come under the day they are due. Created goes by when their note was made. To-dos with no day or priority come last. Done ones are always most recent first.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                Section {
                    title: qsTr("Reminders")
                    visible: root.tab === "tasks"

                    Toggle {
                        width: parent.width
                        text: qsTr("Remind me when a to-do comes due")
                        checked: Settings.remindersOn
                        onToggled: Settings.remindersOn = checked
                    }
                    Row {
                        spacing: Theme.space3
                        enabled: Settings.remindersOn

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("For those due on a day without a time, at")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textMd
                        }
                        Field {
                            id: reminderTime

                            anchors.verticalCenter: parent.verticalCenter
                            width: 72
                            text: Settings.reminderTime
                            inputMethodHints: Qt.ImhTime
                            Accessible.name: qsTr("Reminder time for to-dos without a time")
                            // A time Settings cannot read goes back to the one it has.
                            onEditingFinished: {
                                Settings.reminderTime = text
                                text = Settings.reminderTime
                            }
                        }
                    }
                    Toggle {
                        width: parent.width
                        text: qsTr("Keep running in the tray when the window closes")
                        checked: Settings.keepRunning
                        onToggled: Settings.keepRunning = checked
                    }
                    WhyDisabled {
                        width: parent.width
                        visible: StartAtLogin.available
                        target: startAtLogin
                        reason: qsTr(
                                    "Jot starts at login only to keep running in the tray, so turn that on first.")

                        Toggle {
                            id: startAtLogin

                            width: parent.width
                            enabled: Settings.keepRunning
                            text: qsTr("Start Jot when I log in")
                            checked: StartAtLogin.enabled
                            onToggled: StartAtLogin.enabled = checked
                        }
                    }
                    Text {
                        width: parent.width
                        visible: StartAtLogin.error !== ""
                        wrapMode: Text.Wrap
                        text: StartAtLogin.error
                        color: Theme.danger
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "Reminders come while Jot is running, with its window open or in the tray, and those that came due while it was closed are told when it starts.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                Section {
                    title: qsTr("Theme")
                    visible: root.tab === "appearance"

                    Dropdown {
                        model: Themes.available
                        currentValue: Themes.current
                        Accessible.name: qsTr("Theme")
                        onActivated: value => Themes.use(value)
                    }

                    Flow {
                        width: parent.width
                        spacing: Theme.space2

                        StickerButton {
                            text: Themes.editable ? qsTr("Edit colors") : qsTr("Customize colors")
                            onClicked: {
                                if (Themes.customize())
                                    root.editColorsRequested()
                            }
                        }
                        StickerButton {
                            text: qsTr("Import...")
                            onClicked: importDialog.open()
                        }
                        StickerButton {
                            text: qsTr("Export...")
                            onClicked: exportDialog.open()
                        }
                        // Deleting takes a second click, since the file is gone for good.
                        DangerButton {
                            visible: Themes.editable
                            label: qsTr("Delete theme")
                            armedLabel: qsTr("Click again to delete")
                            onConfirmed: Themes.removeCurrent()
                        }
                    }

                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "Themes are shared with Callie, so a theme file works in either app.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }

                    Text {
                        visible: Themes.error !== ""
                        width: parent.width
                        text: Themes.error
                        wrapMode: Text.Wrap
                        color: Theme.danger
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                Section {
                    title: qsTr("Text size")
                    visible: root.tab === "appearance"

                    Row {
                        spacing: Theme.space2

                        Repeater {
                            model: [90, 100, 110, 125, 150]

                            PillButton {
                                id: sizeChoice
                                required property int modelData
                                objectName: "textScale-" + sizeChoice.modelData
                                label: qsTr("%1%").arg(sizeChoice.modelData)
                                selected: Settings.textScale === sizeChoice.modelData
                                onClicked: Settings.textScale = sizeChoice.modelData
                            }
                        }
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "All of Jot's text, on top of the text size your desktop sets, which Jot follows. Ctrl+= and Ctrl+- zoom only the note, and Ctrl+0 puts it back.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                Section {
                    title: qsTr("Note text")
                    visible: root.tab === "appearance"

                    Row {
                        spacing: Theme.space2

                        Repeater {
                            model: [
                                {
                                    "id": "",
                                    "label": qsTr("Theme font")
                                },
                                {
                                    "id": "serif",
                                    "label": qsTr("Serif")
                                },
                                {
                                    "id": "mono",
                                    "label": qsTr("Mono")
                                }
                            ]

                            PillButton {
                                id: fontChoice
                                required property var modelData
                                label: fontChoice.modelData.label
                                selected: Settings.noteFont === fontChoice.modelData.id
                                onClicked: Settings.noteFont = fontChoice.modelData.id
                            }
                        }
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "The font notes are written in. Serif suits long writing; mono lines up columns of text.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                Section {
                    title: qsTr("From anywhere")
                    visible: root.tab === "keyboard"

                    Text {
                        objectName: "fromAnywhereHelp"
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: QuickCapture.available ? qsTr(
                                                           "Give quick add, or any command, a key that works in every app, even with Jot's window closed. Your desktop asks to allow each one, and its shortcut settings can change the key.") :
                                                       qsTr("Your desktop has no keys to give apps for use from anywhere. Bind one to jot-gui --quick-add in its shortcut settings to add a to-do from anywhere.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Toggle {
                        objectName: "quickCaptureKey"
                        width: parent.width
                        visible: QuickCapture.available
                        text: QuickCapture.trigger !== "" ? qsTr("Quick add with %1").arg(
                                                                QuickCapture.trigger) : qsTr(
                                                                "Quick add")
                        checked: Settings.quickCaptureKey
                        onToggled: Settings.quickCaptureKey = checked
                    }
                    // Any other command can have a key from anywhere too, the desktop's to give.
                    KeyRouter {
                        id: globalKeys
                    }
                    Repeater {
                        model: QuickCapture.available ? Settings.globalShortcuts : []

                        Item {
                            id: globalRow

                            required property string modelData
                            readonly property string label: modelData === "showWindow" ? qsTr(
                                                                                             "Show Jot's window") :
                                                                                         globalKeys.commands(
                                                                                             "", []).find(
                                                                                             each => each.id
                                                                                                     === modelData)
                                                                                         ?.label
                                                                                         ?? modelData

                            objectName: "globalShortcut"
                            width: parent.width
                            height: Theme.listRowHeight

                            Text {
                                anchors {
                                    left: parent.left
                                    right: removeGlobal.left
                                    rightMargin: Theme.space3
                                    verticalCenter: parent.verticalCenter
                                }
                                elide: Text.ElideRight
                                text: (QuickCapture.triggers[globalRow.modelData] ?? "") !== ""
                                      ? qsTr("%1 with %2").arg(globalRow.label).arg(
                                            QuickCapture.triggers[globalRow.modelData]) :
                                        globalRow.label
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.textMd
                            }
                            CloseButton {
                                id: removeGlobal

                                anchors {
                                    right: parent.right
                                    verticalCenter: parent.verticalCenter
                                }
                                tip: ""
                                Accessible.name: qsTr("No key from anywhere for %1").arg(
                                                     globalRow.label)
                                onClicked: Settings.globalShortcuts
                                           = Settings.globalShortcuts.filter(each => each
                                                                                     !== globalRow.modelData)
                            }
                        }
                    }
                    StickerButton {
                        id: addGlobal

                        objectName: "addGlobalShortcut"
                        visible: QuickCapture.available
                        text: qsTr("Add a command...")
                        onClicked: globalMenu.popup(addGlobal, 0, addGlobal.height + Theme.space1)

                        MenuCard {
                            id: globalMenu

                            minimumWidth: 280

                            Repeater {
                                model: globalMenu.opened ? [
                                                               {
                                                                   "id": "showWindow",
                                                                   "label": qsTr(
                                                                                "Show Jot's window")
                                                               }
                                                           ].concat(globalKeys.commands("",
                                                                                        [])).filter(
                                                               each => !Settings.globalShortcuts.includes(
                                                                           each.id)) : []

                                MenuEntry {
                                    required property var modelData
                                    text: modelData.label
                                    onTriggered: Settings.globalShortcuts
                                                 = Settings.globalShortcuts.concat([modelData.id])
                                }
                            }
                        }
                    }
                }

                Section {
                    title: qsTr("Vi mode")
                    visible: root.tab === "keyboard"

                    Toggle {
                        width: parent.width
                        text: qsTr("Move around and edit with single keys")
                        checked: Settings.viMode
                        onToggled: Settings.viMode = checked
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "Notes open in normal mode: h, j, k and l move, i or a starts typing, Esc stops, v selects. Out of a note, j and k go through the list. The leader key starts a command; ? lists them all.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Row {
                        enabled: Settings.viMode
                        opacity: enabled ? 1 : Theme.fadedOpacity
                        spacing: Theme.space2

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Leader")
                            color: Theme.textFaint
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textSm
                            font.weight: Theme.weightHeavy
                        }
                        Repeater {
                            model: [
                                {
                                    "key": ",",
                                    "label": ","
                                },
                                {
                                    "key": ":",
                                    "label": ":"
                                },
                                {
                                    "key": " ",
                                    "label": qsTr("Space")
                                }
                            ]

                            PillButton {
                                id: leaderChoice
                                required property var modelData
                                label: leaderChoice.modelData.label
                                selected: Settings.leaderKey === leaderChoice.modelData.key
                                onClicked: Settings.leaderKey = leaderChoice.modelData.key
                            }
                        }
                    }
                    Row {
                        enabled: Settings.viMode
                        opacity: enabled ? 1 : Theme.fadedOpacity
                        spacing: Theme.space2

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Wait for the next key")
                            color: Theme.textFaint
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textSm
                            font.weight: Theme.weightHeavy
                        }
                        StickerButton {
                            anchors.verticalCenter: parent.verticalCenter
                            glyph: "minimize"
                            Accessible.name: qsTr("Wait half a second less")
                            enabled: Settings.leaderTimeout > 0
                            onClicked: Settings.leaderTimeout = Math.max(0, Settings.leaderTimeout
                                                                         - 500)
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            // As wide as its longest wording, so the buttons beside it stay put.
                            width: Math.max(implicitWidth, longest.advanceWidth)
                            horizontalAlignment: Text.AlignHCenter

                            TextMetrics {
                                id: longest
                                text: qsTr("until Esc")
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.textMd
                                font.weight: Theme.weightBold
                            }

                            text: Settings.leaderTimeout === 0 ? qsTr("until Esc") : qsTr(
                                                                     "%1 s").arg(Number(
                                                                                     Settings.leaderTimeout
                                                                                     / 1000).toLocaleString(
                                                                                     Qt.locale(),
                                                                                     "f", 1))
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textMd
                            font.weight: Theme.weightBold
                        }
                        StickerButton {
                            anchors.verticalCenter: parent.verticalCenter
                            glyph: "plus"
                            Accessible.name: qsTr("Wait half a second more")
                            onClicked: Settings.leaderTimeout += 500
                        }
                    }
                    // Lines kept between the cursor and the edges of the view, as vim's scrolloff.
                    Row {
                        enabled: Settings.viMode
                        opacity: enabled ? 1 : Theme.fadedOpacity
                        spacing: Theme.space2

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Lines kept around the cursor")
                            color: Theme.textFaint
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textSm
                            font.weight: Theme.weightHeavy
                        }
                        StickerButton {
                            objectName: "viScrollMarginLess"
                            anchors.verticalCenter: parent.verticalCenter
                            glyph: "minimize"
                            Accessible.name: qsTr("Keep fewer lines around the cursor")
                            enabled: Settings.viScrollMargin > 0
                            onClicked: Settings.viScrollMargin = Math.max(0,
                                                                          Settings.viScrollMargin
                                                                          - 1)
                        }
                        Text {
                            objectName: "viScrollMargin"
                            anchors.verticalCenter: parent.verticalCenter
                            // As wide as two digits, so the buttons beside it stay put.
                            width: Math.max(implicitWidth, twoDigits.advanceWidth)
                            horizontalAlignment: Text.AlignHCenter

                            TextMetrics {
                                id: twoDigits
                                text: "88"
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.textMd
                                font.weight: Theme.weightBold
                            }

                            text: Settings.viScrollMargin
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textMd
                            font.weight: Theme.weightBold
                        }
                        StickerButton {
                            objectName: "viScrollMarginMore"
                            anchors.verticalCenter: parent.verticalCenter
                            glyph: "plus"
                            Accessible.name: qsTr("Keep more lines around the cursor")
                            onClicked: Settings.viScrollMargin += 1
                        }
                    }
                }

                Section {
                    title: qsTr("Developer")
                    visible: root.tab === "developer"

                    Toggle {
                        objectName: "developerMode"
                        width: parent.width
                        text: qsTr("Developer mode")
                        checked: Settings.developerMode
                        onToggled: Settings.developerMode = checked
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "Shows each note's file path in the vault under its title, to copy.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                    Toggle {
                        objectName: "verboseLogging"
                        width: parent.width
                        text: qsTr("Log debug details")
                        checked: Settings.verboseLogging
                        onToggled: Settings.verboseLogging = checked
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "Writes Jot's debug lines to the log. They can include note titles and paths, so turn it off again before sharing logs widely.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                Section {
                    title: qsTr("Folders")
                    visible: root.tab === "developer"

                    Flow {
                        width: parent.width
                        spacing: Theme.space2

                        StickerButton {
                            text: qsTr("Settings")
                            onClicked: Support.openFolder("config")
                        }
                        StickerButton {
                            text: qsTr("Search index")
                            onClicked: Support.openFolder("cache")
                        }
                        StickerButton {
                            text: qsTr("Logs")
                            onClicked: Support.openLogs()
                        }
                    }
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr(
                                  "Your notes are only ever the files in your notes folder. The search index is rebuilt from them whenever it is missing.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                    }
                }

                // The settings files' format, for those who edit them by hand.
                Text {
                    objectName: "settingsFormat"
                    visible: root.tab === "developer"
                    text: "<a href=\"%1\">%2</a>".arg(Release.settingsFormat).arg(qsTr(
                                                                                      "Settings file format"))
                    textFormat: Text.StyledText
                    linkColor: Theme.accent
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.textSm
                    onLinkActivated: link => Qt.openUrlExternally(link)

                    HoverHandler {
                        cursorShape: Qt.PointingHandCursor
                    }
                }

                DangerButton {
                    visible: root.tab === "general"
                    label: qsTr("Reset to defaults")
                    armedLabel: qsTr("Click again to reset")
                    // Settings forget the theme too, so the default one comes back.
                    onConfirmed: {
                        Settings.reset()
                        Themes.useDefault()
                    }
                }
            }
        }
    }

    FolderDialog {
        id: folderDialog
        title: qsTr("Choose a folder for your notes")
        currentFolder: Vault.rootUrl
        onAccepted: Vault.openFolder(selectedFolder)
    }

    FolderDialog {
        id: syncFolderDialog
        title: qsTr("Choose a folder to sync with")
        onAccepted: Vault.sync.syncWithFolder(selectedFolder)
    }

    FileDialog {
        id: importDialog
        title: qsTr("Import a theme")
        nameFilters: [qsTr("Themes (*.toml *.yaml *.yml)")]
        onAccepted: Themes.importFrom(selectedFile)
    }

    FileDialog {
        id: exportDialog
        title: qsTr("Export this theme")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "toml"
        nameFilters: [qsTr("Themes (*.toml)")]
        onAccepted: Themes.exportTo(selectedFile)
    }

    /// A small heading over a group of related settings.
    component Section: Column {
        id: section

        property string title
        default property alias content: rows.data

        width: parent ? parent.width : 0
        spacing: Theme.space3

        Text {
            text: section.title.toUpperCase()
            color: Theme.textFaint
            font.family: Theme.fontFamily
            font.pixelSize: Theme.textXs
            font.weight: Theme.weightHeavy
            font.letterSpacing: 0.6
        }
        Column {
            id: rows
            width: parent.width
            spacing: Theme.space3
        }
    }

    CommitDialog {
        id: settingsCommit
    }
}
