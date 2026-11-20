// The keys, for the one press it takes to learn them.

import QtQuick

Item {
    id: root

    signal dismissed()

    Rectangle {
        anchors.fill: parent
        color: "#0b0c0f"
        opacity: 0.82

        TapHandler {
            onTapped: root.dismissed()
        }
    }

    Rectangle {
        id: card
        anchors.centerIn: parent
        width: Math.min(430, root.width - 64)
        height: rows.implicitHeight + 52
        radius: Math.min(10, Math.max(4, theme.radius))
        color: "#14171c"
        border.width: 1
        border.color: "#282d35"

        Text {
            id: heading
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 26
            anchors.rightMargin: 26
            anchors.topMargin: 22
            text: qsTr("Keyboard")
            color: "#f2f4f8"
            font.pixelSize: 15
            font.weight: Font.DemiBold
        }

        Column {
            id: rows
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: heading.bottom
            anchors.leftMargin: 26
            anchors.rightMargin: 26
            anchors.topMargin: 14
            spacing: 9

            Repeater {
                model: [
                    { keys: "j  k", what: qsTr("Next and previous headline") },
                    { keys: "1 2 3", what: qsTr("All, Finland, World") },
                    { keys: "Enter", what: qsTr("Open the original story") },
                    { keys: "/", what: qsTr("Search the headlines") },
                    { keys: "r", what: qsTr("Refresh the feeds") },
                    { keys: "u", what: qsTr("Show or hide the read headlines") },
                    { keys: "Space", what: qsTr("Next headline every 10 seconds, on or off") },
                    { keys: "s", what: qsTr("Show or hide the news sources") },
                    { keys: "l", what: qsTr("Switch language") },
                    { keys: "Esc", what: qsTr("Clear the search, then the selection") },
                    { keys: "?", what: qsTr("Show or hide this list") },
                    { keys: "q", what: qsTr("Quit") }
                ]

                Item {
                    width: rows.width
                    height: 18

                    Text {
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        width: 64
                        text: modelData.keys
                        color: theme.accent
                        font.pixelSize: 11
                        font.family: "monospace"
                    }

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 74
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.what
                        color: "#c0c6cf"
                        font.pixelSize: 12
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
