// uutiset — reads Finnish and world news feeds, keeps a copy offline, and
// remembers what the reader has seen.

#include "backend.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QXmlStreamReader>

#include <algorithm>
#include <utility>

namespace {

// Each source either carries a working RSS feed or, where the site has stopped
// publishing one, only a link that opens in the browser.
const QList<FeedSource> &defaultSources() {
    static const QList<FeedSource> sources = {
        {"yle", "Yle Uutiset", "YLE", "local",
         "https://yle.fi/rss/uutiset/tuoreimmat", "https://yle.fi/uutiset"},
        {"is", "Ilta-Sanomat", "IS", "local",
         "https://www.is.fi/rss/tuoreimmat.xml", "https://www.is.fi"},
        {"il", "Iltalehti", "IL", "local",
         "https://www.iltalehti.fi/rss/uutiset.xml", "https://www.iltalehti.fi"},
        {"hs", "Helsingin Sanomat", "HS", "local",
         "https://www.hs.fi/rss/tuoreimmat.xml", "https://www.hs.fi"},
        {"ks", "Kouvolan Sanomat", "K-S", "local",
         "https://www.kouvolansanomat.fi/rss/uutiset.xml", "https://www.kouvolansanomat.fi"},
        {"bbc", "BBC News", "BBC", "world",
         "https://feeds.bbci.co.uk/news/world/rss.xml", "https://www.bbc.com/news/world"},
        {"guardian", "The Guardian", "GU", "world",
         "https://www.theguardian.com/world/rss", "https://www.theguardian.com/world"},
        {"aljazeera", "Al Jazeera", "AJ", "world",
         "https://www.aljazeera.com/xml/rss/all.xml", "https://www.aljazeera.com"},
        {"nyt", "The New York Times", "NYT", "world",
         "https://rss.nytimes.com/services/xml/rss/nyt/World.xml",
         "https://www.nytimes.com/section/world"},
        {"wsj", "The Wall Street Journal", "WSJ", "world",
         "https://feeds.a.dj.com/rss/RSSWorldNews.xml", "https://www.wsj.com/world"},
        // CNN froze its public feeds in 2023 and Reuters no longer publishes
        // one, so these two stay link-only.
        {"cnn", "CNN", "CNN", "world", "", "https://edition.cnn.com/world"},
        {"reuters", "Reuters", "RT", "world", "", "https://www.reuters.com/world/"},
    };
    return sources;
}

// At most this many headlines per source: enough for a morning, small enough
// to keep the list readable and the cache light.
constexpr int kItemsPerSource = 30;
constexpr int kSummaryLimit = 600;
constexpr int kReadHistory = 5000;
// Autoscroll leaves the headlines this many places above the shown one out of
// the list, so the reader only keeps one headline of context above.
constexpr int kPruneDistance = 2;
// Headlines older than this are left out. An undated one has no age to judge,
// so it stays.
constexpr int kMaxAgeDays = 2;

bool tooOld(const FeedItem &item) {
    return item.published.isValid()
           && item.published < QDateTime::currentDateTimeUtc().addDays(-kMaxAgeDays);
}

QString attribute(QXmlStreamReader &reader, const char *name) {
    return reader.attributes().value(QLatin1String(name)).toString();
}

bool looksLikeImage(const QString &url) {
    static const QRegularExpression extension(
        QStringLiteral("\\.(jpe?g|png|webp|gif|avif)(?:[?#]|$)"),
        QRegularExpression::CaseInsensitiveOption);
    return url.startsWith(QLatin1String("http")) && extension.match(url).hasMatch();
}

// BBC serves the same photograph at any width; anything under 800 is too soft
// for the reading pane.
QString upgradeImage(const QString &url) {
    if (url.startsWith(QLatin1String("https://ichef.bbci.co.uk/"))) {
        QString wide = url;
        wide.replace(QLatin1String("/240/"), QLatin1String("/800/"));
        return wide;
    }
    return url;
}

QString shorten(const QString &text, int limit = kSummaryLimit) {
    if (text.size() <= limit)
        return text;
    const QString cut = text.left(limit);
    const int space = cut.lastIndexOf(QLatin1Char(' '));
    return (space > limit / 2 ? cut.left(space) : cut) + QChar(0x2026);
}

QString stampText(const QDateTime &time) {
    if (!time.isValid())
        return {};
    const QLocale locale;
    const QDate today = QDate::currentDate();
    if (time.date() == today)
        return locale.toString(time.time(), QLocale::ShortFormat);
    return locale.toString(time, QLocale::ShortFormat);
}

} // namespace

