.pragma library

// Relative age of a headline as numbers plus a unit, so the translated text
// stays in QML where qsTr() can pick the language's plural forms.
function ago(text) {
    if (!text)
        return { n: 0, unit: "" }
    var then = new Date(text)
    if (isNaN(then.getTime()))
        return { n: 0, unit: "" }

    var seconds = Math.round((Date.now() - then.getTime()) / 1000)
    if (seconds < 0)
        seconds = 0
    if (seconds < 60)
        return { n: 0, unit: "now" }
    if (seconds < 3600)
        return { n: Math.floor(seconds / 60), unit: "min" }
    if (seconds < 86400)
        return { n: Math.floor(seconds / 3600), unit: "h" }
    return { n: Math.floor(seconds / 86400), unit: "d" }
}

// The host an article opens on, for the reading pane's link line.
function host(url) {
    if (!url)
        return ""
    var match = String(url).match(/^https?:\/\/([^\/?#]+)/)
    return match ? match[1].replace(/^www\./, "") : ""
}
