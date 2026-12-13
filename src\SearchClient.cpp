#include "SearchClient.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSet>
#include <QTextDocumentFragment>
#include <QUrlQuery>

namespace {
QString plainText(const QString& html)
{
    return QTextDocumentFragment::fromHtml(html).toPlainText().simplified();
}

QString unwrapUrl(const QString& href)
{
    QUrl url;
    if (href.startsWith(QLatin1String("//")))
        url = QUrl(QStringLiteral("https:") + href);
    else if (href.startsWith(QLatin1Char('/')))
        url = QUrl(QStringLiteral("https://duckduckgo.com") + href);
    else if (!href.contains(QLatin1String("://")))
        url = QUrl(QStringLiteral("https://") + href);
    else
        url = QUrl(href);

    if (url.host().endsWith(QLatin1String("duckduckgo.com"))
        && url.path().startsWith(QLatin1String("/l/"))) {
        const QUrlQuery query(url);
        const QString target = query.queryItemValue(QStringLiteral("uddg"), QUrl::FullyDecoded);
        if (!target.isEmpty())
            return target;
    }
    return url.toString();
}
} // namespace

SearchClient::SearchClient(QObject* parent)
    : QObject(parent)
    , net_(new QNetworkAccessManager(this))
{
}

QUrl SearchClient::searchUrl(const QString& query)
{
    QUrl url(QStringLiteral("https://duckduckgo.com/"));
    QUrlQuery params;
    params.addQueryItem(QStringLiteral("q"), query);
    url.setQuery(params);
    return url;
}

void SearchClient::search(const QString& query)
{
    QUrl url(QStringLiteral("https://html.duckduckgo.com/html/"));
    QUrlQuery params;
    params.addQueryItem(QStringLiteral("q"), query);
    params.addQueryItem(QStringLiteral("kl"), QStringLiteral("us-en"));
    url.setQuery(params);

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("Mozilla/5.0 (Windows NT 10.0; Win64; x64) "
                                     "AppleWebKit/537.36 (KHTML, like Gecko) "
                                     "Chrome/126.0.0.0 Safari/537.36"));
    request.setRawHeader("Accept", "text/html,application/xhtml+xml");
    request.setRawHeader("Accept-Language", "en-US,en;q=0.9");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(15000);

    QNetworkReply* reply = net_->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, query]() {
        reply->deleteLater();

        const int status =
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError
            || (status != 0 && status >= 400)) {
            emit failed(query, reply->errorString());
            return;
        }

        const QString html = QString::fromUtf8(reply->readAll());
        const QStringList blocks = html.split(QStringLiteral("result__body"));

        static const QRegularExpression titleRegex(
            QStringLiteral(R"RX(<a\b[^>]*class="[^"]*result__a[^"]*"[^>]*>([\s\S]*?)</a>)RX"),
            QRegularExpression::DotMatchesEverythingOption);
        static const QRegularExpression hrefRegex(
            QStringLiteral(R"RX(href="([^"]+)")RX"),
            QRegularExpression::DotMatchesEverythingOption);
        static const QRegularExpression snippetRegex(
            QStringLiteral(R"RX(class="result__snippet"[^>]*>([\s\S]*?)</a>)RX"),
            QRegularExpression::DotMatchesEverythingOption);

        QList<SearchResult> results;
        QSet<QString> seen;
        for (int i = 1; i < blocks.size(); ++i) {
            const QString block = blocks.at(i).left(6000);
            const QRegularExpressionMatch match = titleRegex.match(block);
            if (!match.hasMatch())
                continue;

            const QString openingTag = match.captured(0).left(match.captured(0).indexOf(QLatin1Char('>')));
            const QRegularExpressionMatch hrefMatch = hrefRegex.match(openingTag);
            if (!hrefMatch.hasMatch())
                continue;

            SearchResult result;
            result.url = unwrapUrl(hrefMatch.captured(1));
            result.title = plainText(match.captured(1));
            const QRegularExpressionMatch snippetMatch = snippetRegex.match(block);
            if (snippetMatch.hasMatch())
                result.snippet = plainText(snippetMatch.captured(1));

            if (result.title.isEmpty() || result.url.isEmpty())
                continue;
            if (!result.url.startsWith(QLatin1String("http://"))
                && !result.url.startsWith(QLatin1String("https://")))
                continue;
            if (seen.contains(result.url))
                continue;

            seen.insert(result.url);
            results.append(result);
            if (results.size() >= 25)
                break;
        }

        if (results.isEmpty()
            && (html.contains(QLatin1String("anomaly"))
                || html.contains(QLatin1String("challenge")))) {
            emit failed(query, QStringLiteral("DuckDuckGo blocked this search request."));
            return;
        }

        emit finished(query, results);
    });
}
