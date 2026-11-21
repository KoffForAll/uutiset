// Tests for the feed parser, the offline cache, the theme reader, and the
// translator. Everything here runs without a network or a display.

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "theme.h"
#include "translator.h"

namespace {

QByteArray fixture(const QString &name) {
    QFile file(QStringLiteral(FIXTURE_DIR) + "/" + name);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

void writeFile(const QString &path, const QByteArray &body) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(body);
    file.close();
}

} // namespace

class UutisetTests : public QObject {
    Q_OBJECT

private slots:
    void feedParses_data();
    void feedParses();
    void bbcPhotoIsWidened();
    void brokenFeedReportsAnError();
    void datesParse_data();
    void datesParse();
    void markupIsStripped();
    void demoCounts();
    void demoNarrowsWithFilterAndSearch();
    void linkOnlySourcesStayLinkOnly();
    void selectionMarksReadAndPersists();
    void previewKeepsHeadlineUnread();
    void markReadAboveClearsOnlyWhatIsAbove();
    void pruningHidesHeadlinesTwoPlacesUp();
    void sourcesCanBeAddedAndRemoved();
    void headlinesOlderThanTwoDaysAreLeftOut();
    void readHeadlinesStayHiddenAndSortLast();
    void savedHeadlinesLoadFromCache();
    void themeFollowsAccent();
    void themeFallsBackWithoutOmarchy();
    void translatorUsesEnglishByDefault();
    void translatorLoadsFinnish();
    void translatorPluralsFollowTheLanguage();
    void languageOverrideCycles();
};

void UutisetTests::feedParses_data() {
    QTest::addColumn<QString>("file");
    QTest::addColumn<QString>("sourceId");
    QTest::newRow("yle") << "yle.xml" << "yle";
    QTest::newRow("bbc") << "bbc.xml" << "bbc";
    QTest::newRow("kouvolan-sanomat") << "ks.xml" << "ks";
    QTest::newRow("ilta-sanomat") << "is.xml" << "is";
    QTest::newRow("iltalehti") << "il.xml" << "il";
}

