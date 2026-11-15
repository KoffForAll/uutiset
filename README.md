# Uutiset maailmalta

Finnish and world news headlines in one window, read without leaving it.

The left side is the feed: a headline, its publisher, its age. Pick one and the
right side shows what the RSS feed itself carries — the excerpt, the picture,
the timestamp. Press Enter when the excerpt is not enough and the full story
opens in your browser.

Built for Omarchy: one window, keyboard first, the theme accent and window
rounding come from Hyprland, and the interface exists in Finnish and English.

## Sources

Five Finnish feeds and eight world ones, merged into a single list. CNN and
Reuters sit at the end of the links row only: CNN froze its public feeds in
2023 and Reuters stopped publishing one, so those two open in the browser
instead of filling the list.

| Finland | Feed |
|---|---|
| Yle Uutiset | `yle.fi/rss/uutiset/tuoreimmat` |
| Ilta-Sanomat | `is.fi/rss/tuoreimmat.xml` |
| Iltalehti | `iltalehti.fi/rss/uutiset.xml` |
| Helsingin Sanomat | `hs.fi/rss/tuoreimmat.xml` |
| Kouvolan Sanomat | `kouvolansanomat.fi/rss/uutiset.xml` |

| World | Feed |
|---|---|
| BBC News | `feeds.bbci.co.uk/news/world/rss.xml` |
| The Guardian | `theguardian.com/world/rss` |
| Al Jazeera | `aljazeera.com/xml/rss/all.xml` |
| The New York Times | `rss.nytimes.com/…/World.xml` |
| The Wall Street Journal | `feeds.a.dj.com/rss/RSSWorldNews.xml` |
| CNN | link only |
| Reuters | link only |

The feed list lives in `src/backend.cpp` (`allSources()`); adding a source is
one row there. Each one carries up to 30 headlines.

## Keys

| Key | |
|---|---|
| `j` / `k` or `↓` / `↑` | next / previous headline (opening one marks it read) |
| `PageDown` / `PageUp` | eight at a time |
| `Enter` / `Space` | open the story on the publisher's site |
| `1` `2` `3` | all · Finland · world |
| `u` | show or hide the read headlines (they sort last) |
| `/` | search headlines (title, excerpt, publisher) |
| `Esc` | leave the search, then clear the selection |
| `r` | fetch the feeds again |
| `l` | language: auto (Omarchy), Finnish, English, auto… |
| `?` | the key list |
| `q` | quit |

## Offline

Every successful fetch is written to `cache.json`, so a closed laptop or a dead
wifi still has the morning's headlines. Selecting a headline marks it read and
it leaves the list; `read.json` remembers which links have been read, so they
stay gone after a restart. Press `u` to bring them back, dimmed and below the
unread ones. Both live in `~/.local/share/uutiset` (Qt's
`AppDataLocation`, i.e. `$XDG_DATA_HOME/uutiset`), along with any language
override.

`./build/uutiset --demo` runs on made-up headlines and touches neither file.

## Build

Qt 6, qmake, make:

```sh
./bin/build          # into build/
./bin/test           # parse and contract tests, 27 assertions
./build/uutiset
./build/uutiset --demo
```

The tests parse trimmed real feed samples from `tests/fixtures/`, so the XML
handling and date parsing are checked against Yle, BBC, Kouvolan Sanomat,
Ilta-Sanomat and Iltalehti output rather than a hand-written ideal.

## Install

```sh
./bin/install        # ./bin/build, then makepkg -fsi in pkgbuild/
```

That installs `uutiset` to `/usr/bin`, the entry to
`/usr/share/applications` and the icon to `/usr/share/icons/hicolor`, so it
appears in the launcher as **Uutiset maailmalta**.

## Licence

MIT. The application skeleton follows the Omarchy app templates from Omacut and
Monologue (MIT, David Heinemeier Hansson) — see `LICENSE`. Headlines and images
belong to the publishers; the app stores only what their public feeds publish
and always links to the original.
