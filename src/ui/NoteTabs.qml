pragma ComponentBehavior: Bound
import Jot.Ui
import QtQuick
import QtQuick.Controls

/// The notes open in tabs, over the note, while there is more than one.
Rectangle {
    id: root

    implicitHeight: Theme.listRowHeight + 2 * Theme.space2
    color: Theme.bg

    Rectangle {
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        height: 1
        color: Theme.hairline
    }

    ListView {
        id: list

        objectName: "tabList"
        anchors {
            fill: parent
            leftMargin: Theme.space3
            rightMargin: Theme.space3
            topMargin: Theme.space2
            bottomMargin: Theme.space2
        }
        orientation: ListView.Horizontal
        spacing: Theme.space1
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: Vault.tabs
        currentIndex: Vault.tabIndex
        highlightFollowsCurrentItem: false
        onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)

        delegate: Item {
            id: tab

            required property string modelData
            required property int index

            readonly property bool shown: index === Vault.tabIndex
            /// Its notebook's emoji, or the nearest one above it, as a favicon; empty for none.
            readonly property string emoji: {
                let folder = modelData.includes("/") ? modelData.slice(0, modelData.lastIndexOf(
                                                                           "/")) : ""
                while (folder !== "") {
                    const own = Vault.notebookEmoji[folder] ?? ""
                    if (own !== "")
                        return own
                    folder = folder.includes("/") ? folder.slice(0, folder.lastIndexOf("/")) : ""
                }
                return ""
            }

            objectName: "tab"
            width: Math.min(220, Math.max(120, (list.width - (Vault.tabs.length - 1) * list.spacing)
                                          / Vault.tabs.length))
            height: list.height
            Accessible.role: Accessible.PageTab
            Accessible.name: label.text

            Rectangle {
                anchors.fill: parent
                radius: Theme.radiusMd
                color: tab.shown ? Theme.tint(Theme.accent, 0.18) : tabHover.hovered
                                   ? Theme.surfaceAlt : "transparent"
            }
            Text {
                id: icon

                objectName: "tabEmoji"
                anchors {
                    left: parent.left
                    leftMargin: Theme.space3
                    verticalCenter: parent.verticalCenter
                }
                visible: tab.emoji !== ""
                width: visible ? implicitWidth : 0
                text: tab.emoji
                font.pixelSize: Theme.textSm
            }
            Text {
                id: label

                anchors {
                    left: icon.right
                    leftMargin: icon.visible ? Theme.space2 : 0
                    right: close.left
                    rightMargin: Theme.space1
                    verticalCenter: parent.verticalCenter
                }
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: Vault.titleOf(tab.modelData)
                color: tab.shown ? Theme.text : Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.textSm
                font.weight: tab.shown ? Theme.weightBold : Theme.weightStrong
            }
            AbstractButton {
                id: close

                objectName: "closeTab"
                anchors {
                    right: parent.right
                    rightMargin: Theme.space1
                    verticalCenter: parent.verticalCenter
                }
                implicitWidth: 20
                implicitHeight: 20
                // Shown on the tab shown, or under the pointer, as other editors do.
                opacity: tab.shown || tabHover.hovered || hovered ? 1 : 0
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("Close %1").arg(label.text)
                onClicked: Vault.closeTab(tab.index)

                background: Rectangle {
                    radius: Theme.radiusSm
                    color: close.hovered ? Theme.surfaceAlt : "transparent"
                }
                contentItem: Glyph {
                    name: "close"
                    color: Theme.textMuted
                    stroke: Theme.fineGlyphStroke
                }
            }
            HoverHandler {
                id: tabHover
            }
            TapHandler {
                onTapped: Vault.selectTab(tab.index)
            }
            TapHandler {
                acceptedButtons: Qt.MiddleButton
                onTapped: Vault.closeTab(tab.index)
            }
            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: eventPoint => {
                    tabMenu.index = tab.index
                    tabMenu.popup(tab, eventPoint.position.x, eventPoint.position.y)
                }
            }
        }
    }

    // A right click on a tab closes it, the others, or those after it.
    MenuCard {
        id: tabMenu

        property int index: -1

        objectName: "tabMenu"

        MenuEntry {
            objectName: "tabMenuClose"
            text: qsTr("Close")
            onTriggered: Vault.closeTab(tabMenu.index)
        }
        MenuEntry {
            objectName: "tabMenuCloseOthers"
            text: qsTr("Close others")
            enabled: Vault.tabs.length > 1
            onTriggered: Vault.closeOtherTabs(tabMenu.index)
        }
        MenuEntry {
            objectName: "tabMenuCloseRight"
            text: qsTr("Close all to the right")
            enabled: tabMenu.index + 1 < Vault.tabs.length
            onTriggered: Vault.closeTabsAfter(tabMenu.index)
        }
    }
}
