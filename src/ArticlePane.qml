// The page beside the list: the selected headline's feed excerpt, the picture
// the feed attached, and a way through to the whole story.

import QtQuick
import QtQuick.Controls
import "format.js" as Format

Item {
    id: root

    property var article: backend.current

    readonly property string link: root.article && root.article.link ? root.article.link : ""
    readonly property string imageUrl: root.article && root.article.image ? root.article.image : ""
    readonly property string excerpt: root.article && root.article.summary ? root.article.summary : ""

    // A dead picture link should collapse the frame instead of leaving a hole.
    property bool imageFailed: false
    onLinkChanged: root.imageFailed = false

    Flickable {
        id: scroll
        anchors.fill: parent
        anchors.leftMargin: 32
        anchors.rightMargin: 28
        contentWidth: width
        contentHeight: column.height + 40
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        ScrollBar.vertical: ScrollBar {
            policy: scroll.contentHeight > scroll.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
        }


        Column {
            id: column
            // A reading measure, not the whole window: past ~70 characters a
            // line the eye loses its place on the way back.
            width: Math.min(scroll.width, 700)
            y: 26
            spacing: 14

            // Nothing chosen yet: say what the list is for.
            Column {
                width: parent.width
                visible: root.link === ""
                spacing: 8

                Text {
                    text: qsTr("Pick a headline")
                    color: "#e8ebf0"
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                }

                Text {
                    width: parent.width
                    text: qsTr("The story opens here as the feed wrote it. Press Enter to read the whole thing on the publisher's site.")
                    color: "#7f858f"
                    font.pixelSize: 13
                    lineHeight: 1.35
                    wrapMode: Text.WordWrap
                }
            }

            Column {
                width: parent.width
                visible: root.link !== ""
                spacing: 14

                Row {
                    spacing: 8

                    Text {
                        text: root.article ? root.article.badge : ""
                        color: theme.accent
                        font.pixelSize: 10
                        font.letterSpacing: 0.8
                        font.weight: Font.DemiBold
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    Text {
                        text: root.article ? root.article.source : ""
                        color: "#8d939c"
                        font.pixelSize: 11
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    Text {
                        text: "·"
                        color: "#4a4f57"
                        font.pixelSize: 11
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    RelativeTime {
                        published: root.article ? root.article.published : ""
                        strong: true
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }

                Text {
                    width: parent.width
                    text: root.article ? root.article.title : ""
                    color: "#f2f4f8"
                    font.pixelSize: 23
                    font.weight: Font.DemiBold
                    lineHeight: 1.22
                    wrapMode: Text.WordWrap
                }

                Rectangle {
                    width: parent.width
                    height: Math.round(width * 0.5)
                    visible: root.imageUrl !== "" && !root.imageFailed
                    radius: Math.min(8, theme.radius)
                    color: "#111419"
                    clip: true

                    Image {
                        anchors.fill: parent
                        source: root.imageUrl
                        sourceSize.width: 1200
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        cache: true
                        onStatusChanged: if (status === Image.Error) root.imageFailed = true
                    }
                }

                Text {
                    width: parent.width
                    visible: root.excerpt !== ""
                    text: root.excerpt
                    color: "#c0c6cf"
                    font.pixelSize: 14
                    lineHeight: 1.45
                    wrapMode: Text.WordWrap
                }

                Text {
                    width: parent.width
                    visible: root.excerpt === ""
                    text: qsTr("This feed carries no excerpt — the story is on the publisher's site.")
                    color: "#6f757e"
                    font.pixelSize: 13
                    font.italic: true
                    wrapMode: Text.WordWrap
                }

                Item {
                    width: parent.width
                    height: 6
                }

                Row {
                    spacing: 12

                    Rectangle {
                        id: openButton
                        width: openLabel.implicitWidth + 30
                        height: 34
                        radius: Math.min(6, Math.max(3, theme.radius))
                        color: openHover.hovered ? Qt.lighter(theme.accent, 1.15) : theme.accent

                        Behavior on color {
                            ColorAnimation { duration: 120 }
                        }

                        Text {
                            id: openLabel
                            anchors.centerIn: parent
                            text: qsTr("Open original")
                            color: theme.accentForeground
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                        }

                        HoverHandler {
                            id: openHover
                            cursorShape: Qt.PointingHandCursor
                        }

                        TapHandler {
                            onTapped: backend.openUrl(root.link)
                        }
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: Format.host(root.link)
                        color: "#6f757e"
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        width: Math.min(implicitWidth, column.width - openButton.width - 60)
                    }
                }

                Item {
                    width: parent.width
                    height: 10
                }
            }
        }
    }

    Connections {
        target: backend
        function onSelectionChanged() {
            scroll.contentY = 0
        }
    }
}
