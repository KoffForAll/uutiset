// uutiset — headlines from Finland and the world on the left, the story the
// feed tells about it on the right.

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win

    width: 1120
    height: 780
    minimumWidth: 800
    minimumHeight: 520
    visible: true
    title: "Uutiset maailmalta"
    color: "#0b0c0f"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    property bool sourcesVisible: false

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
    readonly property int totalAll: {
        var stamp = backend.stamp
        return backend.totalIn("all")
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

    function articleIndex(link) {
        if (!link)
            return -1
        var items = backend.articles
        for (var i = 0; i < items.length; ++i)
            if (items[i].link === link)
                return i
        return -1
    }

    // Selecting a headline marks it read, and a read headline drops out of the
    // list. `lastIndex` is what is left of the row that just left, so j and k
    // continue from where it stood instead of jumping back to the top.
    property int lastIndex: -1

    function choose(index) {
        var items = backend.articles
        if (index < 0 || index >= items.length)
            return
        lastIndex = index
        // The row is read as it is chosen, so with the read headlines shown it
        // moves down to its new place. The list stays put and the next unread
        // headline slides up into the spot instead of the view chasing it.
        holdList = true
        backend.select(items[index].link)
        Qt.callLater(function() { win.holdList = false })
        headlineList.positionViewAtIndex(Math.min(index, items.length - 1), ListView.Contain)
    }

    // j and k keep the selection inside the list, even while the row that was
    // just read is on its way out of it.
    function step(delta) {
        var items = backend.articles
        if (items.length === 0)
            return
        var index = articleIndex(backend.selectedLink)
        if (index >= 0) {
            index += delta
        } else if (lastIndex >= 0) {
            // delta > 0 is the row that took over the old one's place; the
            // other direction starts one above it.
            index = delta > 0 ? lastIndex + delta - 1 : lastIndex + delta
        } else {
            index = delta > 0 ? 0 : items.length - 1
        }
        index = Math.max(0, Math.min(items.length - 1, index))
        choose(index)
    }

    // Autoscroll: every ten seconds the next headline comes up on its own.
    // It only moves the selection — sliding through the list is a look at the
    // headings, so nothing is marked read and the inbox is left as it was.
    property bool autoAdvance: false
    // A story opened in the browser takes the focus away; the slide waits for
    // the reader to come back to this window.
    property bool awayReading: false
    readonly property bool autoRunning: win.autoAdvance && !win.typing
                                        && !(win.awayReading && !win.active)
                                        && !win.helpVisible && win.articleCount > 0

    function preview(index) {
        var items = backend.articles
        if (index < 0 || index >= items.length)
            return
        lastIndex = index
        backend.preview(items[index].link)
        headlineList.positionViewAtIndex(index, ListView.Contain)
    }

    // The tick: the row after the selected one. The headlines two places above
    // it leave the list, so the list runs ahead of the reader. At the last
    // headline there is nothing more to slide to, and autoscroll stops there.
    function advance() {
        var items = backend.articles
        if (items.length === 0)
            return
        var index = articleIndex(backend.selectedLink)
        if (index >= items.length - 1) {
            win.autoAdvance = false
            return
        }
        preview(index + 1)
        backend.pruneBehind(backend.selectedLink)
    }

    Timer {
        id: autoTimer
        interval: 10000
        repeat: true
        running: win.autoRunning
        onTriggered: win.advance()
    }

    // Switching it on shows a headline straight away — waiting ten seconds on
    // an empty pane would look like the switch did nothing. Switching it on at
    // the last headline starts again from the top.
    onAutoAdvanceChanged: {
        if (!autoAdvance)
            return
        if (articleIndex(backend.selectedLink) >= articleCount - 1)
            preview(0)
        else
            advance()
    }

    function toggleSources() {
        if (sourcesVisible) {
            closeSources()
            return
        }
        sourcesVisible = true
        sourceBar.focusName()
    }

    function closeSources() {
        sourceBar.close()
        sourcesVisible = false
        win.contentItem.forceActiveFocus()
    }

    function openCurrent() {
        if (backend.selectedLink !== "") {
            awayReading = true
            backend.openCurrent()
        }
    }

    onActiveChanged: if (active) awayReading = false

    function focusSearch() {
        searchField.forceActiveFocus()
        searchField.selectAll()
    }

    function leaveSearch() {
        searchField.text = ""
        backend.search = ""
        searchField.focus = false
        win.contentItem.forceActiveFocus()
    }

    function back() {
        if (win.helpVisible) {
            win.helpVisible = false
            return
        }
        if (win.sourcesVisible) {
            win.closeSources()
            return
        }
        if (searchField.activeFocus || searchField.text !== "" || backend.search !== "") {
            win.leaveSearch()
            return
        }
        backend.clearSelection()
    }

    // Keep the chosen headline in view when the feeds or the filter change.
    // Showing or hiding the read headlines is the one change that must not
    // move the list: they come back at the bottom, far from where the reader
    // is, and being thrown down there looks like the list broke.
    property bool holdList: false

    function syncList() {
        if (holdList)
            return
        var index = articleIndex(backend.selectedLink)
        if (index >= 0)
            headlineList.positionViewAtIndex(index, ListView.Contain)
    }

    function toggleRead() {
        holdList = true
        backend.showRead = !backend.showRead
        Qt.callLater(function() { win.holdList = false })
    }

    Connections {
        target: backend
        function onArticlesChanged() {
            Qt.callLater(win.syncList)
        }
    }

    // One key per job, all of them only while the search box is not taking
    // text — a headline reader should never eat the letters of a search.
    readonly property bool typing: searchField.activeFocus || sourceBar.typing

    Shortcut { sequence: "q"; enabled: !win.typing; context: Qt.ApplicationShortcut; onActivated: Qt.quit() }
    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Escape"; context: Qt.ApplicationShortcut; onActivated: win.back() }

    Shortcut {
        sequences: ["j", "Down"]
        enabled: !win.typing
        context: Qt.ApplicationShortcut
        onActivated: win.step(1)
    }
    Shortcut {
        sequences: ["k", "Up"]
        enabled: !win.typing
        context: Qt.ApplicationShortcut
        onActivated: win.step(-1)
    }
    Shortcut {
        sequences: ["PageDown"]
        enabled: !win.typing
        context: Qt.ApplicationShortcut
        onActivated: win.step(8)
    }
    Shortcut {
        sequences: ["PageUp"]
        enabled: !win.typing
        context: Qt.ApplicationShortcut
        onActivated: win.step(-8)
    }
    Shortcut {
        sequences: ["Return", "Enter"]
        enabled: !win.typing
        context: Qt.ApplicationShortcut
        onActivated: win.openCurrent()
    }
    Shortcut { sequence: "r"; enabled: !win.typing; context: Qt.ApplicationShortcut; onActivated: backend.refresh() }
    Shortcut { sequence: "/"; enabled: !win.typing; context: Qt.ApplicationShortcut; onActivated: win.focusSearch() }
    Shortcut { sequence: "l"; enabled: !win.typing; context: Qt.ApplicationShortcut; onActivated: translator.cycleLanguage() }
    Shortcut { sequence: "u"; enabled: !win.typing; context: Qt.ApplicationShortcut; onActivated: win.toggleRead() }
    Shortcut { sequence: "Space"; enabled: !win.typing; context: Qt.ApplicationShortcut; onActivated: win.autoAdvance = !win.autoAdvance }
    Shortcut { sequence: "s"; enabled: !win.typing; context: Qt.ApplicationShortcut; onActivated: win.toggleSources() }
    Shortcut { sequence: "1"; enabled: !win.typing; context: Qt.ApplicationShortcut; onActivated: backend.filter = "all" }
    Shortcut { sequence: "2"; enabled: !win.typing; context: Qt.ApplicationShortcut; onActivated: backend.filter = "local" }
    Shortcut { sequence: "3"; enabled: !win.typing; context: Qt.ApplicationShortcut; onActivated: backend.filter = "world" }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // ── Header ────────────────────────────────────────────────────
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 64

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 22
                    anchors.rightMargin: 20
                    spacing: 14

                    Column {
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 3

                        Text {
                            text: "Uutiset maailmalta"
                            color: "#f2f4f8"
                            font.pixelSize: 17
                            font.weight: Font.DemiBold
                        }

                        Text {
                            text: {
                                var status = backend.status
                                if (backend.lastUpdated !== "")
                                    status += " · " + qsTr("updated %1").arg(backend.lastUpdated)
                                return status
                            }
                            color: backend.loading ? theme.accent : "#767c85"
                            font.pixelSize: 11
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    // Autoscroll on: one headline every ten seconds, no click
                    // needed. Same switch as the `a` key.
                    Switch {
                        Layout.alignment: Qt.AlignVCenter
                        text: qsTr("Autoscroll 10 s")
                        font.pixelSize: 11
                        checked: win.autoAdvance
                        onToggled: win.autoAdvance = checked
                    }

                    TextField {
                        id: searchField
                        Layout.preferredWidth: 200
                        Layout.alignment: Qt.AlignVCenter
                        placeholderText: qsTr("Search headlines")
                        font.pixelSize: 12
                        selectByMouse: true
                        onTextChanged: backend.search = text
                    }

                    Button {
                        Layout.alignment: Qt.AlignVCenter
                        text: qsTr("Refresh")
                        enabled: !backend.loading
                        flat: true
                        onClicked: backend.refresh()
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: "#1a1e24"
            }

            // ── Filters and the sites that only have a front page ──────────
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 46

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 20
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

                    Text {
                        Layout.alignment: Qt.AlignVCenter
                        visible: linkRepeater.count > 0
                        text: qsTr("Links:")
                        color: "#5f656e"
                        font.pixelSize: 11
                    }

                    Repeater {
                        id: linkRepeater
                        model: win.linkSources

                        Rectangle {
                            Layout.alignment: Qt.AlignVCenter
                            implicitWidth: linkLabel.implicitWidth + 18
                            implicitHeight: 24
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
                                cursorShape: Qt.PointingHandCursor
                            }

                            TapHandler {
                                onTapped: backend.openUrl(modelData.link)
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: "#1a1e24"
            }

            // ── News sources: add and remove ──────────────────────────────
            SourceBar {
                id: sourceBar
                Layout.fillWidth: true
                visible: win.sourcesVisible
            }

            // ── Headlines and the story ───────────────────────────────────
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                Item {
                    Layout.preferredWidth: Math.max(300, Math.min(450, win.width * 0.42))
                    Layout.fillHeight: true

                    ListView {
                        id: headlineList
                        anchors.fill: parent
                        clip: true
                        model: backend.articles
                        boundsBehavior: Flickable.StopAtBounds
                        spacing: 0

                        ScrollBar.vertical: ScrollBar {
                            policy: headlineList.contentHeight > headlineList.height ? ScrollBar.AsNeeded
                                                                                   : ScrollBar.AlwaysOff
                        }

                        delegate: HeadlineRow {
                            width: headlineList.width
                            article: modelData
                            selected: backend.selectedLink === (modelData.link || "")
                            read: {
                                var stamp = backend.stamp
                                return backend.isRead(modelData.link)
                            }
                            onActivated: win.choose(index)
                        }
                    }

                    Column {
                        anchors.centerIn: parent
                        width: parent.width - 60
                        spacing: 6
                        visible: backend.articles.length === 0

                        Text {
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            text: {
                                if (backend.loading)
                                    return qsTr("Loading feeds…")
                                if (backend.search !== "")
                                    return qsTr("No headline matches “%1”").arg(backend.search)
                                if (win.totalAll === 0)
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
                            text: backend.search !== "" ? qsTr("Press Esc to clear the search.")
                                  : (win.totalAll > 0 && !backend.showRead)
                                    ? qsTr("Press u to show what you have read.")
                                    : qsTr("Press r to fetch the feeds.")
                            color: "#5f656e"
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                Rectangle {
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    color: "#1a1e24"
                }

                ArticlePane {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: "#1a1e24"
            }

            // ── Footer ────────────────────────────────────────────────────
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 40

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 20
                    spacing: 10

                    Text {
                        Layout.alignment: Qt.AlignVCenter
                        text: qsTr("j/k move") + "   ·   " + qsTr("Enter open") + "   ·   "
                              + qsTr("/ search") + "   ·   " + qsTr("u read") + "   ·   "
                              + qsTr("space auto") + "   ·   " + qsTr("s sources") + "   ·   "
                              + qsTr("r refresh") + "   ·   "
                              + qsTr("? keys")
                        color: "#5f656e"
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    Chip {
                        Layout.alignment: Qt.AlignVCenter
                        label: backend.showRead ? qsTr("Read shown") : qsTr("Unread only")
                        count: backend.showRead ? win.readAll : -1
                        current: backend.showRead
                        onActivated: win.toggleRead()
                    }

                    Chip {
                        Layout.alignment: Qt.AlignVCenter
                        label: translator.language.toUpperCase()
                        count: -1
                        onActivated: translator.cycleLanguage()
                    }
                }
            }
        }

        ShortcutOverlay {
            anchors.fill: parent
            visible: win.helpVisible
            onDismissed: win.helpVisible = false
        }
    }
}