void UutisetTests::feedParses() {
    QFETCH(QString, file);
    QFETCH(QString, sourceId);

    const QByteArray body = fixture(file);
    QVERIFY2(!body.isEmpty(), qPrintable("fixture missing: " + file));

    QString error;
    const auto items = Backend::parseFeed(body, sourceId, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(items.size() >= 3);

    for (const auto &item : items) {
        QCOMPARE(item.sourceId, sourceId);
        QVERIFY(!item.title.isEmpty());
        QVERIFY(item.link.startsWith(QStringLiteral("http")));
        // Every sample feed dates its items; an unparsed date would sink the
        // headline to the bottom of the list.
        QVERIFY2(item.published.isValid(), qPrintable(item.title));
        // Excerpts arrive as HTML and must reach the reading pane as text.
        QVERIFY(!item.summary.contains(QLatin1Char('<')));
        QVERIFY(!item.title.contains(QLatin1String("&amp;")));
    }
}

void UutisetTests::bbcPhotoIsWidened() {
    const auto items = Backend::parseFeed(fixture("bbc.xml"), "bbc");
    QVERIFY(!items.isEmpty());

    bool sawImage = false;
    for (const auto &item : items) {
        if (item.image.isEmpty())
            continue;
        sawImage = true;
        QVERIFY(item.image.contains(QLatin1String("/800/")));
        QVERIFY(!item.image.contains(QLatin1String("/240/")));
    }
    QVERIFY(sawImage);
}

void UutisetTests::brokenFeedReportsAnError() {
    QString error;
    const auto items = Backend::parseFeed("this is not a feed", "yle", &error);
    QVERIFY(items.isEmpty());
    QVERIFY(!error.isEmpty());

    // A truncated document is also an error, not an empty-but-valid feed.
    error.clear();
    const auto truncated = Backend::parseFeed("<rss><channel><item><title>cut", "yle", &error);
    QVERIFY(!error.isEmpty());
    Q_UNUSED(truncated);
}

void UutisetTests::datesParse_data() {
    QTest::addColumn<QString>("raw");
    QTest::addColumn<QString>("utc"); // empty means "expect invalid"

    QTest::newRow("rfc2822 offset") << "Sun, 15 Nov 2026 05:42:00 +0200" << "2026-11-15T03:42:00Z";
    QTest::newRow("rfc2822 gmt") << "Sun, 15 Nov 2026 06:56:51 GMT" << "2026-11-15T06:56:51Z";
    QTest::newRow("iso zulu") << "2026-11-15T05:42:00Z" << "2026-11-15T05:42:00Z";
    QTest::newRow("iso offset") << "2026-11-15T05:42:00+02:00" << "2026-11-15T03:42:00Z";
    QTest::newRow("no date") << "" << "";
    QTest::newRow("nonsense") << "yesterday afternoon" << "";
}

void UutisetTests::datesParse() {
    QFETCH(QString, raw);
    QFETCH(QString, utc);

    const QDateTime parsed = Backend::parseDate(raw);
    if (utc.isEmpty()) {
        QVERIFY(!parsed.isValid());
        return;
    }
    QVERIFY2(parsed.isValid(), qPrintable(raw));
    QCOMPARE(parsed.toUTC().toString(Qt::ISODate), utc);
}

void UutisetTests::markupIsStripped() {
    QCOMPARE(Backend::plainText("<p>Hello <b>world</b> &amp; friends</p>"),
             QStringLiteral("Hello world & friends"));
    // Double-encoded entities appear when a feed escapes its own HTML.
    QCOMPARE(Backend::plainText("Tom &amp;amp; Jerry"), QStringLiteral("Tom & Jerry"));
    QCOMPARE(Backend::plainText("a&nbsp;b&hellip;"), QStringLiteral("a b…"));
    QCOMPARE(Backend::plainText("&#8220;quoted&#8221;"), QStringLiteral("“quoted”"));
    // Runs of whitespace collapse so the excerpt does not carry feed layout.
    QCOMPARE(Backend::plainText("  one\n\n  two  "), QStringLiteral("one two"));
    QCOMPARE(Backend::plainText(QString()), QString());
}

void UutisetTests::demoCounts() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Backend backend(dir.path());
    backend.loadDemo();

    QCOMPARE(backend.totalIn("all"), 12);
    QCOMPARE(backend.unreadIn("all"), 12);
    QCOMPARE(backend.totalIn("local"), 7);
    QCOMPARE(backend.totalIn("world"), 5);
    QCOMPARE(backend.articles().size(), 12);

    // Newest first, and every row carries what the list and the pane bind to.
    const auto first = backend.articles().first().toMap();
    // The demo's dates are moved to the present, so only their order is fixed.
    QVERIFY(QDateTime::fromString(first.value("published").toString(), Qt::ISODate)
            > QDateTime::currentDateTimeUtc().addDays(-1));
    QVERIFY(!first.value("source").toString().isEmpty());
    QVERIFY(!first.value("badge").toString().isEmpty());
    QVERIFY(first.contains(QStringLiteral("summary")));
}

void UutisetTests::demoNarrowsWithFilterAndSearch() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Backend backend(dir.path());
    backend.loadDemo();

    backend.setFilter("local");
    QCOMPARE(backend.articles().size(), 7);
    for (const auto &value : backend.articles())
        QCOMPARE(value.toMap().value("group").toString(), QStringLiteral("local"));

    backend.setFilter("all");
    backend.setSearch("kirjastot");
    QCOMPARE(backend.articles().size(), 1);
    QCOMPARE(backend.articles().first().toMap().value("sourceId").toString(), QStringLiteral("hs"));

    // The search also looks at the publisher, and clearing it restores the list.
    backend.setSearch("kouvolan sanomat");
    QCOMPARE(backend.articles().size(), 2);
    backend.setSearch(QString());
    QCOMPARE(backend.articles().size(), 12);

    // A filter change never loses the excerpts it is hiding.
    QVERIFY(backend.totalIn("world") == 5);
}

void UutisetTests::linkOnlySourcesStayLinkOnly() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Backend backend(dir.path());
    backend.loadDemo();

    QStringList ids;
    for (const auto &value : backend.links())
        ids.append(value.toMap().value("id").toString());
    ids.sort();
    QCOMPARE(ids, QStringList({"cnn", "reuters"}));

    backend.setFilter("local");
    QVERIFY(backend.links().isEmpty());

    backend.setFilter("world");
    QCOMPARE(backend.links().size(), 2);
    const auto cnn = backend.links().first().toMap();
    QVERIFY(cnn.value("link").toString().startsWith(QStringLiteral("http")));
    QVERIFY(!cnn.value("name").toString().isEmpty());
}

