// One headline in the list: source badge, age, title, and the feed's own
// one-line summary underneath.

import QtQuick

Item {
    id: root

    property var article
    property bool selected: false
    property bool read: false
    signal activated()

    implicitHeight: body.implicitHeight + 20

    Rectangle {
        anchors.fill: parent
        color: root.selected ? "#181b21" : (hover.hovered ? "#101318" : "transparent")

        Behavior on color {
            ColorAnimation { duration: 100 }
        }
    }

    // A quiet accent edge marks the article the pane is showing.
    Rectangle {
        width: 2
        height: parent.height
        color: theme.accent
        visible: root.selected
    }

    Column {
        id: body
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 15
        anchors.rightMargin: 14
        anchors.verticalCenter: parent.verticalCenter
        spacing: 4

        Item {
            width: parent.width
            height: 14

            Text {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: root.article ? root.article.badge : ""
                color: root.read ? "#6b7079" : theme.accent
                font.pixelSize: 10
                font.letterSpacing: 0.8
                font.weight: Font.DemiBold
            }

            RelativeTime {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                published: root.article ? root.article.published : ""
            }
        }

        Text {
            width: parent.width
            text: root.article ? root.article.title : ""
            color: root.read ? "#7e848d" : "#e8ebf0"
            font.pixelSize: 13
            font.weight: root.selected ? Font.Medium : Font.Normal
            lineHeight: 1.15
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            visible: text !== ""
            text: root.article ? root.article.summary : ""
            color: "#767c85"
            font.pixelSize: 11
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
        }
    }

    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        onTapped: root.activated()
    }
}