Backend::Backend(const QString &stateDirectory, QObject *parent)
    : QObject(parent),
      m_stateDirectory(stateDirectory.isEmpty()
                           ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                           : stateDirectory) {
    QDir().mkpath(m_stateDirectory);
    loadRead();
    loadSources();
    loadCache();
}

void Backend::loadSources() {
    m_sources.clear();
    QFile file(m_stateDirectory + "/sources.json");
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonArray array = QJsonDocument::fromJson(file.readAll())
                                     .object()
                                     .value(QStringLiteral("sources"))
                                     .toArray();
        for (const auto &value : array) {
            const QJsonObject object = value.toObject();
            FeedSource source;
            source.id = object.value(QStringLiteral("id")).toString();
            source.name = object.value(QStringLiteral("name")).toString();
            source.badge = object.value(QStringLiteral("badge")).toString();
            source.group = object.value(QStringLiteral("group")).toString();
            source.feed = object.value(QStringLiteral("feed")).toString();
            source.link = object.value(QStringLiteral("link")).toString();
            if (source.id.isEmpty() || source.name.isEmpty() || hasSource(source.id))
                continue;
            m_sources.append(source);
        }
    }
    // Without a saved list the reader starts with the built-in sources.
    if (m_sources.isEmpty())
        m_sources = defaultSources();
}

void Backend::saveSources() const {
    QJsonArray array;
    for (const auto &source : m_sources) {
        array.append(QJsonObject{
            {QStringLiteral("id"), source.id},
            {QStringLiteral("name"), source.name},
            {QStringLiteral("badge"), source.badge},
            {QStringLiteral("group"), source.group},
            {QStringLiteral("feed"), source.feed},
            {QStringLiteral("link"), source.link}});
    }
    QSaveFile file(m_stateDirectory + "/sources.json");
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QJsonDocument(QJsonObject{{QStringLiteral("sources"), array}})
                   .toJson(QJsonDocument::Compact));
    file.commit();
}

bool Backend::hasSource(const QString &id) const {
    for (const auto &source : m_sources)
        if (source.id == id)
            return true;
    return false;
}

// Only the items of sources still in the list count; a removed source's
// headlines must not linger in the totals.
bool Backend::counts(const FeedItem &item) const {
    return hasSource(item.sourceId);
}

QVariantList Backend::sources() const {
    QVariantList sources;
    for (const auto &source : m_sources)
        sources.append(QVariantMap{{QStringLiteral("id"), source.id},
                                   {QStringLiteral("name"), source.name},
                                   {QStringLiteral("badge"), source.badge},
                                   {QStringLiteral("group"), source.group},
                                   {QStringLiteral("feed"), source.feed},
                                   {QStringLiteral("link"), source.link}});
    return sources;
}

QString Backend::addSource(const QString &name, const QString &feed, const QString &site,
                           const QString &group) {
    const QString title = name.trimmed();
    const QString address = feed.trimmed();
    const QString homepage = site.trimmed();
    if (title.isEmpty())
        return tr("Give the source a name.");

    // With a feed the site is worked out from it; without one, the site is all
    // the list gets, and it opens in the browser like CNN and Reuters.
    const bool linkOnly = address.isEmpty();
    const QUrl url(linkOnly ? homepage : address);
    if ((url.scheme() != QLatin1String("https") && url.scheme() != QLatin1String("http"))
        || url.host().isEmpty())
        return linkOnly ? tr("Give the site address, or a feed address, starting with https://")
                        : tr("The feed address must start with https://");
    for (const auto &source : std::as_const(m_sources)) {
        if (!linkOnly && source.feed.compare(address, Qt::CaseInsensitive) == 0)
            return tr("That feed is already in the list.");
        if (linkOnly && source.feed.isEmpty() && source.link.compare(homepage, Qt::CaseInsensitive) == 0)
            return tr("That site is already in the list.");
    }

    // The badge is the initials of the name, as the built-in ones are.
    const QStringList words = title.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QString badge;
    if (words.size() >= 2) {
        for (int i = 0; i < std::min<int>(3, words.size()); ++i)
            badge += words.at(i).left(1).toUpper();
    } else {
        badge = title.left(3).toUpper();
    }

    FeedSource source;
    source.id = QStringLiteral("src-%1").arg(QDateTime::currentMSecsSinceEpoch());
    source.name = title;
    source.badge = badge;
    source.group = group == QLatin1String("local") ? QStringLiteral("local")
                                                   : QStringLiteral("world");
    source.feed = linkOnly ? QString() : address;
    source.link = linkOnly ? homepage
                           : url.adjusted(QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment)
                                 .toString();
    m_sources.append(source);
    saveSources();
    emit sourcesChanged();

    if (linkOnly) {
        // Nothing to fetch: the link row is the whole of it.
        emit articlesChanged();
        return {};
    }

    // A refresh already under way only knows the feeds it started with, so the
    // new one is fetched on its own and counted in the same batch.
    if (m_loading) {
        ++m_pending;
        fetch(source);
    } else {
        refresh();
    }
    return {};
}

