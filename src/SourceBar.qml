// The news sources in use, each with a mark to remove it, and a line to add a
// feed. Opened with `s`, closed with Esc.

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root

    property bool typing: nameField.activeFocus || feedField.activeFocus || siteField.activeFocus
    property string group: "local"

    function focusName() {
        nameField.forceActiveFocus()
    }

    function close() {
        nameField.focus = false
        feedField.focus = false
        siteField.focus = false
        nameField.text = ""
        feedField.text = ""
        siteField.text = ""
        problem.text = ""
    }

    color: "#0f1115"
    implicitHeight: content.implicitHeight + 28

    ColumnLayout {
        id: content
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 20
        anchors.rightMargin: 20
        anchors.topMargin: 14
        spacing: 10

        Flow {
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: backend.sources

                Rectangle {
                    width: sourceLabel.implicitWidth + removeMark.implicitWidth + 24
                    height: 24
                    radius: Math.min(6, Math.max(3, theme.radius))
                    color: sourceHover.hovered ? "#191c22" : "transparent"
                    border.width: 1
                    border.color: sourceHover.hovered ? "#2e333c" : "#20242b"

                    Text {
                        id: sourceLabel
                        anchors.left: parent.left
                        anchors.leftMargin: 9
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.name
                        color: sourceHover.hovered ? "#d6dae1" : "#9aa0a9"
                        font.pixelSize: 11
                    }

                    Text {
                        id: removeMark
                        anchors.right: parent.right
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        text: "×"
                        color: sourceHover.hovered ? "#e0826f" : "#5f656e"
                        font.pixelSize: 13
                    }

                    HoverHandler {
                        id: sourceHover
                        cursorShape: Qt.PointingHandCursor
                    }

                    TapHandler {
                        onTapped: backend.removeSource(modelData.id)
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            TextField {
                id: nameField
                Layout.preferredWidth: 180
                placeholderText: qsTr("Source name")
                font.pixelSize: 12
                selectByMouse: true
                onAccepted: addButton.clicked()
            }

            TextField {
                id: feedField
                Layout.fillWidth: true
                placeholderText: qsTr("RSS feed address, https://…")
                font.pixelSize: 12
                selectByMouse: true
                onAccepted: addButton.clicked()
            }

            TextField {
                id: siteField
                Layout.preferredWidth: 220
                placeholderText: qsTr("Site, if there is no feed")
                font.pixelSize: 12
                selectByMouse: true
                onAccepted: addButton.clicked()
            }

            Chip {
                label: root.group === "local" ? qsTr("Finland") : qsTr("World")
                onActivated: root.group = root.group === "local" ? "world" : "local"
            }

            Button {
                id: addButton
                text: qsTr("Add source")
                flat: true
                onClicked: {
                    var message = backend.addSource(nameField.text, feedField.text, siteField.text, root.group)
                    problem.text = message
                    if (message === "") {
                        nameField.text = ""
                        feedField.text = ""
                        siteField.text = ""
                        nameField.forceActiveFocus()
                    }
                }
            }
        }

        Text {
            id: problem
            Layout.fillWidth: true
            visible: text !== ""
            color: "#e0826f"
            font.pixelSize: 11
            wrapMode: Text.WordWrap
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("Give a feed address, or only a site for a source that has no feed. Click a source to remove it. Esc closes.")
            color: "#5f656e"
            font.pixelSize: 10
        }
    }
}
