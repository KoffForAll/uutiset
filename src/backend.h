// uutiset — a keyboard-first reader for Finnish and world RSS feeds.

#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class QNetworkReply;

// One source the app reads. A source either has a feed or, when the site has
// no usable feed any more, only a link that opens in the browser.
struct FeedSource {
    QString id;
    QString name;
    QString badge;
    QString group; // "local" for Finland, "world" for everything else
    QString feed;
    QString link;
};

struct FeedItem {
    QString sourceId;
    QString title;
    QString summary;
    QString link;
    QString image;
    QDateTime published;
};

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList articles READ articles NOTIFY articlesChanged)
    Q_PROPERTY(QVariantList links READ links NOTIFY articlesChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
    Q_PROPERTY(bool showRead READ showRead WRITE setShowRead NOTIFY showReadChanged)
    Q_PROPERTY(QString selectedLink READ selectedLink NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap current READ current NOTIFY selectionChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString lastUpdated READ lastUpdated NOTIFY statusChanged)
    Q_PROPERTY(int stamp READ stamp NOTIFY stampChanged)
    Q_PROPERTY(QVariantList sources READ sources NOTIFY sourcesChanged)

public:
    // `stateDirectory` holds the offline cache and the read markers; tests and
    // the screenshot harness pass a temporary one instead of the real spot.
    explicit Backend(const QString &stateDirectory = {}, QObject *parent = nullptr);

    QVariantList articles() const { return m_articles; }
    QVariantList links() const;
    QString filter() const { return m_filter; }
    void setFilter(const QString &filter);
    QString search() const { return m_search; }
    void setSearch(const QString &search);
    bool showRead() const { return m_showRead; }
    void setShowRead(bool show);
    QString selectedLink() const { return m_selectedLink; }
    QVariantMap current() const;
    bool loading() const { return m_loading; }
    QString status() const { return m_status; }
    QString lastUpdated() const { return m_lastUpdated; }
    int stamp() const { return m_stamp; }
    QVariantList sources() const;

    Q_INVOKABLE void refresh();
    // Adds a feed, or with an empty feed a site that only opens in the browser.
    // Returns an empty string when the source was added, otherwise what is wrong
    // with it, for the bar to show.
    Q_INVOKABLE QString addSource(const QString &name, const QString &feed, const QString &site,
                                  const QString &group);
    Q_INVOKABLE void removeSource(const QString &id);
    // Autoscroll has moved on: the headlines two or more places above `link`
    // are marked read and leave the list.
    Q_INVOKABLE void pruneBehind(const QString &link);
    // Phone scrolling: every headline above `link` is marked read and leaves
    // the list, so what was scrolled past is done.
    Q_INVOKABLE void markReadAbove(const QString &link);
    Q_INVOKABLE void select(const QString &link);
    // Moves the selection without marking the headline read: autoscroll slides
    // through the list, it does not empty the inbox.
    Q_INVOKABLE void preview(const QString &link);
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void openCurrent();
    Q_INVOKABLE void openUrl(const QString &url);
    Q_INVOKABLE bool isRead(const QString &link) const;
    Q_INVOKABLE int unreadIn(const QString &group) const;
    Q_INVOKABLE int readIn(const QString &group) const;
    Q_INVOKABLE int totalIn(const QString &group) const;
    Q_INVOKABLE void loadDemo();

    // Parses one feed body. Static so tests can feed it the fixtures without a
    // network or a Backend.
    static QList<FeedItem> parseFeed(const QByteArray &data, const QString &sourceId,
                                     QString *error = nullptr);
    static QDateTime parseDate(const QString &raw);
    static QString plainText(const QString &html);

signals:
    void articlesChanged();
    void filterChanged();
    void searchChanged();
    void showReadChanged();
    void selectionChanged();
    void loadingChanged();
    void statusChanged();
    void stampChanged();
    void sourcesChanged();

private:
    void fetch(const FeedSource &source);
    void finished(const QString &sourceId, QNetworkReply *reply);
    void mergeSource(const QString &sourceId, const QList<FeedItem> &items);
    void rebuild();
    void loadSources();
    void saveSources() const;
    void loadCache();
    void saveCache() const;
    void loadRead();
    void saveRead();
    void selectSource(const QString &link);
    void bump();

    QString sourceName(const QString &id) const;
    QString sourceBadge(const QString &id) const;
    QString sourceGroup(const QString &id) const;
    QString groupLabel(const QString &group) const;
    bool hasSource(const QString &id) const;
    bool counts(const FeedItem &item) const;
    bool matches(const FeedItem &item) const;
    QVariantMap itemMap(const FeedItem &item) const;
    bool markRead(const QString &link);

    QString m_stateDirectory;
    QList<FeedSource> m_sources;
    QHash<QString, QList<FeedItem>> m_bySource;
    QList<FeedItem> m_items;
    QVariantList m_articles;

    QString m_filter = "all";
    QString m_search;
    // Off by default: the list is the inbox of what has not been read yet.
    bool m_showRead = false;
    QString m_selectedLink;
    bool m_loading = false;
    QString m_status;
    QString m_lastUpdated;
    int m_stamp = 0;

    QList<QString> m_readOrder;
    QSet<QString> m_read;

    QNetworkAccessManager m_network;
    int m_pending = 0;
    QStringList m_failed;
};
