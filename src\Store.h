#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

struct Bookmark {
    QString title;
    QString url;
    QDateTime added;
};

struct HistoryEntry {
    QString title;
    QString url;
    QDateTime visited;
};

// Bookmarks and history live in two small JSON files inside the user's
// application data folder. No database and no external service.
class Store {
public:
    Store();

    const QList<Bookmark>& bookmarks() const { return bookmarks_; }
    bool isBookmarked(const QString& url) const;
    void addBookmark(const QString& title, const QString& url);
    void removeBookmark(const QString& url);

    const QList<HistoryEntry>& history() const { return history_; }
    void recordVisit(const QString& title, const QString& url);
    void removeHistoryAt(int index);
    void clearHistory();

private:
    void load();
    void saveBookmarks() const;
    void saveHistory() const;

    QString bookmarksPath_;
    QString historyPath_;
    QList<Bookmark> bookmarks_;
    QList<HistoryEntry> history_;
};