void UutisetTests::selectionMarksReadAndPersists() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString link;

    {
        Backend backend(dir.path());
        backend.loadDemo();
        QVERIFY(backend.selectedLink().isEmpty());
        QCOMPARE(backend.unreadIn("all"), 12);

        link = backend.articles().first().toMap().value("link").toString();
        const QString next = backend.articles().at(1).toMap().value("link").toString();
        QVERIFY(!backend.isRead(link));

        QSignalSpy selection(&backend, &Backend::selectionChanged);
        QSignalSpy articles(&backend, &Backend::articlesChanged);
        backend.select(link);
        QCOMPARE(selection.count(), 1);
        QCOMPARE(articles.count(), 1);
        QVERIFY(backend.isRead(link));
        QCOMPARE(backend.unreadIn("all"), 11);
        QCOMPARE(backend.readIn("all"), 1);
        // The headline leaves the list the moment it is read…
        QCOMPARE(backend.articles().size(), 11);
        QCOMPARE(backend.articles().first().toMap().value("link").toString(), next);
        // …while the reading pane keeps the excerpt it was handed.
        QCOMPARE(backend.current().value("link").toString(), link);
    }

    // Reading history outlives the process, so a second run starts where the
    // first one stopped.
    Backend again(dir.path());
    QVERIFY(again.isRead(link));
    // But the selection itself does not: nothing is marked read on startup.
    QVERIFY(again.selectedLink().isEmpty());
    QCOMPARE(again.articles().size(), 0);
}

void UutisetTests::previewKeepsHeadlineUnread() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Backend backend(dir.path());
    backend.loadDemo();

    const QString first = backend.articles().first().toMap().value("link").toString();
    const QString second = backend.articles().at(1).toMap().value("link").toString();

    QSignalSpy selection(&backend, &Backend::selectionChanged);
    QSignalSpy articles(&backend, &Backend::articlesChanged);
    backend.preview(first);
    // Autoscroll is a look, not a read: the pane follows, the inbox does not.
    QCOMPARE(selection.count(), 1);
    QCOMPARE(articles.count(), 0);
    QCOMPARE(backend.selectedLink(), first);
    QCOMPARE(backend.current().value("link").toString(), first);
    QVERIFY(!backend.isRead(first));
    QCOMPARE(backend.unreadIn("all"), 12);
    QCOMPARE(backend.articles().size(), 12);

    // The next tick follows the same rule, and previewing the same link twice
    // is not a change.
    backend.preview(second);
    QCOMPARE(backend.selectedLink(), second);
    QVERIFY(!backend.isRead(second));
    QSignalSpy again(&backend, &Backend::selectionChanged);
    backend.preview(second);
    QCOMPARE(again.count(), 0);

    // Selecting the previewed headline afterwards is what marks it read.
    backend.select(second);
    QVERIFY(backend.isRead(second));
    QCOMPARE(backend.unreadIn("all"), 11);
}

void UutisetTests::readHeadlinesStayHiddenAndSortLast() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Backend backend(dir.path());
    backend.loadDemo();
    QCOMPARE(backend.articles().size(), 12);
    QCOMPARE(backend.readIn("all"), 0);

    const QString link = backend.articles().first().toMap().value("link").toString();
    backend.select(link);
    QCOMPARE(backend.articles().size(), 11);

    // Showing the read ones brings it back at the bottom: unread always first.
    QSignalSpy articles(&backend, &Backend::articlesChanged);
    backend.setShowRead(true);
    QCOMPARE(articles.count(), 1);
    QCOMPARE(backend.articles().size(), 12);
    QCOMPARE(backend.articles().last().toMap().value("link").toString(), link);
    for (int i = 0; i < backend.articles().size() - 1; ++i)
        QVERIFY(!backend.isRead(backend.articles()[i].toMap().value("link").toString()));

    // And hiding them puts the list back where it was.
    backend.setShowRead(false);
    QCOMPARE(backend.articles().size(), 11);
}