void Backend::removeSource(const QString &id) {
    if (!hasSource(id))
        return;
    if (current().value(QStringLiteral("sourceId")).toString() == id)
        clearSelection();
    m_sources.erase(std::remove_if(m_sources.begin(), m_sources.end(),
                                   [&id](const FeedSource &source) { return source.id == id; }),
                    m_sources.end());
    m_bySource.remove(id);
    saveSources();
    saveCache();
    rebuild();
    emit sourcesChanged();
    emit articlesChanged();
}

void Backend::pruneBehind(const QString &link) {
    int index = -1;
    for (int i = 0; i < m_articles.size(); ++i) {
        if (m_articles.at(i).toMap().value(QStringLiteral("link")).toString() == link) {
            index = i;
            break;
        }
    }
    if (index < kPruneDistance)
        return;
    for (int i = 0; i <= index - kPruneDistance; ++i)
        markRead(m_articles.at(i).toMap().value(QStringLiteral("link")).toString());
    rebuild();
    emit articlesChanged();
}

void Backend::markReadAbove(const QString &link) {
    int index = -1;
    for (int i = 0; i < m_articles.size(); ++i) {
        if (m_articles.at(i).toMap().value(QStringLiteral("link")).toString() == link) {
            index = i;
            break;
        }
    }
    if (index <= 0)
        return;
    for (int i = 0; i < index; ++i)
        markRead(m_articles.at(i).toMap().value(QStringLiteral("link")).toString());
    rebuild();
    emit articlesChanged();
}

QString Backend::sourceName(const QString &id) const {
    for (const auto &source : std::as_const(m_sources))
        if (source.id == id)
            return source.name;
    return id;
}

QString Backend::sourceBadge(const QString &id) const {
    for (const auto &source : std::as_const(m_sources))
        if (source.id == id)
            return source.badge;
    return {};
}

QString Backend::sourceGroup(const QString &id) const {
    for (const auto &source : std::as_const(m_sources))
        if (source.id == id)
            return source.group;
    return QStringLiteral("world");
}

QString Backend::groupLabel(const QString &group) const {
    return group == QLatin1String("local") ? tr("Finland") : tr("World");
}

QVariantList Backend::links() const {
    QVariantList links;
    for (const auto &source : std::as_const(m_sources)) {
        if (!source.feed.isEmpty())
            continue;
        if (m_filter != QLatin1String("all") && source.group != m_filter)
            continue;
        if (!m_search.isEmpty() && !source.name.contains(m_search, Qt::CaseInsensitive))
            continue;
        links.append(QVariantMap{{QStringLiteral("id"), source.id},
                                 {QStringLiteral("name"), source.name},
                                 {QStringLiteral("badge"), source.badge},
                                 {QStringLiteral("group"), source.group},
                                 {QStringLiteral("groupLabel"), groupLabel(source.group)},
                                 {QStringLiteral("link"), source.link}});
    }
    return links;
}

void Backend::setFilter(const QString &filter) {
    if (filter == m_filter)
        return;
    m_filter = filter;
    emit filterChanged();
    rebuild();
    emit articlesChanged();
}

void Backend::setSearch(const QString &search) {
    if (search == m_search)
        return;
    m_search = search.trimmed();
    emit searchChanged();
    rebuild();
    emit articlesChanged();
}

void Backend::setShowRead(bool show) {
    if (show == m_showRead)
        return;
    m_showRead = show;
    emit showReadChanged();
    rebuild();
    emit articlesChanged();
}

