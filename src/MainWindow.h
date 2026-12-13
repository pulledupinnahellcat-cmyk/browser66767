#pragma once

#include <QList>
#include <QMainWindow>
#include <QUrl>

#include "SearchClient.h"
#include "Store.h"

class QLineEdit;
class QNetworkAccessManager;
class QNetworkReply;
class QStackedWidget;
class QTextBrowser;
class QToolButton;
class QVBoxLayout;
class QWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct PageState {
        enum Kind { Home, Search, Web };
        Kind kind = Home;
        QUrl url;
        QString title;
        QString html;
        QString query;
        QList<SearchResult> results;
        bool loaded = false;
    };

    void buildUi();
    void buildToolbar();
    void buildHomePage();
    void buildResultsPage();

    void showHome(bool push);
    void pushState(const PageState& state);
    void showState(int index);
    void runSearch(const QString& query, bool push = true, bool lucky = false);
    void navigateTo(const QUrl& url, bool push = true);
    void loadWebPage(const QUrl& url);
    void reloadCurrent();
    void goBack();
    void goForward();
    void cancelPageLoad();

    void refreshChrome();
    void updateAddressBar();
    void updateStar();
    void updateBookmarksBar();
    void toggleBookmark();
    void openBookmarksDialog();
    void openHistoryDialog();
    void openCurrentInBrowser();
    void handleAddressEntered();

    void showSearchLoading();
    void showSearchResults();
    void showSearchError(const QString& message);
    void showWebLoading(const QUrl& url);
    void showWebError(const QUrl& url, const QString& message);

    PageState* currentState();
    QString currentBookmarkUrl() const;
    QString currentTitle() const;
    QString extractTitle(const QString& html) const;

    Store store_;
    SearchClient* searchClient_ = nullptr;
    QNetworkAccessManager* net_ = nullptr;
    QNetworkReply* pageReply_ = nullptr;
    quint64 navToken_ = 0;
    bool luckyPending_ = false;

    QList<PageState> pages_;
    int pageIndex_ = -1;

    QWidget* toolbar_ = nullptr;
    QWidget* bookmarksBar_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    QWidget* homePage_ = nullptr;
    QWidget* resultsPage_ = nullptr;
    QWidget* resultsColumn_ = nullptr;
    QVBoxLayout* resultsLayout_ = nullptr;
    QTextBrowser* pageView_ = nullptr;

    QLineEdit* homeSearch_ = nullptr;
    QLineEdit* addressBar_ = nullptr;
    QToolButton* backButton_ = nullptr;
    QToolButton* forwardButton_ = nullptr;
    QToolButton* reloadButton_ = nullptr;
    QToolButton* homeButton_ = nullptr;
    QToolButton* starButton_ = nullptr;
    QToolButton* menuButton_ = nullptr;
};
