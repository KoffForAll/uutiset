// One headline on a phone: badge, publisher and age on top, the title, the
// feed's own excerpt, and the picture the feed attached — all in one
// full-width row, because a phone has no room for a separate article pane.

import QtQuick

Item {
    id: root

    property var article
    property bool selected: false
    property bool read: false
    signal activated()

    readonly property string imageUrl: article && article.image ? article.image : ""
    readonly property bool hasImage: imageUrl !== "" && thumb.status !== Image.Error

    implicitHeight: body.implicitHeight + 24

    Rectangle {
        anchors.fill: parent
        color: root.selected ? "#181b21" : (hover.hovered ? "#101318" : "transparent")

        Behavior on color {
            ColorAnimation { duration: 100 }
        }
    }

    // A quiet accent edge marks the headline autoscroll is showing.
    Rectangle {
        width: 3
        height: parent.height
        color: theme.accent
        visible: root.selected
    }

    Item {
        id: body
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        implicitHeight: line.implicitHeight

        Row {
            id: line
            width: parent.width
            spacing: 12

            Column {
                width: parent.width - (thumbFrame.visible ? thumbFrame.width + line.spacing : 0)
                spacing: 5

                Row {
                    width: parent.width
                    spacing: 7

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: root.article ? root.article.badge : ""
                        color: root.read ? "#6b7079" : theme.accent
                        font.pixelSize: 10
                        font.letterSpacing: 0.8
                        font.weight: Font.DemiBold
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, parent.width - 84)
                        visible: text !== ""
                        text: root.article ? root.article.source : ""
                        color: "#5f656e"
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }

                    Item {
                        width: 1
                        height: 1
                    }

                    RelativeTime {
                        anchors.verticalCenter: parent.verticalCenter
                        published: root.article ? root.article.published : ""
                    }
                }

                Text {
                    width: parent.width
                    text: root.article ? root.article.title : ""
                    color: root.read ? "#7e848d" : "#e8ebf0"
                    font.pixelSize: 14
                    font.weight: root.selected ? Font.Medium : Font.Normal
                    lineHeight: 1.15
                    wrapMode: Text.WordWrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                }

                Text {
                    width: parent.width
                    visible: text !== ""
                    text: root.article ? root.article.summary : ""
                    color: "#767c85"
                    font.pixelSize: 11
                    lineHeight: 1.2
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
            }

            Rectangle {
                id: thumbFrame
                visible: root.hasImage
                width: visible ? 84 : 0
                height: 64
                radius: Math.min(6, Math.max(3, theme.radius))
                clip: true
                color: "#14171c"

                Image {
                    id: thumb
                    anchors.fill: parent
                    source: root.imageUrl
                    asynchronous: true
                    cache: true
                    fillMode: Image.PreserveAspectCrop
                    sourceSize.width: 168
                    sourceSize.height: 128
                }
            }
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: "#15181e"
    }

    HoverHandler {
        id: hover
    }

    TapHandler {
        onTapped: root.activated()
    }
}