QVariantMap Backend::current() const {
    if (m_selectedLink.isEmpty())
        return {};
    for (const auto &item : std::as_const(m_items))
        if (item.link == m_selectedLink)
            return itemMap(item);
    return {};
}

bool Backend::matches(const FeedItem &item) const {
    // Read headlines drop out of the list; the marker is in read.json, so they
    // stay gone the next time the app starts too.
    if (!m_showRead && m_read.contains(item.link))
        return false;
    if (m_filter != QLatin1String("all") && sourceGroup(item.sourceId) != m_filter)
        return false;
    if (m_search.isEmpty())
        return true;
    const auto contains = [this](const QString &text) {
        return text.contains(m_search, Qt::CaseInsensitive);
    };
    return contains(item.title) || contains(item.summary) || contains(sourceName(item.sourceId));
}

QVariantMap Backend::itemMap(const FeedItem &item) const {
    return {{QStringLiteral("source"), sourceName(item.sourceId)},
            {QStringLiteral("sourceId"), item.sourceId},
            {QStringLiteral("badge"), sourceBadge(item.sourceId)},
            {QStringLiteral("group"), sourceGroup(item.sourceId)},
            {QStringLiteral("title"), item.title},
            {QStringLiteral("summary"), item.summary},
            {QStringLiteral("link"), item.link},
            {QStringLiteral("image"), item.image},
            {QStringLiteral("published"),
             item.published.isValid() ? item.published.toUTC().toString(Qt::ISODate)
                                      : QString()}};
}

void Backend::refresh() {
    if (m_loading)
        return;

    m_failed.clear();
    int feeds = 0;
    for (const auto &source : std::as_const(m_sources))
        if (!source.feed.isEmpty())
            ++feeds;
    if (feeds == 0) {
        m_status = tr("No feeds configured");
        emit statusChanged();
        return;
    }

    m_loading = true;
    m_pending = feeds;
    m_status = tr("Loading feeds…");
    emit loadingChanged();
    emit statusChanged();

    for (const auto &source : std::as_const(m_sources))
        if (!source.feed.isEmpty())
            fetch(source);
}

void Backend::fetch(const FeedSource &source) {
    QNetworkRequest request{QUrl(source.feed)};
    // Some publishers reject Qt's default agent, and a browser-like one with
    // the app's name is honest enough without pretending to be Chrome.
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("Mozilla/5.0 (X11; Linux x86_64) uutiset/0.1"));
    request.setRawHeader("Accept", "application/rss+xml, application/xml, text/xml;q=0.9, */*;q=0.8");
    request.setTransferTimeout(20000);

    QNetworkReply *reply = m_network.get(request);
    const QString id = source.id;
    connect(reply, &QNetworkReply::finished, this, [this, id, reply] { finished(id, reply); });
}

void Backend::finished(const QString &sourceId, QNetworkReply *reply) {
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        // A feed that fails keeps whatever the last good fetch or the cache
        // stored, so a flaky network never empties the list.
        m_failed.append(sourceName(sourceId));
    } else {
        QString error;
        const auto items = parseFeed(reply->readAll(), sourceId, &error);
        if (!error.isEmpty())
            m_failed.append(sourceName(sourceId));
        else
            mergeSource(sourceId, items);
    }

    if (--m_pending > 0) {
        int feeds = 0;
        for (const auto &source : std::as_const(m_sources))
            if (!source.feed.isEmpty())
                ++feeds;
        m_status = tr("Loading… %1/%2").arg(feeds - m_pending).arg(feeds);
        emit statusChanged();
        return;
    }

    m_loading = false;
    if (m_failed.isEmpty()) {
        m_status = tr("%n feed updated", "", m_bySource.size());
    } else {
        m_status = tr("%1 updated · %2 failed").arg(m_bySource.size()).arg(m_failed.size());
    }
    if (m_bySource.size() > 0)
        m_lastUpdated = stampText(QDateTime::currentDateTime());

    rebuild();
    saveCache();
    emit loadingChanged();
    emit statusChanged();
    emit articlesChanged();
    bump();
}

void Backend::mergeSource(const QString &sourceId, const QList<FeedItem> &items) {
    // An empty parse keeps the previous copy instead of blanking the source.
    if (items.isEmpty() && !m_bySource.value(sourceId).isEmpty())
        return;
    m_bySource[sourceId] = items.mid(0, kItemsPerSource);
}

