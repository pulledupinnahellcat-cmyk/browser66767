#include "Store.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
constexpr int kMaxHistory = 2000;

bool writeJson(const QString& path, const QJsonArray& rows)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(rows).toJson(QJsonDocument::Indented));
    return file.commit();
}
} // namespace

Store::Store()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    bookmarksPath_ = dir + QStringLiteral("/bookmarks.json");
    historyPath_ = dir + QStringLiteral("/history.json");
    load();
}

void Store::load()
{
    QFile bookmarkFile(bookmarksPath_);
    if (bookmarkFile.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(bookmarkFile.readAll());
        for (const QJsonValue& value : doc.array()) {
            const QJsonObject object = value.toObject();
            Bookmark bookmark;
            bookmark.title = object.value(QStringLiteral("title")).toString();
            bookmark.url = object.value(QStringLiteral("url")).toString();
            bookmark.added = QDateTime::fromString(
                object.value(QStringLiteral("added")).toString(), Qt::ISODate);
            if (!bookmark.url.isEmpty())
                bookmarks_.append(bookmark);
        }
    }

    QFile historyFile(historyPath_);
    if (historyFile.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(historyFile.readAll());
        for (const QJsonValue& value : doc.array()) {
            const QJsonObject object = value.toObject();
            HistoryEntry entry;
            entry.title = object.value(QStringLiteral("title")).toString();
            entry.url = object.value(QStringLiteral("url")).toString();
            entry.visited = QDateTime::fromString(
                object.value(QStringLiteral("visited")).toString(), Qt::ISODate);
            if (!entry.url.isEmpty())
                history_.append(entry);
        }
    }
}

void Store::saveBookmarks() const
{
    QJsonArray rows;
    for (const Bookmark& bookmark : bookmarks_) {
        QJsonObject object;
        object.insert(QStringLiteral("title"), bookmark.title);
        object.insert(QStringLiteral("url"), bookmark.url);
        object.insert(QStringLiteral("added"), bookmark.added.toString(Qt::ISODate));
        rows.append(object);
    }
    writeJson(bookmarksPath_, rows);
}

void Store::saveHistory() const
{
    QJsonArray rows;
    for (const HistoryEntry& entry : history_) {
        QJsonObject object;
        object.insert(QStringLiteral("title"), entry.title);
        object.insert(QStringLiteral("url"), entry.url);
        object.insert(QStringLiteral("visited"), entry.visited.toString(Qt::ISODate));
        rows.append(object);
    }
    writeJson(historyPath_, rows);
}

bool Store::isBookmarked(const QString& url) const
{
    for (const Bookmark& bookmark : bookmarks_) {
        if (bookmark.url == url)
            return true;
    }
    return false;
}

void Store::addBookmark(const QString& title, const QString& url)
{
    if (url.isEmpty() || isBookmarked(url))
        return;

    Bookmark bookmark;
    bookmark.title = title.trimmed().isEmpty() ? url : title.trimmed();
    bookmark.url = url;
    bookmark.added = QDateTime::currentDateTime();
    bookmarks_.prepend(bookmark);
    saveBookmarks();
}

void Store::removeBookmark(const QString& url)
{
    for (int i = 0; i < bookmarks_.size(); ++i) {
        if (bookmarks_.at(i).url == url) {
            bookmarks_.removeAt(i);
            saveBookmarks();
            return;
        }
    }
}

void Store::recordVisit(const QString& title, const QString& url)
{
    if (url.isEmpty())
        return;

    const QString cleanTitle = title.trimmed().isEmpty() ? url : title.trimmed();

    if (!history_.isEmpty() && history_.first().url == url) {
        history_.first().title = cleanTitle;
        history_.first().visited = QDateTime::currentDateTime();
        saveHistory();
        return;
    }

    HistoryEntry entry;
    entry.title = cleanTitle;
    entry.url = url;
    entry.visited = QDateTime::currentDateTime();
    history_.prepend(entry);

    if (history_.size() > kMaxHistory)
        history_ = history_.mid(0, kMaxHistory);

    saveHistory();
}

void Store::removeHistoryAt(int index)
{
    if (index < 0 || index >= history_.size())
        return;
    history_.removeAt(index);
    saveHistory();
}

void Store::clearHistory()
{
    history_.clear();
    saveHistory();
}