void UutisetTests::savedHeadlinesLoadFromCache() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // Dates are relative to now: headlines older than two days are not kept.
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const auto when = [&now](int hours) { return now.addSecs(-hours * 3600).toString(Qt::ISODate); };
    writeFile(dir.path() + "/cache.json", QByteArray(QStringLiteral(R"({
        "updated": "%1",
        "sources": {
            "yle": [
                {"title": "Vanha otsikko", "summary": "Lyhennelmä.", "link": "https://yle.fi/a/1",
                 "published": "%2"},
                {"title": "Toinen otsikko", "summary": "", "link": "https://yle.fi/a/2",
                 "published": "%3"}
            ],
            "bbc": [
                {"title": "Cached world story", "summary": "An excerpt.", "link": "https://bbc.co.uk/1",
                 "published": "%4"}
            ]
        }
    })").arg(when(1), when(1), when(2), when(3)).toUtf8()));

    Backend backend(dir.path());
    QCOMPARE(backend.status(), QStringLiteral("Showing saved headlines"));
    QCOMPARE(backend.articles().size(), 3);
    QCOMPARE(backend.totalIn("local"), 2);
    QCOMPARE(backend.totalIn("world"), 1);
    QVERIFY(!backend.lastUpdated().isEmpty());
    // Sorted newest first across sources.
    QCOMPARE(backend.articles().first().toMap().value("title").toString(),
             QStringLiteral("Vanha otsikko"));

    // An unreadable cache leaves the app in its empty state instead of crashing.
    QTemporaryDir other;
    QVERIFY(other.isValid());
    Backend empty(other.path());
    QCOMPARE(empty.articles().size(), 0);
    QVERIFY(empty.status().isEmpty());
}

void UutisetTests::themeFollowsAccent() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeFile(dir.path() + "/theme/colors.toml", "accent = \"#d6a84b\"\nbackground = \"#090a0d\"\n");

    // No hyprctl path, so the corners keep Omarchy's sharp default and no
    // process is spawned during the test.
    Theme theme(dir.path(), nullptr, QStringLiteral(""));
    QCOMPARE(theme.accent(), QStringLiteral("#d6a84b"));
    QCOMPARE(theme.accentForeground(), QStringLiteral("black"));
    QCOMPARE(theme.radius(), 0);
}

void UutisetTests::themeFallsBackWithoutOmarchy() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Theme theme(dir.path(), nullptr, QStringLiteral(""));
    QCOMPARE(theme.accent(), QStringLiteral("#FFD60A"));
    // A dark accent needs white text on it.
    QCOMPARE(Theme::readAccent(dir.path() + "/missing.toml"), QStringLiteral("#FFD60A"));
    QCOMPARE(Theme::readAccent(QString()), QStringLiteral("#FFD60A"));
}

void UutisetTests::translatorUsesEnglishByDefault() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // No Omarchy language file: nothing is translated, so QML shows the source.
    Translator translator(dir.path() + "/language", QStringLiteral(":/i18n"),
                          dir.path() + "/override");
    QCOMPARE(translator.language(), QStringLiteral("en"));
    QCOMPARE(translator.overrideCode(), QStringLiteral("auto"));
    QCOMPARE(translator.translate(nullptr, "Finland"), QString());
    // English still contributes the plural forms of counted strings.
    QCOMPARE(translator.translate(nullptr, "%n feed updated", nullptr, 1),
             QStringLiteral("%n feed updated"));
    QCOMPARE(translator.translate(nullptr, "%n feed updated", nullptr, 4),
             QStringLiteral("%n feeds updated"));
}

void UutisetTests::translatorLoadsFinnish() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeFile(dir.path() + "/language", "fi\n");

    Translator translator(dir.path() + "/language", QStringLiteral(":/i18n"),
                          dir.path() + "/override");
    QCOMPARE(translator.language(), QStringLiteral("fi"));
    QCOMPARE(translator.translate(nullptr, "Finland"), QStringLiteral("Kotimaa"));
    QCOMPARE(translator.translate(nullptr, "Refresh"), QStringLiteral("Päivitä"));
    QCOMPARE(translator.translate(nullptr, "No such string"), QString());
}