void Backend::rebuild() {
    QList<FeedItem> items;
    items.reserve(256);
    for (const auto &list : std::as_const(m_bySource))
        items.append(list);

    std::sort(items.begin(), items.end(), [](const FeedItem &a, const FeedItem &b) {
        // Undated items sink to the bottom instead of pretending to be new.
        const qint64 left = a.published.isValid() ? a.published.toSecsSinceEpoch() : 0;
        const qint64 right = b.published.isValid() ? b.published.toSecsSinceEpoch() : 0;
        return left > right;
    });

    QSet<QString> seen;
    m_items.clear();
    for (const auto &item : std::as_const(items)) {
        if (item.link.isEmpty() || seen.contains(item.link) || tooOld(item))
            continue;
        seen.insert(item.link);
        m_items.append(item);
    }

    QList<FeedItem> visibleItems;
    visibleItems.reserve(m_items.size());
    for (const auto &item : std::as_const(m_items))
        if (matches(item))
            visibleItems.append(item);

    // Unread first, and within each half the feeds' own newest-first order.
    // This only shows when the read headlines are switched on; by default the
    // list is nothing but unread ones.
    std::stable_partition(visibleItems.begin(), visibleItems.end(),
                          [this](const FeedItem &item) { return !m_read.contains(item.link); });

    QVariantList visible;
    visible.reserve(visibleItems.size());
    for (const auto &item : std::as_const(visibleItems))
        visible.append(itemMap(item));
    m_articles = visible;

    // The selection outlives a filter change: the article stays in m_items and
    // current() still finds it, so switching back restores the same excerpt.
    bump();
}

void Backend::bump() {
    ++m_stamp;
    emit stampChanged();
}

void Backend::select(const QString &link) {
    selectSource(link);
}

void Backend::preview(const QString &link) {
    if (link.isEmpty() || link == m_selectedLink)
        return;
    m_selectedLink = link;
    emit selectionChanged();
}

// The marker reaches read.json before anything else can go wrong, so it is
// still gone after a restart. Returns false when the headline was read already.
bool Backend::markRead(const QString &link) {
    if (m_read.contains(link))
        return false;
    m_read.insert(link);
    m_readOrder.prepend(link);
    while (m_readOrder.size() > kReadHistory)
        m_read.remove(m_readOrder.takeLast());
    saveRead();
    return true;
}

void Backend::selectSource(const QString &link) {
    if (link.isEmpty())
        return;

    const bool changed = link != m_selectedLink;
    m_selectedLink = link;

    // Seeing the excerpt is reading it: the headline leaves the list.
    const bool marked = markRead(link);

    if (changed)
        emit selectionChanged();
    if (marked) {
        // The visible list and the counts follow. current() still finds the
        // item in m_items, so the reading pane keeps the excerpt it was given.
        rebuild();
        emit articlesChanged();
    }
    bump();
}

void Backend::clearSelection() {
    if (m_selectedLink.isEmpty())
        return;
    m_selectedLink.clear();
    emit selectionChanged();
}

void Backend::openCurrent() {
    if (m_selectedLink.isEmpty())
        return;
    const QString link = m_selectedLink;
    openUrl(link);
    // Opening the story is reading it, even when autoscroll only previewed it.
    select(link);
}

void Backend::openUrl(const QString &url) {
    if (url.isEmpty())
        return;
    QDesktopServices::openUrl(QUrl(url));
}

bool Backend::isRead(const QString &link) const {
    return m_read.contains(link);
}

int Backend::unreadIn(const QString &group) const {
    int count = 0;
    for (const auto &item : std::as_const(m_items))
        if (counts(item) && (group == QLatin1String("all") || sourceGroup(item.sourceId) == group))
            if (!m_read.contains(item.link))
                ++count;
    return count;
}

int Backend::totalIn(const QString &group) const {
    int count = 0;
    for (const auto &item : std::as_const(m_items))
        if (counts(item) && (group == QLatin1String("all") || sourceGroup(item.sourceId) == group))
            ++count;
    return count;
}

int Backend::readIn(const QString &group) const {
    int count = 0;
    for (const auto &item : std::as_const(m_items))
        if (counts(item) && (group == QLatin1String("all") || sourceGroup(item.sourceId) == group))
            if (m_read.contains(item.link))
                ++count;
    return count;
}

