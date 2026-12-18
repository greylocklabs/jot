pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick
import QtQuick.Controls

/// A note's properties as a compact card above its text, in place of the front matter they are
/// written in: its type and the card's actions at the head, then the type's properties, then any
/// other keys.
Item {
    id: root

    /// As MarkdownStyler::properties gives them.
    property var rows: []
    /// Shows the values without a way to change them, as Read does.
    property bool readOnly: false
    /// Also shows the type's properties the note leaves empty, as it does until they are hidden.
    property bool showEmpty: true
    /// Shows the fields for a key of the note's own.
    property bool adding: false
    readonly property int emptyCount: rows.filter(row => !row.present).length
    /// The type's row, when the note has one; the type's dropdown heads the card either way.
    readonly property var typeRow: rows.find(row => row.kind === "type") ?? null
    /// A row's height, kept small so the note's text starts soon.
    readonly property int rowHeight: AppTheme.compactRowHeight

    /// Whether the note has `key` already, which Add would write over.
    function taken(key) {
        return rows.some(row => row.present && row.key === key.trim())
    }

    /// A type was picked for the note, so the editor can offer its template.
    signal typePicked(string name)
    /// The front matter is to be edited as text, which Source shows.
    signal textRequested

    /// A small action in the card's corner, in the accent.
    component CardAction: AbstractButton {
        id: action

        property string glyph
        property string label

        implicitWidth: actionRow.implicitWidth + 2 * Theme.space2
        implicitHeight: root.rowHeight
        hoverEnabled: true
        Accessible.name: label

        background: Rectangle {
            radius: Theme.radiusSm
            color: action.hovered || action.visualFocus ? Theme.surfaceAlt : "transparent"
        }
        contentItem: Item {
            Row {
                id: actionRow

                anchors.centerIn: parent
                spacing: Theme.space1

                Glyph {
                    anchors.verticalCenter: parent.verticalCenter
                    implicitWidth: Theme.smallGlyphSize
                    implicitHeight: Theme.smallGlyphSize
                    name: action.glyph
                    color: Theme.accent
                    stroke: Theme.fineGlyphStroke
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: action.label
                    color: Theme.accent
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.textXs
                    font.weight: Theme.weightHeavy
                }
            }
        }
    }

    objectName: "propertiesPanel"
    implicitHeight: card.height + Theme.space3

    // The card, set apart from the note's text by its own fill and edge.
    Rectangle {
        id: card

        width: root.width
        height: column.implicitHeight + 2 * Theme.space1
        radius: Theme.radiusMd
        color: Theme.surface
        border.color: Theme.border

        Column {
            id: column

            x: Theme.space3
            y: Theme.space1
            width: card.width - Theme.space3 - Theme.space2
            spacing: 0

            // The head: the note's type, then what can be done with the card.
            Item {
                width: column.width
                height: Math.max(root.rowHeight + Theme.space2, typeEditor.height, actions.height)

                Loader {
                    id: typeEditor

                    anchors.verticalCenter: parent.verticalCenter
                    // Always there to be set, reading No type until it is; Read shows one only
                    // when the note has it.
                    active: !root.readOnly || root.typeRow !== null
                    sourceComponent: root.readOnly ? typeShown : typePicker
                }
                Row {
                    id: actions

                    anchors {
                        right: parent.right
                        verticalCenter: parent.verticalCenter
                    }
                    visible: !root.readOnly
                    spacing: Theme.space1

                    CardAction {
                        objectName: "addPropertyShown"
                        visible: !root.adding
                        glyph: "plus"
                        label: qsTr("Add")
                        Accessible.name: qsTr("Add a property")
                        onClicked: {
                            root.adding = true
                            newKey.forceActiveFocus()
                        }
                    }
                    CardAction {
                        objectName: "editAsText"
                        glyph: "braces"
                        label: qsTr("Text")
                        Accessible.name: qsTr("Edit as text")
                        onClicked: root.textRequested()
                    }
                }

                Component {
                    id: typePicker

                    Dropdown {
                        readonly property var types: Vault.noteTypes
                        readonly property string written: root.typeRow ? root.typeRow.value : ""

                        objectName: "propertyType"
                        // Its text in line with the keys below and its caret just after it, as
                        // the fields under it are quiet until pointed at; a long type is cut
                        // short before the actions.
                        quiet: true
                        x: -leftPadding
                        leftPadding: Theme.space2
                        minimumWidth: 0
                        maximumWidth: column.width - actions.width - Theme.space3
                        implicitHeight: root.rowHeight
                        /// The type the note names, as the vault has it; none when it names none
                        /// the vault knows.
                        readonly property var known: {
                            const name = written.trim().toLowerCase()
                            return types.find(each => each.name.toLowerCase() === name
                                                      || each.id.toLowerCase() === name) ?? null
                        }
                        /// A type the note names that the vault does not have, so it still shows.
                        readonly property bool stray: written.trim() !== "" && known === null

                        model: [
                            {
                                "id": "",
                                "name": qsTr("No type")
                            }
                        ].concat(stray ? [
                                             {
                                                 "id": written,
                                                 "name": qsTr("%1 (not a type)").arg(written)
                                             }
                                         ] : []).concat(types.map(type => ({
                                             "id": type.name,
                                             "name": type.name
                                         })))
                        // A type written in another case still shows as the type it names.
                        currentValue: known ? known.name : written
                        Accessible.name: qsTr("Type")
                        onActivated: value => root.typePicked(value)
                    }
                }
                Component {
                    id: typeShown

                    Text {
                        text: root.typeRow && root.typeRow.value !== "" ? root.typeRow.value : qsTr(
                                                                              "No type")

                        textFormat: Text.PlainText
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textSm
                        font.weight: Theme.weightHeavy
                    }
                }
            }

            Repeater {
                model: root.rows.filter(row => row.kind !== "type" && (row.present || (
                                                                           root.showEmpty &&
                                                                           !root.readOnly)))

                Item {
                    id: row

                    required property var modelData
                    readonly property string key: modelData.key
                    readonly property string kind: modelData.kind
                    readonly property string value: modelData.value
                    readonly property string problem: modelData.problem ?? ""
                    readonly property real lineHeight: Math.max(root.rowHeight,
                                                                editor.implicitHeight)

                    /// Sets the property, as text, a list's items as text with commas, or a bool.
                    function write(value) {
                        Vault.setNoteProperty(row.key, value)
                    }

                    objectName: "propertyRow"
                    width: column.width
                    height: lineHeight + (problemText.visible ? problemText.implicitHeight : 0)
                            + Theme.space1

                    HoverHandler {
                        id: rowHover
                    }
                    Text {
                        id: label

                        y: (row.lineHeight - height) / 2
                        width: Math.min(AppTheme.formLabelWidth, row.width / 3)
                        text: row.key
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: row.problem !== "" ? Theme.danger : Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textXs
                    }
                    Loader {
                        id: editor

                        /// The room up to the clear button, which text takes; a choice or a
                        /// day keeps its own width, as a small button in the row.
                        readonly property real room: remove.x - Theme.space1 - x

                        x: label.x + label.width + Theme.space3
                        y: (row.lineHeight - implicitHeight) / 2
                        sourceComponent: {
                            if (root.readOnly || row.kind === "nested")
                                return shownValue
                            switch (row.kind) {
                            case "choice":
                                return row.modelData.list ? textValue : choice
                            case "checkbox":
                                return row.modelData.list ? textValue : checkbox
                            case "date":
                                return row.modelData.list ? textValue : datePick
                            default:
                                return textValue
                            }
                        }
                    }
                    // Takes the value away; a type's property stays, empty, to fill in later.
                    StickerButton {
                        id: remove

                        objectName: "removeProperty"
                        anchors.right: parent.right
                        y: (row.lineHeight - height) / 2
                        width: height
                        // Not for a nested value, which the panel leaves to Source.
                        readonly property bool shown: !root.readOnly && row.modelData.present
                                                      && row.kind !== "nested"

                        opacity: shown && (rowHover.hovered || activeFocus) ? 1 : 0
                        enabled: shown
                        glyph: "close"
                        Accessible.name: qsTr("Clear %1").arg(row.key)
                        onClicked: row.write("")
                    }
                    Text {
                        id: problemText

                        anchors {
                            left: editor.left
                            right: remove.left
                            top: editor.bottom
                        }
                        visible: row.problem !== ""
                        text: row.problem
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        color: Theme.danger
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.textXs
                    }

                    Component {
                        id: shownValue

                        Text {
                            text: row.kind === "nested" ? qsTr(
                                                              "Set in the note's front matter, in Source") :
                                                          row.value !== "" ? row.value : "-"
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            verticalAlignment: Text.AlignVCenter
                            width: editor.room
                            height: root.rowHeight
                            color: row.value !== "" && row.kind !== "nested" ? Theme.text :
                                                                               Theme.textFaint
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.textSm
                        }
                    }
                    Component {
                        id: choice

                        Dropdown {
                            /// The value as written, when it is none of the choices, so it shows.
                            readonly property bool stray: row.value !== "" &&
                                                          !row.modelData.choices.some(each
                                                                                      => each.toLowerCase(
                                                                                             ) === row.value.toLowerCase(
                                                                                             ))

                            objectName: "propertyChoice"
                            minimumWidth: AppTheme.formPickerWidth
                            implicitHeight: root.rowHeight
                            model: [
                                {
                                    "id": "",
                                    "name": qsTr("None")
                                }
                            ].concat(stray ? [
                                                 {
                                                     "id": row.value,
                                                     "name": qsTr("%1 (not a choice)").arg(
                                                                 row.value)
                                                 }
                                             ] : []).concat(row.modelData.choices.map(each => ({
                                                 "id": each,
                                                 "name": each
                                             })))
                            currentValue: stray ? row.value : row.modelData.choices.find(each
                                                                                         => each.toLowerCase(
                                                                                                ) === row.value.toLowerCase(
                                                                                                )) ?? ""
                            Accessible.name: row.key
                            onActivated: value => row.write(value)
                        }
                    }
                    Component {
                        id: checkbox

                        CheckBox {
                            objectName: "propertyCheck"
                            checked: ["true", "yes"].includes(row.value.toLowerCase())
                            text: ""
                            Accessible.name: row.key
                            onClicked: row.write(checked)
                        }
                    }
                    Component {
                        id: datePick

                        DatePicker {
                            objectName: "propertyDate"
                            implicitHeight: root.rowHeight
                            day: row.value !== "" ? Date.fromLocaleString(Qt.locale(), row.value.slice(
                                                                              0, 10), "yyyy-MM-dd") :
                                                    new Date(NaN)
                            placeholder: qsTr("Pick a day")
                            Accessible.name: row.key
                            onPicked: day => row.write(Qt.formatDate(day, "yyyy-MM-dd"))
                        }
                    }
                    Component {
                        id: textValue

                        Field {
                            id: field

                            /// What is being typed for a link: the last of a list's items.
                            readonly property string typed: text.slice(text.lastIndexOf(",") + 1).trim(
                                                                )

                            objectName: "propertyText"
                            width: editor.room
                            text: row.value
                            leftPadding: Theme.space2
                            rightPadding: Theme.space2
                            topPadding: Theme.space1
                            bottomPadding: Theme.space1
                            font.pixelSize: Theme.textSm
                            placeholderText: row.kind === "link" && row.modelData.linkType !== "" ? qsTr(
                                                                                                        "A %1").arg(
                                                                                                        row.modelData.linkType) :
                                                                                                    row.modelData.list
                                                                                                    ? qsTr("Items, with commas between") :
                                                                                                      row.kind
                                                                                                      === "date"
                                                                                                      ? "2026-11-16" :
                                                                                                        qsTr("Empty")
                            validator: row.kind === "number" && !row.modelData.list ? number : null
                            Accessible.name: row.key
                            // Quiet until pointed at or typed in, so the values read as the note's.
                            background: Rectangle {
                                radius: Theme.radiusSm
                                color: field.activeFocus ? Theme.surface : field.hovered
                                                           ? Theme.surfaceAlt : "transparent"
                                border.width: field.activeFocus ? 1 : 0
                                border.color: Theme.accent
                            }
                            onEditingFinished: {
                                suggestions.items = []
                                if (text !== row.value)
                                    row.write(text)
                            }
                            onTextEdited: suggestions.items = row.kind === "link" && typed !== ""
                                          ? Vault.frontMatterSuggestions("value", row.key, typed) :
                                            []
                            Keys.onPressed: event => {
                                if (suggestions.items.length === 0)
                                    return
                                if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) {
                                    const step = event.key === Qt.Key_Down ? 1 : -1
                                    suggestions.highlighted = Math.max(0, Math.min(
                                                                           suggestions.items.length
                                                                           - 1, suggestions.highlighted
                                                                           + step))
                                    event.accepted = true
                                } else if ((event.key === Qt.Key_Return || event.key
                                            === Qt.Key_Enter) && suggestions.highlighted >= 0) {
                                    suggestions.picked(suggestions.highlighted)
                                    event.accepted = true
                                } else if (event.key === Qt.Key_Escape) {
                                    suggestions.items = []
                                    event.accepted = true
                                }
                            }

                            // As numbers are written in the file, whatever the desktop's language.
                            DoubleValidator {
                                id: number
                                locale: "C"
                                notation: DoubleValidator.StandardNotation
                            }
                            // A link offers notes of the type it takes.
                            SuggestionPopup {
                                id: suggestions

                                wanted: field.activeFocus
                                // A note's type, when it has one the vault knows.
                                iconFor: item => {
                                    const look = item.type ? Vault.typeLooks[item.type.trim(
                                                                                 ).toLowerCase()]
                                                             ?? null : null
                                    return look ? {
                                                      "name": look.icon || "note",
                                                      "color": AppTheme.typeColor(look.color ?? "")
                                                  } : null
                                }
                                onPicked: index => {
                                    const name = items[index].text.replace(/^"?\[\[/, "").replace(
                                              /\]\]"?$/, "")
                                    const before = field.text.slice(0, field.text.lastIndexOf(",")
                                                                    + 1)
                                    field.text = before + (before !== "" ? " " : "") + name
                                    items = []
                                    row.write(field.text)
                                }
                            }
                        }
                    }
                }
            }

            // The type's empty properties, shown until hidden by this faint line, which then
            // names them and shows them again.
            AbstractButton {
                id: emptyLine

                objectName: "showEmptyProperties"
                visible: !root.readOnly && root.emptyCount > 0
                width: column.width
                height: emptyText.implicitHeight + Theme.space1
                hoverEnabled: true
                Accessible.name: emptyText.text
                onClicked: root.showEmpty = !root.showEmpty

                contentItem: Text {
                    id: emptyText

                    topPadding: Theme.space1
                    text: root.showEmpty ? qsTr("Hide empty") : qsTr("%n empty: %1", "",
                                                                     root.emptyCount).arg(
                                               root.rows.filter(row => !row.present).map(row
                                                                                         => row.key).join(
                                                   ", "))
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: emptyLine.hovered ? Theme.textMuted : Theme.textFaint
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.textXs
                }
                background: null
            }
            // A key of the note's own, which no type names.
            Row {
                visible: !root.readOnly && root.adding
                topPadding: Theme.space2
                spacing: Theme.space2

                Field {
                    id: newKey

                    objectName: "newPropertyKey"
                    width: Math.min(AppTheme.formLabelWidth, column.width / 3)
                    placeholderText: qsTr("New property")
                    onAccepted: newValue.forceActiveFocus()
                    Keys.onEscapePressed: root.adding = false
                }
                Field {
                    id: newValue

                    objectName: "newPropertyValue"
                    width: column.width - newKey.width - addProperty.width - 2 * parent.spacing
                    placeholderText: qsTr("Its value")
                    onAccepted: addProperty.clicked()
                    Keys.onEscapePressed: root.adding = false
                }
                StickerButton {
                    id: addProperty

                    objectName: "addProperty"
                    anchors.verticalCenter: parent.verticalCenter
                    enabled: Vault.writable && newKey.text.trim() !== "" && newValue.text.trim()
                             !== "" && !root.taken(newKey.text)
                    text: qsTr("Add")
                    onClicked: {
                        Vault.setNoteProperty(newKey.text.trim(), newValue.text)
                        newKey.text = ""
                        newValue.text = ""
                        root.adding = false
                    }
                }
            }
            Text {
                objectName: "propertyTaken"
                visible: root.adding && root.taken(newKey.text)
                text: qsTr("The note has %1 already; change it in its row above.").arg(
                          newKey.text.trim())
                textFormat: Text.PlainText
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textXs
            }
        }
    }
}