void UutisetTests::translatorPluralsFollowTheLanguage() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeFile(dir.path() + "/language", "fi\n");

    Translator translator(dir.path() + "/language", QStringLiteral(":/i18n"),
                          dir.path() + "/override");
    // %n stays in the text: Qt substitutes it after translate() returns.
    QCOMPARE(translator.translate(nullptr, "%n feed updated", nullptr, 1),
             QStringLiteral("%n syöte päivitetty"));
    QCOMPARE(translator.translate(nullptr, "%n feed updated", nullptr, 5),
             QStringLiteral("%n syötettä päivitetty"));
    QCOMPARE(translator.translate(nullptr, "%n d", nullptr, 3), QStringLiteral("%n pv"));

    // Finnish is "one" for 1 and "other" for everything else.
    QCOMPARE(Translator::pluralCategory("fi", 1), QStringLiteral("one"));
    QCOMPARE(Translator::pluralCategory("fi", 2), QStringLiteral("other"));
    // A couple of the other rules, so a catalog can rely on them.
    QCOMPARE(Translator::pluralCategory("ru", 3), QStringLiteral("few"));
    QCOMPARE(Translator::pluralCategory("ja", 7), QStringLiteral("other"));
}

void UutisetTests::languageOverrideCycles() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeFile(dir.path() + "/language", "fi\n");

    const QString overrideFile = dir.path() + "/override";
    Translator translator(dir.path() + "/language", QStringLiteral(":/i18n"), overrideFile);
    QCOMPARE(translator.language(), QStringLiteral("fi"));
    QCOMPARE(translator.overrideCode(), QStringLiteral("auto"));

    // auto → fi → en → auto, with the pick stored beside the read markers.
    translator.cycleLanguage();
    QCOMPARE(translator.overrideCode(), QStringLiteral("fi"));
    QCOMPARE(Translator::readOverride(overrideFile), QStringLiteral("fi"));

    translator.cycleLanguage();
    QCOMPARE(translator.overrideCode(), QStringLiteral("en"));
    QCOMPARE(translator.language(), QStringLiteral("en"));
    QCOMPARE(translator.translate(nullptr, "Finland"), QString());

    translator.cycleLanguage();
    QCOMPARE(translator.overrideCode(), QStringLiteral("auto"));
    // "auto" hands the language back to the desktop, which says Finnish.
    QCOMPARE(translator.language(), QStringLiteral("fi"));
    QCOMPARE(translator.translate(nullptr, "Finland"), QStringLiteral("Kotimaa"));
}

QTEST_MAIN(UutisetTests)
#include "uutiset_tests.moc"

void UutisetTests::markReadAboveClearsOnlyWhatIsAbove() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Backend backend(dir.path());
    backend.loadDemo();

    QStringList links;
    for (const auto &value : backend.articles())
        links.append(value.toMap().value("link").toString());
    QVERIFY(links.size() > 3);

    // The first row has nothing above it.
    backend.markReadAbove(links.at(0));
    QCOMPARE(backend.readIn("all"), 0);

    backend.markReadAbove(links.at(2));
    QVERIFY(backend.isRead(links.at(0)));
    QVERIFY(backend.isRead(links.at(1)));
    QVERIFY(!backend.isRead(links.at(2)));
    QCOMPARE(backend.articles().first().toMap().value("link").toString(), links.at(2));
}

void UutisetTests::pruningHidesHeadlinesTwoPlacesUp() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Backend backend(dir.path());
    backend.loadDemo();

    QStringList links;
    for (const auto &value : backend.articles())
        links.append(value.toMap().value("link").toString());

    // One place above the shown headline stays for context: nothing to prune.
    QSignalSpy articles(&backend, &Backend::articlesChanged);
    backend.pruneBehind(links.at(1));
    QCOMPARE(articles.count(), 0);
    QCOMPARE(backend.articles().size(), 12);

    // Two places above is gone, and autoscroll having passed it marks it read.
    backend.pruneBehind(links.at(3));
    QCOMPARE(articles.count(), 1);
    QCOMPARE(backend.articles().size(), 10);
    QCOMPARE(backend.articles().first().toMap().value("link").toString(), links.at(2));
    QVERIFY(backend.isRead(links.at(0)));
    QVERIFY(backend.isRead(links.at(1)));
    QVERIFY(!backend.isRead(links.at(2)));
    QCOMPARE(backend.unreadIn("all"), 10);
    QCOMPARE(backend.readIn("all"), 2);

    // They stay out after a filter change and after a restart.
    backend.setFilter("all");
    QCOMPARE(backend.articles().size(), 10);
    Backend restarted(dir.path());
    restarted.loadDemo();
    QCOMPARE(restarted.articles().size(), 10);
    QVERIFY(restarted.isRead(links.at(0)));
}

