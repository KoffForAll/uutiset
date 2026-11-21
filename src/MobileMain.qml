// uutiset on a phone: the same feeds as the desktop window, as one full-width
// list. Tapping a headline opens the story in the browser. The top bar slides
// away while the list scrolls down and comes back as soon as it scrolls up.

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win

    // On a phone the window is the screen, so it follows rotation and display
    // scaling. The desktop preview keeps a phone-sized window.
    width: Qt.platform.os === "android" ? Screen.width : 420
    height: Qt.platform.os === "android" ? Screen.height : 900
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
    // The top bar slides away while the list scrolls down and comes back as
    // soon as it scrolls up or reaches the top.
    property bool barShown: true

    // Tapping a headline opens the story on the publisher's site. The story
    // counts as read once it is opened, exactly like Enter on the desktop.
    function openArticle(link) {
        if (!link)
            return
        backend.preview(link)
        backend.openCurrent()
    }

    // Headlines scrolled past are read and leave the list. The top visible
    // headline stays where it was, so the list does not jump.
    function markScrolledPast() {
        var visibleTop = list.contentY + (win.barShown ? topBar.height : 0)
        var row = list.indexAt(list.width / 2, visibleTop + 1)
        if (row <= 0)
            return
        var link = backend.articles[row].link
        backend.markReadAbove(link)
        Qt.callLater(function () {
            var items = backend.articles
            for (var i = 0; i < items.length; ++i) {
                if (items[i].link === link) {
                    list.positionViewAtIndex(i, ListView.Beginning)
                    if (win.barShown)
                        list.contentY -= topBar.height
                    return
                }
            }
        })
    }

    ListView {
        id: list

        property real lastY: 0

        anchors.fill: parent
        clip: true
        model: backend.articles
        boundsBehavior: Flickable.StopAtBounds
        spacing: 0

        // Keeps the first headline below the top bar.
        header: Item {
            width: list.width
            height: topBar.height
        }

        // Only a finger moving the list counts; feeds arriving also shift
        // contentY, and that must not hide the bar.
        onMovementEnded: win.markScrolledPast()

        onContentYChanged: {
            var dy = contentY - lastY
            lastY = contentY
            if (!dragging && !flicking)
                return
            if (atYBeginning)
                win.barShown = true
            else if (dy > 6)
                win.barShown = false
            else if (dy < -6)
                win.barShown = true
        }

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
        anchors.centerIn: list
        width: list.width - 64
        spacing: 8
        visible: backend.articles.length === 0

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: {
                if (backend.loading)
                    return qsTr("Loading feeds…")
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
            text: (win.unreadAll + win.readAll > 0 && !backend.showRead)
                  ? qsTr("Tap “Read shown” to see what you have read.")
                  : qsTr("Tap Refresh to fetch the feeds.")
            color: "#5f656e"
            font.pixelSize: 11
            wrapMode: Text.WordWrap
        }
    }

    // ── Top bar ───────────────────────────────────────────────────────────
    Rectangle {
        id: topBar

        z: 2
        anchors.left: parent.left
        anchors.right: parent.right
        height: bar.implicitHeight + 24
        y: win.barShown ? 0 : -height
        color: "#0b0c0f"

        Behavior on y {
            NumberAnimation {
                duration: 180
                easing.type: Easing.OutCubic
            }
        }

        Column {
            id: bar

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            anchors.topMargin: 12
            spacing: 10

            RowLayout {
                width: parent.width
                spacing: 8

                Column {
                    Layout.fillWidth: true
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
                    text: qsTr("Sources")
                    flat: true
                    font.pixelSize: 12
                    onClicked: sourcesDialog.open()
                }

                Button {
                    text: qsTr("Refresh")
                    flat: true
                    font.pixelSize: 12
                    enabled: !backend.loading
                    onClicked: backend.refresh()
                }
            }

            Flow {
                width: parent.width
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
                Chip {
                    label: backend.showRead ? qsTr("Read shown") : qsTr("Unread only")
                    count: backend.showRead ? win.readAll : -1
                    current: backend.showRead
                    onActivated: backend.showRead = !backend.showRead
                }
            }

            // Sites that only have a front page open in the browser.
            Flow {
                width: parent.width
                spacing: 8
                visible: win.linkSources.length > 0

                Repeater {
                    model: win.linkSources

                    delegate: Rectangle {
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
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: "#1a1e24"
        }
    }

    // ── Sources: list with remove buttons, and adding ─────────────────────
    Dialog {
        id: sourcesDialog

        parent: Overlay.overlay
        modal: true
        title: qsTr("Sources")
        width: Math.min(win.width - 32, 380)
        height: Math.min(win.height - 160, 520)
        x: Math.round((parent.width - width) / 2)
        y: Math.round((parent.height - height) / 2)
        standardButtons: Dialog.Close

        contentItem: ListView {
            clip: true
            spacing: 4
            model: backend.sources

            header: Button {
                text: qsTr("Add source")
                flat: true
                onClicked: addDialog.open()
            }

            delegate: RowLayout {
                width: ListView.view.width
                spacing: 8

                Text {
                    Layout.fillWidth: true
                    text: modelData.name
                    color: "#e8ebf0"
                    font.pixelSize: 14
                    elide: Text.ElideRight
                }

                Button {
                    text: qsTr("Remove")
                    flat: true
                    onClicked: backend.removeSource(modelData.id)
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
