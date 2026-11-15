// One filter button: "Kaikki 63" when there is something new to read.

import QtQuick

Rectangle {
    id: root

    property string label: ""
    property int count: -1
    property bool current: false
    signal activated()

    implicitWidth: row.implicitWidth + 22
    implicitHeight: 28

    radius: Math.min(6, Math.max(3, theme.radius))
    color: root.current ? theme.accent : (hover.hovered ? "#191c22" : "transparent")
    border.width: 1
    border.color: root.current ? theme.accent : (hover.hovered ? "#2e333c" : "#23272e")

    Behavior on color {
        ColorAnimation { duration: 120 }
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 6

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.label
            color: root.current ? theme.accentForeground : (hover.hovered ? "#e6e9ee" : "#b9bfc8")
            font.pixelSize: 12
            font.weight: root.current ? Font.DemiBold : Font.Normal
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: root.count >= 0
            text: root.count
            color: root.current ? theme.accentForeground : "#7f858f"
            opacity: root.current ? 0.7 : 1
            font.pixelSize: 11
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