void Backend::loadDemo() {
    QFile file(QStringLiteral(":/demo.json"));
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    m_bySource.clear();
    const QJsonObject sources = root.value(QStringLiteral("sources")).toObject();
    for (auto it = sources.begin(); it != sources.end(); ++it) {
        QList<FeedItem> items;
        for (const auto &value : it.value().toArray()) {
            const QJsonObject object = value.toObject();
            FeedItem item;
            item.sourceId = it.key();
            item.title = object.value(QStringLiteral("title")).toString();
            item.summary = object.value(QStringLiteral("summary")).toString();
            item.link = object.value(QStringLiteral("link")).toString();
            item.image = object.value(QStringLiteral("image")).toString();
            item.published = parseDate(object.value(QStringLiteral("published")).toString());
            if (!item.title.isEmpty() && !item.link.isEmpty())
                items.append(item);
        }
        m_bySource.insert(it.key(), items);
    }

    // The demo dates are fixed, and the list keeps only the last two days.
    // Moving the whole set so its newest headline is an hour old keeps the demo
    // looking the same whatever day it is run.
    QDateTime newest;
    for (const auto &list : std::as_const(m_bySource))
        for (const auto &item : list)
            if (item.published.isValid() && (!newest.isValid() || item.published > newest))
                newest = item.published;
    if (newest.isValid()) {
        const qint64 shift = QDateTime::currentDateTimeUtc().addSecs(-3600).toSecsSinceEpoch()
                             - newest.toSecsSinceEpoch();
        for (auto it = m_bySource.begin(); it != m_bySource.end(); ++it)
            for (auto &item : it.value())
                if (item.published.isValid())
                    item.published = item.published.addSecs(shift);
    }

    m_lastUpdated = stampText(QDateTime::currentDateTime());
    m_status = tr("Demo content — made up headlines");
    rebuild();
    emit statusChanged();
    emit articlesChanged();
}

void Backend::loadCache() {
    QFile file(m_stateDirectory + "/cache.json");
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    const QJsonObject sources = root.value(QStringLiteral("sources")).toObject();
    if (sources.isEmpty())
        return;

    for (auto it = sources.begin(); it != sources.end(); ++it) {
        QList<FeedItem> items;
        for (const auto &value : it.value().toArray()) {
            const QJsonObject object = value.toObject();
            FeedItem item;
            item.sourceId = it.key();
            item.title = object.value(QStringLiteral("title")).toString();
            item.summary = object.value(QStringLiteral("summary")).toString();
            item.link = object.value(QStringLiteral("link")).toString();
            item.image = object.value(QStringLiteral("image")).toString();
            item.published = parseDate(object.value(QStringLiteral("published")).toString());
            if (!item.title.isEmpty() && !item.link.isEmpty())
                items.append(item);
        }
        if (!items.isEmpty() && hasSource(it.key()))
            m_bySource.insert(it.key(), items);
    }
    if (m_bySource.isEmpty())
        return;

    m_lastUpdated = stampText(parseDate(root.value(QStringLiteral("updated")).toString()));
    m_status = tr("Showing saved headlines");
    rebuild();
    emit statusChanged();
    emit articlesChanged();
}

void Backend::saveCache() const {
    QJsonObject sources;
    for (auto it = m_bySource.begin(); it != m_bySource.end(); ++it) {
        QJsonArray array;
        for (const auto &item : it.value()) {
            if (tooOld(item))
                continue;
            array.append(QJsonObject{
                {QStringLiteral("title"), item.title},
                {QStringLiteral("summary"), item.summary},
                {QStringLiteral("link"), item.link},
                {QStringLiteral("image"), item.image},
                {QStringLiteral("published"),
                 item.published.isValid() ? item.published.toUTC().toString(Qt::ISODate) : QString()}});
        }
        sources.insert(it.key(), array);
    }

    QSaveFile file(m_stateDirectory + "/cache.json");
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QJsonDocument(QJsonObject{
                                 {QStringLiteral("updated"),
                                  QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
                                 {QStringLiteral("sources"), sources}})
                   .toJson(QJsonDocument::Compact));
    file.commit();
}

void Backend::loadRead() {
    QFile file(m_stateDirectory + "/read.json");
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonArray links = QJsonDocument::fromJson(file.readAll())
                                 .object()
                                 .value(QStringLiteral("links"))
                                 .toArray();
    for (const auto &value : links) {
        const QString link = value.toString();
        if (!link.isEmpty() && !m_read.contains(link)) {
            m_read.insert(link);
            m_readOrder.append(link);
        }
    }
}

