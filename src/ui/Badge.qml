import Jot.Ui
import QtQuick

/// A mark on a button's top-right corner that something is waiting: a dot, or how many. It sits
/// a fifth past the corner, ringed in the background color so it stands off the button.
Rectangle {
    id: root

    /// How many; a dot when none is given. Over 99 reads 99+.
    property int count: 0
    readonly property bool dot: count <= 0
    readonly property int ring: Theme.space1
    /// How far the button's face has sunk as it is pressed, so the badge goes down with it.
    property real sink: 0

    width: dot ? Theme.badgeSize : Math.max(height, number.implicitWidth + 2 * Theme.space2)
    height: dot ? Theme.badgeSize : Theme.textXs + 2 * ring + Theme.space2
    x: parent ? parent.width - width + Math.round(height / 5) : 0
    y: -Math.round(height / 5) + sink
    radius: height / 2
    color: Theme.accent
    border.width: ring
    border.color: Theme.bg
    Accessible.ignored: true

    // Centered by its ink: a figure such as 1 sits to one side of its advance.
    TextMetrics {
        id: ink

        font: number.font
        text: number.text
    }
    Text {
        id: number

        anchors.centerIn: parent
        anchors.horizontalCenterOffset: Math.floor(width / 2 - ink.tightBoundingRect.x
                                                   - ink.tightBoundingRect.width / 2)
        visible: !root.dot
        text: root.count > 99 ? qsTr("99+") : String(root.count)
        color: Theme.accentText
        font.family: Theme.fontFamily
        font.pixelSize: Theme.textXs
        font.weight: Theme.weightHeavy
        font.features: {
            "tnum": 1
        }
    }
}
