// The phone's autoscroll arithmetic, tested on its own. The backend side of
// "sliding past a headline must not mark it read" is covered in
// tests/uutiset_tests.cpp (previewKeepsHeadlineUnread), because the C++ backend
// is not available to the QML test runner.

import QtQuick
import QtTest
import "../src/mobilelogic.js" as Mobile

TestCase {
    name: "MobileLogic"

    readonly property var items: [
        { link: "http://a.example/1" },
        { link: "http://b.example/2" },
        { link: "http://c.example/3" }
    ]

    function test_index_of_link_finds_row() {
        compare(Mobile.indexOfLink(items, "http://a.example/1"), 0)
        compare(Mobile.indexOfLink(items, "http://c.example/3"), 2)
    }

    function test_index_of_link_missing_row() {
        compare(Mobile.indexOfLink(items, "http://nope.example/"), -1)
    }

    function test_index_of_link_without_selection() {
        compare(Mobile.indexOfLink(items, ""), -1)
        compare(Mobile.indexOfLink(items, undefined), -1)
    }

    function test_next_index_steps_one_down() {
        compare(Mobile.nextIndex(items, "http://a.example/1"), 1)
        compare(Mobile.nextIndex(items, "http://b.example/2"), 2)
    }

    // The slide stops at the last headline instead of jumping back to the top.
    function test_next_index_stops_at_last_row() {
        compare(Mobile.nextIndex(items, "http://c.example/3"), -1)
    }

    function test_next_index_starts_at_top_without_selection() {
        compare(Mobile.nextIndex(items, ""), 0)
        compare(Mobile.nextIndex(items, "http://gone.example/"), 0)
    }

    function test_next_index_on_empty_list() {
        compare(Mobile.nextIndex([], ""), -1)
        compare(Mobile.nextIndex([], "http://a.example/1"), -1)
        compare(Mobile.nextIndex(undefined, ""), -1)
    }

    // Switching autoscroll on shows the next headline immediately.
    function test_start_index_shows_next_row() {
        compare(Mobile.startIndex(items, "http://a.example/1"), 1)
    }

    function test_start_index_restarts_from_top() {
        compare(Mobile.startIndex(items, ""), 0)
        compare(Mobile.startIndex(items, "http://c.example/3"), 0)
    }

    function test_start_index_on_empty_list() {
        compare(Mobile.startIndex([], ""), -1)
    }
}
