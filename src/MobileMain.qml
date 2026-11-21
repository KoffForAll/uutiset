// uutiset on a phone: the same feeds and the same ten-second slide as the
// desktop window, but one full-width list instead of a list beside a reading
// pane. Tapping a headline opens the story in the browser.

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "mobilelogic.js" as Mobile

ApplicationWindow {
    id: win

    width: 420
    height: 900
    visible: true
    title: "Uutiset maailmalta"
    color: "#0b0c0f"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    // Counts and read markers are plain C++ calls, so every binding that uses
    // them also reads `stamp` — the counter the backend bumps whenever the
    // lists or the read history change.
    readonly property int unreadAll: {
        var stamp = backend.stamp
        return backend.unreadIn("all")
    }
    readonly property int unreadLocal: {
        var stamp = backend.stamp
        return backend.unreadIn("local")
    }
    readonly property int unreadWorld: {
        var stamp = backend.stamp
        return backend.unreadIn("world")
    }
    readonly property int readAll: {
        var stamp = backend.stamp
        return backend.readIn("all")
    }
    readonly property var linkSources: {
        var stamp = backend.stamp
        return backend.links
    }
    readonly property int articleCount: backend.articles.length

    // ── Autoscroll ───────────────────────────────────────────────────────
    // Every ten seconds the next headline comes up on its own. It only moves
    // the selection: sliding through the list is a look at the headings, so
    // nothing is marked read. Tapping a headline is what marks it read.
    property bool autoAdvance: false
    // The browser has taken the screen; the slide waits until the reader comes
    // back to the app.
    property bool awayReading: false
    readonly property bool typing: searchField.activeFocus
    readonly property bool autoRunning: win.autoAdvance && !win.typing
                                        && !(win.awayReading && !win.active)
                                        && win.articleCount > 0

    function previewIndex(index) {
        var items = backend.articles
        if (index < 0 || index >= items.length)
            return
        backend.preview(items[index].link)
        list.positionViewAtIndex(index, ListView.Contain)
    }

    // The tick: the row after the selected one. At the last headline there is
    // nothing more to slide to, and autoscroll stops there.
    function advance() {
        var next = Mobile.nextIndex(backend.articles, backend.selectedLink)
        if (next < 0) {
            win.autoAdvance = false
            return
        }
        previewIndex(next)
    }

    // Switching it on shows a headline straight away — waiting ten seconds on
    // an empty screen would look like the switch did nothing.
    onAutoAdvanceChanged: {
        if (!win.autoAdvance)
            return
        var start = Mobile.startIndex(backend.articles, backend.selectedLink)
        if (start >= 0)
            previewIndex(start)
    }

    Timer {
        interval: 10000
        repeat: true
        running: win.autoRunning
        onTriggered: win.advance()
    }

    // Tapping a headline opens the story on the publisher's site. The story
    // counts as read once it is opened, exactly like Enter on the desktop.
    function openArticle(link) {
        if (!link)
            return
        if (searchField.activeFocus)
            searchField.focus = false
        win.awayReading = true
        backend.preview(link)
        backend.openCurrent()
    }

    onActiveChanged: if (active) win.awayReading = false

    // Keep the chosen headline in view when the feeds or the filter change.
    function syncList() {
        var index = Mobile.indexOfLink(backend.articles, backend.selectedLink)
        if (index >= 0)
            list.positionViewAtIndex(index, ListView.Contain)
    }

    Connections {
        target: backend
        function onArticlesChanged() {
            Qt.callLater(win.syncList)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // ── Header ────────────────────────────────────────────────────────
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 62

            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2

                Text {
                    text: "Uutiset maailmalta"
                    color: "#f2f4f8"
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                }

                Text {
                    width: parent.width
                    text: {
                        var status = backend.status
                        if (backend.lastUpdated !== "")
                            status += " · " + qsTr("updated %1").arg(backend.lastUpdated)
                        return status
                    }
                    color: backend.loading ? theme.accent : "#767c85"
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }
            }

            Button {
                anchors.right: parent.right
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("+ Source")
                flat: true
                font.pixelSize: 12
                onClicked: addDialog.open()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: "#1a1e24"
        }

        // ── Search and refresh ────────────────────────────────────────────
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            Layout.topMargin: 10
            spacing: 6

            TextField {
                id: searchField
                Layout.fillWidth: true
                placeholderText: qsTr("Search headlines")
                font.pixelSize: 13
                selectByMouse: true
                onTextChanged: backend.search = text
                onAccepted: focus = false
            }

            Button {
                Layout.alignment: Qt.AlignVCenter
                text: searchField.text !== "" ? "✕" : qsTr("Refresh")
                enabled: searchField.text !== "" || !backend.loading
                flat: true
                font.pixelSize: 12
                onClicked: {
                    if (searchField.text !== "") {
                        searchField.text = ""
                        backend.search = ""
                    } else {
                        backend.refresh()
                    }
                }
            }
        }

        // ── Filters ───────────────────────────────────────────────────────
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            Layout.topMargin: 10
            spacing: 8

            Chip {
                label: qsTr("All")
                count: win.unreadAll
                current: backend.filter === "all"
                onActivated: backend.filter = "all"
            }
            Chip {
                label: qsTr("Finland")
                count: win.unreadLocal
                current: backend.filter === "local"
                onActivated: backend.filter = "local"
            }
            Chip {
                label: qsTr("World")
                count: win.unreadWorld
                current: backend.filter === "world"
                onActivated: backend.filter = "world"
            }

            Item {
                Layout.fillWidth: true
            }

            Chip {
                label: backend.showRead ? qsTr("Read shown") : qsTr("Unread only")
                count: backend.showRead ? win.readAll : -1
                current: backend.showRead
                onActivated: backend.showRead = !backend.showRead
            }
        }

        // ── Sites that only have a front page ─────────────────────────────
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: win.linkSources.length > 0 ? 40 : 0
            visible: win.linkSources.length > 0

            ListView {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                orientation: ListView.Horizontal
                spacing: 8
                clip: true
                model: win.linkSources

                delegate: Rectangle {
                    y: 6
                    width: linkLabel.implicitWidth + 20
                    height: 28
                    radius: Math.min(6, Math.max(3, theme.radius))
                    color: linkHover.hovered ? "#191c22" : "transparent"
                    border.width: 1
                    border.color: linkHover.hovered ? "#2e333c" : "#20242b"

                    Text {
                        id: linkLabel
                        anchors.centerIn: parent
                        text: modelData.name + " ↗"
                        color: linkHover.hovered ? "#d6dae1" : "#9aa0a9"
                        font.pixelSize: 11
                    }

                    HoverHandler {
                        id: linkHover
                    }

                    TapHandler {
                        onTapped: backend.openUrl(modelData.link)
                    }
                }
            }
        }

        // ── Autoscroll ────────────────────────────────────────────────────
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            spacing: 8

            Switch {
                Layout.alignment: Qt.AlignVCenter
                text: qsTr("Autoscroll 10 s")
                font.pixelSize: 11
                checked: win.autoAdvance
                onToggled: win.autoAdvance = checked
            }

            Item {
                Layout.fillWidth: true
            }

            Text {
                Layout.alignment: Qt.AlignVCenter
                visible: win.autoAdvance && win.typing
                text: qsTr("paused while typing")
                color: "#5f656e"
                font.pixelSize: 10
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: "#1a1e24"
        }

        // ── Headlines ─────────────────────────────────────────────────────
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: list
                anchors.fill: parent
                clip: true
                model: backend.articles
                boundsBehavior: Flickable.StopAtBounds
                spacing: 0

                ScrollBar.vertical: ScrollBar {
                    policy: list.contentHeight > list.height ? ScrollBar.AsNeeded
                                                             : ScrollBar.AlwaysOff
                }

                delegate: MobileRow {
                    width: list.width
                    article: modelData
                    selected: backend.selectedLink === (modelData.link || "")
                    read: {
                        var stamp = backend.stamp
                        return backend.isRead(modelData.link)
                    }
                    onActivated: win.openArticle(modelData.link)
                }
            }

            Column {
                anchors.centerIn: parent
                width: parent.width - 64
                spacing: 8
                visible: backend.articles.length === 0

                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: {
                        if (backend.loading)
                            return qsTr("Loading feeds…")
                        if (backend.search !== "")
                            return qsTr("No headline matches “%1”").arg(backend.search)
                        if (win.unreadAll + win.readAll === 0)
                            return qsTr("No headlines yet")
                        return qsTr("All caught up")
                    }
                    color: "#9aa0a9"
                    font.pixelSize: 13
                    wrapMode: Text.WordWrap
                }

                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    visible: !backend.loading
                    text: backend.search !== "" ? qsTr("Clear the search to see every headline.")
                          : (win.unreadAll + win.readAll > 0 && !backend.showRead)
                            ? qsTr("Tap “Read shown” to see what you have read.")
                            : qsTr("Tap Refresh to fetch the feeds.")
                    color: "#5f656e"
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }
            }
        }
    }

    // ── Add a source ──────────────────────────────────────────────────────
    // The same backend call as the desktop bar. A name and a feed, or a site
    // on its own, are enough; the feed is fetched right away.
    Dialog {
        id: addDialog
        parent: Overlay.overlay
        modal: true
        title: qsTr("Add source")
        width: Math.min(win.width - 32, 380)
        x: Math.round((parent.width - width) / 2)
        y: Math.round((parent.height - height) / 2)

        onClosed: problem.text = ""

        ColumnLayout {
            width: parent.width
            spacing: 8

            TextField {
                id: nameField
                Layout.fillWidth: true
                placeholderText: qsTr("Name")
                selectByMouse: true
            }

            TextField {
                id: feedField
                Layout.fillWidth: true
                placeholderText: qsTr("Feed address (https://…)")
                inputMethodHints: Qt.ImhUrlCharactersOnly
                selectByMouse: true
            }

            TextField {
                id: siteField
                Layout.fillWidth: true
                placeholderText: qsTr("Site address (optional)")
                inputMethodHints: Qt.ImhUrlCharactersOnly
                selectByMouse: true
            }

            Button {
                id: groupButton
                property string group: "local"
                Layout.alignment: Qt.AlignLeft
                text: group === "local" ? qsTr("Finland") : qsTr("World")
                flat: true
                onClicked: group = group === "local" ? "world" : "local"
            }

            Text {
                id: problem
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#e0785a"
                font.pixelSize: 12
            }

            RowLayout {
                Layout.fillWidth: true

                Item {
                    Layout.fillWidth: true
                }

                Button {
                    text: qsTr("Cancel")
                    flat: true
                    onClicked: addDialog.close()
                }

                Button {
                    text: qsTr("Add")
                    onClicked: {
                        var message = backend.addSource(nameField.text, feedField.text,
                                                        siteField.text, groupButton.group)
                        problem.text = message
                        if (message === "") {
                            nameField.text = ""
                            feedField.text = ""
                            siteField.text = ""
                            addDialog.close()
                        }
                    }
                }
            }
        }
    }
}
