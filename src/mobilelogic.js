.pragma library

// The bit of list arithmetic the phone's autoscroll needs. Kept out of the
// QML so it can be tested without a backend: the mobile UI only ever asks
// "where is this headline" and "which one comes next".

function indexOfLink(items, link) {
    if (!link || !items)
        return -1
    for (var i = 0; i < items.length; ++i) {
        var item = items[i]
        if (item && item.link === link)
            return i
    }
    return -1
}

// The headline the ten-second tick moves to. -1 at the end of the list, which
// is where the slide stops instead of jumping back to the top.
function nextIndex(items, link) {
    if (!items || items.length === 0)
        return -1
    var index = indexOfLink(items, link)
    if (index < 0)
        return 0
    if (index >= items.length - 1)
        return -1
    return index + 1
}

// Switching autoscroll on shows a headline straight away. From the last one,
// or with nothing selected, it starts again at the top.
function startIndex(items, link) {
    if (!items || items.length === 0)
        return -1
    var index = indexOfLink(items, link)
    if (index < 0 || index >= items.length - 1)
        return 0
    return index + 1
}
