// How old a headline is, in the reader's language: "12 min", "3 h", "2 d".
//
// The number and the unit come from format.js, the words stay here so qsTr()
// can pick the language's plural form.

import QtQuick
import "format.js" as Format

Item {
    id: root

    property string published: ""
    property bool strong: false

    // Read in a binding so a language switch re-evaluates the text.
    readonly property string language: translator.language

    property var age: Format.ago(root.published)

    implicitWidth: label.implicitWidth
    implicitHeight: label.implicitHeight

    onPublishedChanged: root.age = Format.ago(root.published)

    Text {
        id: label
        anchors.fill: parent

        text: {
            // Touching the language keeps a translated plural form live.
            var language = root.language
            var age = root.age
            if (!age || !age.unit)
                return ""
            if (age.unit === "now")
                return qsTr("now")
            if (age.unit === "min")
                return qsTr("%n min", "", age.n)
            if (age.unit === "h")
                return qsTr("%n h", "", age.n)
            return qsTr("%n d", "", age.n)
        }

        color: root.strong ? "#c7ccd4" : "#7f858f"
        font.pixelSize: 11
        horizontalAlignment: Text.AlignRight
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    // Headlines age while the window stays open, so the minute counts tick.
    Timer {
        interval: 60000
        repeat: true
        running: root.visible && root.published !== ""
        onTriggered: root.age = Format.ago(root.published)
    }
}