void Backend::saveRead() {
    QJsonArray links;
    for (const auto &link : std::as_const(m_readOrder))
        links.append(link);
    QSaveFile file(m_stateDirectory + "/read.json");
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QJsonDocument(QJsonObject{{QStringLiteral("links"), links}})
                   .toJson(QJsonDocument::Compact));
    file.commit();
}

QList<FeedItem> Backend::parseFeed(const QByteArray &data, const QString &sourceId, QString *error) {
    QList<FeedItem> items;
    QXmlStreamReader reader(data);

    while (!reader.atEnd()) {
        reader.readNext();
        if (!reader.isStartElement())
            continue;
        if (reader.name() != QLatin1String("item") && reader.name() != QLatin1String("entry"))
            continue;

        FeedItem item;
        item.sourceId = sourceId;
        QString date;
        QString enclosureImage;
        QString contentImage;
        int contentWidth = -1;
        QString thumbnailImage;

        while (!reader.atEnd()) {
            reader.readNext();
            if (reader.isEndElement()
                && (reader.name() == QLatin1String("item") || reader.name() == QLatin1String("entry")))
                break;
            if (!reader.isStartElement())
                continue;

            const QString name = reader.name().toString();
            const QString qualified = reader.qualifiedName().toString();

            if (name == QLatin1String("title")) {
                item.title = reader.readElementText(QXmlStreamReader::IncludeChildElements);
            } else if (name == QLatin1String("link")) {
                const QString href = attribute(reader, "href");
                const QString text = reader.readElementText(QXmlStreamReader::IncludeChildElements);
                if (item.link.isEmpty())
                    item.link = href.isEmpty() ? text : href;
            } else if (name == QLatin1String("description") || name == QLatin1String("summary")
                       || qualified == QLatin1String("content:encoded")) {
                const QString text = reader.readElementText(QXmlStreamReader::IncludeChildElements);
                if (item.summary.isEmpty())
                    item.summary = text;
            } else if (name == QLatin1String("pubDate") || name == QLatin1String("date")
                       || qualified == QLatin1String("dc:date") || name == QLatin1String("published")
                       || name == QLatin1String("updated")) {
                const QString text = reader.readElementText(QXmlStreamReader::IncludeChildElements);
                if (date.isEmpty())
                    date = text;
            } else if (name == QLatin1String("enclosure")) {
                const QString url = attribute(reader, "url");
                const QString type = attribute(reader, "type");
                if (enclosureImage.isEmpty()
                    && (type.startsWith(QLatin1String("image")) || looksLikeImage(url)))
                    enclosureImage = url;
                reader.skipCurrentElement();
            } else if (qualified == QLatin1String("media:content")) {
                const QString url = attribute(reader, "url");
                const QString type = attribute(reader, "type");
                const int width = attribute(reader, "width").toInt();
                if (!url.isEmpty() && (type.isEmpty() || type.startsWith(QLatin1String("image")))
                    && looksLikeImage(url) && width >= contentWidth) {
                    contentImage = url;
                    contentWidth = width;
                }
                reader.skipCurrentElement();
            } else if (qualified == QLatin1String("media:thumbnail")) {
                const QString url = attribute(reader, "url");
                if (thumbnailImage.isEmpty() && looksLikeImage(url))
                    thumbnailImage = url;
                reader.skipCurrentElement();
            } else {
                reader.skipCurrentElement();
            }
        }

        item.title = plainText(item.title);
        item.summary = shorten(plainText(item.summary));
        item.link = item.link.trimmed();
        item.image = upgradeImage(!enclosureImage.isEmpty()    ? enclosureImage
                                  : !contentImage.isEmpty()    ? contentImage
                                                               : thumbnailImage);
        item.published = parseDate(date);

        if (!item.title.isEmpty() && !item.link.isEmpty())
            items.append(item);
    }

    if (reader.hasError()) {
        if (error)
            *error = reader.errorString();
        return {};
    }
    return items;
}