void UutisetTests::sourcesCanBeAddedAndRemoved() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    {
        Backend backend(dir.path());
        backend.loadDemo();
        QCOMPARE(backend.sources().size(), 12);

        QVERIFY(!backend.addSource(QString(), "https://example.org/rss.xml", QString(), "local").isEmpty());
        QVERIFY(!backend.addSource("Testi", "ftp://example.org/rss.xml", QString(), "local").isEmpty());
        QVERIFY(!backend.addSource("Testi", "BBC", QString(), "world").isEmpty());
        QVERIFY(!backend.addSource("Testi", "https://feeds.bbci.co.uk/news/world/rss.xml", QString(), "world")
                     .isEmpty());
        QCOMPARE(backend.sources().size(), 12);

        // A site without a feed is only a link: it shows in the link row, and
        // with no feed there is nothing to fetch.
        QVERIFY(!backend.addSource("Plain site", QString(), QString(), "world").isEmpty());
        QVERIFY(!backend.addSource("Plain site", QString(), "not a url", "world").isEmpty());
        QCOMPARE(backend.sources().size(), 12);
        QVERIFY(backend.addSource("Plain site", QString(), "https://example.org/news", "world").isEmpty());
        QCOMPARE(backend.sources().size(), 13);
        bool inLinks = false;
        for (const auto &value : backend.links())
            inLinks = inLinks || value.toMap().value("name").toString() == QLatin1String("Plain site");
        QVERIFY(inLinks);
        QVERIFY(!backend.addSource("Toinen", QString(), "https://example.org/news", "world").isEmpty());
        backend.removeSource(backend.sources().last().toMap().value("id").toString());
        QCOMPARE(backend.sources().size(), 12);

        // Removing a built-in source takes its headlines with it.
        QCOMPARE(backend.totalIn("world"), 5);
        backend.removeSource(QStringLiteral("bbc"));
        QCOMPARE(backend.sources().size(), 11);
        QCOMPARE(backend.totalIn("world"), 4);
        for (const auto &value : backend.articles())
            QVERIFY(value.toMap().value("sourceId").toString() != QLatin1String("bbc"));
    }

    // The list outlives the app: the removal is in sources.json, and the
    // removed source does not come back from the cache.
    Backend again(dir.path());
    QCOMPARE(again.sources().size(), 11);
    for (const auto &value : again.sources())
        QVERIFY(value.toMap().value("id").toString() != QLatin1String("bbc"));
}

void UutisetTests::headlinesOlderThanTwoDaysAreLeftOut() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const auto entry = [](const QString &title, const QDateTime &when) {
        return QStringLiteral("{\"title\":\"%1\",\"link\":\"https://example.org/%1\",\"published\":\"%2\"}")
            .arg(title, when.isValid() ? when.toString(Qt::ISODate) : QString());
    };
    const QString cache = QStringLiteral("{\"updated\":\"%1\",\"sources\":{\"yle\":[%2,%3,%4]}}")
                              .arg(now.toString(Qt::ISODate),
                                   entry(QStringLiteral("fresh"), now.addSecs(-3600)),
                                   entry(QStringLiteral("old"), now.addDays(-3)),
                                   entry(QStringLiteral("undated"), QDateTime()));
    writeFile(dir.path() + "/cache.json", cache.toUtf8());

    Backend backend(dir.path());
    QCOMPARE(backend.articles().size(), 2);
    QCOMPARE(backend.totalIn("all"), 2);
    for (const auto &value : backend.articles())
        QVERIFY(value.toMap().value("title").toString() != QLatin1String("old"));

    // The demo keeps its headlines whatever day it is run.
    Backend demo(dir.path());
    demo.loadDemo();
    QCOMPARE(demo.articles().size(), 12);
}

