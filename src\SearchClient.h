#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

class QNetworkAccessManager;

struct SearchResult {
    QString title;
    QString url;
    QString snippet;
};

// Fetches the no-JavaScript DuckDuckGo result page and turns it into plain
// result rows. If DuckDuckGo changes its markup, only the regular expressions
// in SearchClient.cpp need an update.
class SearchClient : public QObject {
    Q_OBJECT

public:
    explicit SearchClient(QObject* parent = nullptr);

    void search(const QString& query);
    static QUrl searchUrl(const QString& query);

signals:
    void finished(const QString& query, const QList<SearchResult>& results);
    void failed(const QString& query, const QString& message);

private:
    QNetworkAccessManager* net_;
};