QDateTime Backend::parseDate(const QString &raw) {
    QString text = raw.trimmed();
    if (text.isEmpty())
        return {};

    // ISO 8601 first: a trailing "Z" is UTC, but Qt's arbitrary-format parser
    // has no token for it (it would read the Z as a literal and hand back
    // local time), so that way lies the wrong hour.
    static const QRegularExpression isoDate(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}"));
    if (isoDate.match(text).hasMatch()) {
        QDateTime iso = QDateTime::fromString(text, Qt::ISODateWithMs);
        if (!iso.isValid())
            iso = QDateTime::fromString(text, Qt::ISODate);
        if (iso.isValid())
            return iso.toUTC();
    }

    // RFC 2822 leans on an internal table of zone names; a spelling it does not
    // know (GMT, UT, a bare Z) is not an error to it, it just means "local
    // time". Rewrite them as the numeric offset the grammar actually expects.
    static const QRegularExpression zoneName(QStringLiteral("\\b(?:GMT|UTC|UT|Z)\\b"));
    text.replace(zoneName, QStringLiteral("+0000"));

    QDateTime time = QDateTime::fromString(text, Qt::RFC2822Date);
    if (!time.isValid()) {
        static const QList<QString> formats = {
            QStringLiteral("ddd, dd MMM yyyy HH:mm:ss t"),
            QStringLiteral("ddd, dd MMM yyyy HH:mm:ss"),
            QStringLiteral("ddd, dd MMM yyyy HH:mm t"),
            QStringLiteral("yyyy-MM-dd'T'HH:mm:ss t"),
            QStringLiteral("yyyy-MM-dd HH:mm:ss t"),
            QStringLiteral("yyyy-MM-dd HH:mm:ss"),
        };
        for (const auto &format : formats) {
            time = QDateTime::fromString(text, format);
            if (time.isValid())
                break;
        }
    }
    return time.isValid() ? time.toUTC() : QDateTime();
}

QString Backend::plainText(const QString &html) {
    QString text = html;

    // Feeds wrap excerpts in CDATA and often double-encode their entities, so
    // decode after stripping tags and again if the first pass revealed more.
    text.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
    static const QRegularExpression entity(
        QStringLiteral("&(#x?[0-9a-fA-F]+|amp|lt|gt|quot|apos|nbsp|hellip|ndash|mdash|rsquo|lsquo|rdquo|ldquo);"));
    auto one = [](const QString &name) {
        if (name.startsWith(QLatin1Char('#'))) {
            bool ok = false;
            const uint code = name.startsWith(QLatin1String("#x"), Qt::CaseInsensitive)
                                  ? name.mid(2).toUInt(&ok, 16)
                                  : name.mid(1).toUInt(&ok, 10);
            const char32_t point = code;
            return ok && code > 0 ? QString::fromUcs4(&point, 1) : QString();
        }
        if (name == QLatin1String("amp")) return QStringLiteral("&");
        if (name == QLatin1String("lt")) return QStringLiteral("<");
        if (name == QLatin1String("gt")) return QStringLiteral(">");
        if (name == QLatin1String("quot")) return QStringLiteral("\"");
        if (name == QLatin1String("apos")) return QStringLiteral("'");
        if (name == QLatin1String("nbsp")) return QStringLiteral(" ");
        if (name == QLatin1String("hellip")) return QString(QChar(0x2026));
        if (name == QLatin1String("ndash")) return QString(QChar(0x2013));
        if (name == QLatin1String("mdash")) return QString(QChar(0x2014));
        if (name == QLatin1String("rsquo")) return QString(QChar(0x2019));
        if (name == QLatin1String("lsquo")) return QString(QChar(0x2018));
        if (name == QLatin1String("rdquo")) return QString(QChar(0x201D));
        if (name == QLatin1String("ldquo")) return QString(QChar(0x201C));
        return QString();
    };
    for (int pass = 0; pass < 2 && text.contains(QLatin1Char('&')); ++pass) {
        QString decoded;
        decoded.reserve(text.size());
        int last = 0;
        for (auto it = entity.globalMatch(text); it.hasNext();) {
            const auto match = it.next();
            const QString replacement = one(match.captured(1));
            decoded += text.mid(last, match.capturedStart() - last);
            decoded += replacement.isNull() ? match.captured(0) : replacement;
            last = match.capturedEnd();
        }
        decoded += text.mid(last);
        if (decoded == text)
            break;
        text = decoded;
    }

    text.replace(QChar(0x00A0), QLatin1Char(' '));
    text.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
    return text.trimmed();
}
