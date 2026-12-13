#include "MainWindow.h"

#include "Icons.h"

#include <QAction>
#include <QApplication>
#include <QDesktopServices>
#include <QDialog>
#include <QEvent>
#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QShortcut>
#include <QStackedWidget>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTimer>
#include <QToolButton>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QWidget>

#include <functional>

namespace {

constexpr const char* kUserAgent =
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/126.0.0.0 Safari/537.36";

void clearLayout(QLayout* layout)
{
    while (QLayoutItem* item = layout->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        } else if (QLayout* child = item->layout()) {
            clearLayout(child);
            child->deleteLater();
        }
        delete item;
    }
}

bool looksLikeUrl(const QString& text)
{
    if (text.contains(QRegularExpression(QStringLiteral("\\s"))))
        return false;
    if (text.startsWith(QLatin1String("http://"))
        || text.startsWith(QLatin1String("https://")))
        return true;

    static const QRegularExpression domain(
        QStringLiteral(R"(^[^\s/]+\.[A-Za-z]{2,}(:\d+)?(/.*)?$)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression localhost(
        QStringLiteral(R"(^localhost(:\d+)?(/.*)?$)"),
        QRegularExpression::CaseInsensitiveOption);
    return domain.match(text).hasMatch() || localhost.match(text).hasMatch();
}

QString prettyUrl(const QUrl& url)
{
    QString text = url.host();
    const QString path = url.path();
    if (!path.isEmpty() && path != QLatin1String("/"))
        text += QStringLiteral(" \u203a ") + path.mid(1);
    if (url.hasQuery())
        text += QStringLiteral("?") + url.query(QUrl::FullyDecoded);
    if (text.size() > 96)
        text = text.left(95) + QStringLiteral("\u2026");
    return text;
}

QString elideTitle(const QString& title)
{
    return title.size() > 34 ? title.left(33) + QStringLiteral("\u2026") : title;
}

void setViewHtml(QTextBrowser* view, const QString& html, const QUrl& base)
{
    view->document()->setBaseUrl(base);
    view->setHtml(html);
}

QString htmlPage(const QString& body)
{
    return QStringLiteral(
               "<html><body style=\"font-family:'Segoe UI',Arial,sans-serif; "
               "font-size:14px; color:#202124; margin:0;\">%1</body></html>")
        .arg(body);
}

class BookmarksDialog : public QDialog {
public:
    BookmarksDialog(Store& store, QWidget* parent,
                    std::function<void(const QUrl&)> openUrl,
                    std::function<void()> changed)
        : QDialog(parent)
        , store_(store)
        , openUrl_(std::move(openUrl))
        , changed_(std::move(changed))
    {
        setWindowTitle(QStringLiteral("Bookmarks"));
        resize(640, 500);

        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(22, 20, 22, 18);
        root->setSpacing(12);

        auto* heading = new QLabel(QStringLiteral("Bookmarks"), this);
        heading->setObjectName(QStringLiteral("dialogTitle"));
        root->addWidget(heading);

        filter_ = new QLineEdit(this);
        filter_->setPlaceholderText(QStringLiteral("Search bookmarks"));
        root->addWidget(filter_);

        list_ = new QListWidget(this);
        list_->setTextElideMode(Qt::ElideRight);
        list_->setAlternatingRowColors(false);
        root->addWidget(list_, 1);

        countLabel_ = new QLabel(this);
        countLabel_->setObjectName(QStringLiteral("mutedLabel"));
        root->addWidget(countLabel_);

        auto* buttons = new QHBoxLayout;
        buttons->setSpacing(8);
        auto* deleteButton = new QPushButton(QStringLiteral("Delete"), this);
        auto* openButton = new QPushButton(QStringLiteral("Open"), this);
        openButton->setDefault(true);
        auto* closeButton = new QPushButton(QStringLiteral("Close"), this);
        buttons->addWidget(deleteButton);
        buttons->addStretch(1);
        buttons->addWidget(openButton);
        buttons->addWidget(closeButton);
        root->addLayout(buttons);

        connect(filter_, &QLineEdit::textChanged, this, [this] { rebuild(); });
        connect(list_, &QListWidget::itemDoubleClicked, this,
                [this](QListWidgetItem*) { openSelected(); });
        connect(openButton, &QPushButton::clicked, this, [this] { openSelected(); });
        connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
        connect(deleteButton, &QPushButton::clicked, this, [this] {
            QListWidgetItem* item = list_->currentItem();
            if (!item)
                return;
            store_.removeBookmark(item->data(Qt::UserRole).toString());
            rebuild();
            if (changed_)
                changed_();
        });

        rebuild();
        filter_->setFocus();
    }

private:
    void rebuild()
    {
        list_->clear();
        const QString needle = filter_->text().trimmed();
        int visible = 0;
        for (const Bookmark& bookmark : store_.bookmarks()) {
            if (!needle.isEmpty()
                && !bookmark.title.contains(needle, Qt::CaseInsensitive)
                && !bookmark.url.contains(needle, Qt::CaseInsensitive))
                continue;

            auto* item = new QListWidgetItem(
                bookmark.title + QStringLiteral("\n") + bookmark.url, list_);
            item->setData(Qt::UserRole, bookmark.url);
            item->setToolTip(bookmark.url);
            item->setSizeHint(QSize(0, 50));
            ++visible;
        }
        countLabel_->setText(visible == 1 ? QStringLiteral("1 bookmark")
                                         : QStringLiteral("%1 bookmarks").arg(visible));
    }

    void openSelected()
    {
        QListWidgetItem* item = list_->currentItem();
        if (!item)
            return;
        const QUrl url(item->data(Qt::UserRole).toString());
        accept();
        if (openUrl_)
            openUrl_(url);
    }

    Store& store_;
    std::function<void(const QUrl&)> openUrl_;
    std::function<void()> changed_;
    QLineEdit* filter_ = nullptr;
    QListWidget* list_ = nullptr;
    QLabel* countLabel_ = nullptr;
};

class HistoryDialog : public QDialog {
public:
    HistoryDialog(Store& store, QWidget* parent,
                  std::function<void(const QUrl&)> openUrl)
        : QDialog(parent)
        , store_(store)
        , openUrl_(std::move(openUrl))
    {
        setWindowTitle(QStringLiteral("History"));
        resize(700, 540);

        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(22, 20, 22, 18);
        root->setSpacing(12);

        auto* heading = new QLabel(QStringLiteral("History"), this);
        heading->setObjectName(QStringLiteral("dialogTitle"));
        root->addWidget(heading);

        filter_ = new QLineEdit(this);
        filter_->setPlaceholderText(QStringLiteral("Search history"));
        root->addWidget(filter_);

        list_ = new QListWidget(this);
        list_->setTextElideMode(Qt::ElideRight);
        list_->setAlternatingRowColors(false);
        root->addWidget(list_, 1);

        countLabel_ = new QLabel(this);
        countLabel_->setObjectName(QStringLiteral("mutedLabel"));
        root->addWidget(countLabel_);

        auto* buttons = new QHBoxLayout;
        buttons->setSpacing(8);
        auto* clearButton = new QPushButton(QStringLiteral("Clear all"), this);
        auto* deleteButton = new QPushButton(QStringLiteral("Delete"), this);
        auto* openButton = new QPushButton(QStringLiteral("Open"), this);
        openButton->setDefault(true);
        auto* closeButton = new QPushButton(QStringLiteral("Close"), this);
        buttons->addWidget(clearButton);
        buttons->addWidget(deleteButton);
        buttons->addStretch(1);
        buttons->addWidget(openButton);
        buttons->addWidget(closeButton);
        root->addLayout(buttons);

        connect(filter_, &QLineEdit::textChanged, this, [this] { rebuild(); });
        connect(list_, &QListWidget::itemDoubleClicked, this,
                [this](QListWidgetItem*) { openSelected(); });
        connect(openButton, &QPushButton::clicked, this, [this] { openSelected(); });
        connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
        connect(deleteButton, &QPushButton::clicked, this, [this] {
            QListWidgetItem* item = list_->currentItem();
            if (!item)
                return;
            store_.removeHistoryAt(item->data(Qt::UserRole + 1).toInt());
            rebuild();
        });
        connect(clearButton, &QPushButton::clicked, this, [this] {
            if (store_.history().isEmpty())
                return;
            const auto answer = QMessageBox::question(
                this, QStringLiteral("Clear history"),
                QStringLiteral("Delete all browsing history? This cannot be undone."),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (answer == QMessageBox::Yes) {
                store_.clearHistory();
                rebuild();
            }
        });

        rebuild();
        filter_->setFocus();
    }

private:
    void rebuild()
    {
        list_->clear();
        const QString needle = filter_->text().trimmed();
        int visible = 0;
        const QList<HistoryEntry>& entries = store_.history();
        for (int i = 0; i < entries.size(); ++i) {
            const HistoryEntry& entry = entries.at(i);
            if (!needle.isEmpty()
                && !entry.title.contains(needle, Qt::CaseInsensitive)
                && !entry.url.contains(needle, Qt::CaseInsensitive))
                continue;

            const QString when = QLocale().toString(entry.visited, QLocale::ShortFormat);
            auto* item = new QListWidgetItem(
                entry.title + QStringLiteral("\n") + entry.url + QStringLiteral("  \u00b7  ")
                    + when,
                list_);
            item->setData(Qt::UserRole, entry.url);
            item->setData(Qt::UserRole + 1, i);
            item->setToolTip(entry.url);
            item->setSizeHint(QSize(0, 52));
            ++visible;
        }
        countLabel_->setText(visible == 1 ? QStringLiteral("1 visit")
                                         : QStringLiteral("%1 visits").arg(visible));
    }

    void openSelected()
    {
        QListWidgetItem* item = list_->currentItem();
        if (!item)
            return;
        const QUrl url(item->data(Qt::UserRole).toString());
        accept();
        if (openUrl_)
            openUrl_(url);
    }

    Store& store_;
    std::function<void(const QUrl&)> openUrl_;
    QLineEdit* filter_ = nullptr;
    QListWidget* list_ = nullptr;
    QLabel* countLabel_ = nullptr;
};

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , searchClient_(new SearchClient(this))
    , net_(new QNetworkAccessManager(this))
{
    setWindowTitle(QStringLiteral("67 Browser"));
    resize(1120, 760);
    setMinimumSize(760, 520);

    buildUi();
    updateBookmarksBar();
    showHome(false);

    auto* focusBar = new QShortcut(QKeySequence(QStringLiteral("Ctrl+L")), this);
    connect(focusBar, &QShortcut::activated, this, [this] {
        addressBar_->setFocus();
        addressBar_->selectAll();
    });

    auto* bookmarkShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+D")), this);
    connect(bookmarkShortcut, &QShortcut::activated, this, [this] { toggleBookmark(); });

    auto* historyShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+H")), this);
    connect(historyShortcut, &QShortcut::activated, this, [this] { openHistoryDialog(); });

    auto* reloadShortcut = new QShortcut(QKeySequence::Refresh, this);
    connect(reloadShortcut, &QShortcut::activated, this, [this] { reloadCurrent(); });

    auto* backShortcut = new QShortcut(QKeySequence(QStringLiteral("Alt+Left")), this);
    connect(backShortcut, &QShortcut::activated, this, [this] { goBack(); });

    auto* forwardShortcut = new QShortcut(QKeySequence(QStringLiteral("Alt+Right")), this);
    connect(forwardShortcut, &QShortcut::activated, this, [this] { goForward(); });
}

MainWindow::~MainWindow() = default;

void MainWindow::buildUi()
{
    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    buildToolbar();
    root->addWidget(toolbar_);

    bookmarksBar_ = new QWidget(central);
    bookmarksBar_->setObjectName(QStringLiteral("bookmarksBar"));
    bookmarksBar_->setFixedHeight(34);
    auto* bookmarkLayout = new QHBoxLayout(bookmarksBar_);
    bookmarkLayout->setContentsMargins(10, 0, 10, 0);
    bookmarkLayout->setSpacing(2);
    root->addWidget(bookmarksBar_);

    stack_ = new QStackedWidget(central);
    buildHomePage();
    buildResultsPage();

    pageView_ = new QTextBrowser(stack_);
    pageView_->setObjectName(QStringLiteral("pageView"));
    pageView_->setFrameShape(QFrame::NoFrame);
    pageView_->setOpenLinks(false);
    pageView_->document()->setDocumentMargin(28);
    pageView_->setOpenExternalLinks(false);
    connect(pageView_, &QTextBrowser::anchorClicked, this, [this](const QUrl& url) {
        navigateTo(url);
    });

    stack_->addWidget(homePage_);
    stack_->addWidget(resultsPage_);
    stack_->addWidget(pageView_);
    root->addWidget(stack_, 1);

    setCentralWidget(central);

            connect(searchClient_, &SearchClient::finished, this,
            [this](const QString& query, const QList<SearchResult>& results) {
                PageState* state = currentState();
                if (!state || state->kind != PageState::Search || state->query != query)
                    return;
                const bool lucky = luckyPending_;
                luckyPending_ = false;
                state->results = results;
                state->loaded = true;
                if (lucky && !results.isEmpty()) {
                    navigateTo(QUrl(results.first().url));
                    return;
                }
                showSearchResults();
                refreshChrome();
                store_.recordVisit(state->title, state->url.toString());
            });

    connect(searchClient_, &SearchClient::failed, this,
            [this](const QString& query, const QString& message) {
                PageState* state = currentState();
                if (!state || state->kind != PageState::Search || state->query != query)
                    return;
                luckyPending_ = false;
                state->results.clear();
                state->loaded = true;
                showSearchError(message);
            });

    connect(net_, &QNetworkAccessManager::finished, this, [](QNetworkReply* reply) {
        reply->deleteLater();
    });
}

void MainWindow::buildToolbar()
{
    toolbar_ = new QWidget(this);
    toolbar_->setObjectName(QStringLiteral("toolbar"));
    auto* layout = new QHBoxLayout(toolbar_);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(2);

    auto makeNavButton = [this](const QIcon& icon, const QString& tip) {
        auto* button = new QToolButton(toolbar_);
        button->setObjectName(QStringLiteral("navButton"));
        button->setIcon(icon);
        button->setIconSize(QSize(20, 20));
        button->setToolTip(tip);
        button->setCursor(Qt::PointingHandCursor);
        button->setFixedSize(34, 34);
        return button;
    };

    backButton_ = makeNavButton(Icons::back(), QStringLiteral("Back (Alt+Left)"));
    forwardButton_ = makeNavButton(Icons::forward(), QStringLiteral("Forward (Alt+Right)"));
    reloadButton_ = makeNavButton(Icons::reload(), QStringLiteral("Reload (Ctrl+R)"));
    homeButton_ = makeNavButton(Icons::home(), QStringLiteral("Home"));
    layout->addWidget(backButton_);
    layout->addWidget(forwardButton_);
    layout->addWidget(reloadButton_);
    layout->addWidget(homeButton_);
    layout->addSpacing(6);

    addressBar_ = new QLineEdit(toolbar_);
    addressBar_->setObjectName(QStringLiteral("addressBar"));
    addressBar_->setPlaceholderText(QStringLiteral("Search 67 or type a URL"));
    addressBar_->setClearButtonEnabled(false);
    addressBar_->setFixedHeight(34);
    addressBar_->installEventFilter(this);
    layout->addWidget(addressBar_, 1);
    layout->addSpacing(4);

    starButton_ = new QToolButton(toolbar_);
    starButton_->setObjectName(QStringLiteral("starButton"));
    starButton_->setIcon(Icons::star(false));
    starButton_->setIconSize(QSize(20, 20));
    starButton_->setFixedSize(34, 34);
    starButton_->setCursor(Qt::PointingHandCursor);
    starButton_->setToolTip(QStringLiteral("Bookmark this page (Ctrl+D)"));
    layout->addWidget(starButton_);

    auto* bookmarksButton = new QToolButton(toolbar_);
    bookmarksButton->setObjectName(QStringLiteral("textButton"));
    bookmarksButton->setText(QStringLiteral("Bookmarks"));
    bookmarksButton->setCursor(Qt::PointingHandCursor);
    bookmarksButton->setToolTip(QStringLiteral("Manage bookmarks"));
    layout->addWidget(bookmarksButton);

    auto* historyButton = new QToolButton(toolbar_);
    historyButton->setObjectName(QStringLiteral("textButton"));
    historyButton->setText(QStringLiteral("History"));
    historyButton->setCursor(Qt::PointingHandCursor);
    historyButton->setToolTip(QStringLiteral("Browsing history (Ctrl+H)"));
    layout->addWidget(historyButton);

    menuButton_ = makeNavButton(Icons::menu(), QStringLiteral("More"));
    layout->addWidget(menuButton_);

    connect(backButton_, &QToolButton::clicked, this, [this] { goBack(); });
    connect(forwardButton_, &QToolButton::clicked, this, [this] { goForward(); });
    connect(reloadButton_, &QToolButton::clicked, this, [this] { reloadCurrent(); });
    connect(homeButton_, &QToolButton::clicked, this, [this] { showHome(true); });
    connect(starButton_, &QToolButton::clicked, this, [this] { toggleBookmark(); });
    connect(bookmarksButton, &QToolButton::clicked, this,
            [this] { openBookmarksDialog(); });
    connect(historyButton, &QToolButton::clicked, this, [this] { openHistoryDialog(); });
    connect(addressBar_, &QLineEdit::returnPressed, this,
            [this] { handleAddressEntered(); });

    connect(menuButton_, &QToolButton::clicked, this, [this] {
        QMenu menu;
        QAction* newSearch = menu.addAction(QStringLiteral("New search"));
        QAction* bookmarks = menu.addAction(QStringLiteral("Bookmarks"));
        QAction* history = menu.addAction(QStringLiteral("History"));
        menu.addSeparator();
        QAction* external = menu.addAction(QStringLiteral("Open in default browser"));
        PageState* state = currentState();
        external->setEnabled(state && state->kind != PageState::Home);

        connect(newSearch, &QAction::triggered, this, [this] {
            showHome(true);
            homeSearch_->setFocus();
        });
        connect(bookmarks, &QAction::triggered, this, [this] {
            openBookmarksDialog();
        });
        connect(history, &QAction::triggered, this, [this] { openHistoryDialog(); });
        connect(external, &QAction::triggered, this, [this] { openCurrentInBrowser(); });

        menu.exec(menuButton_->mapToGlobal(QPoint(0, menuButton_->height() + 4)));
    });
}

void MainWindow::buildHomePage()
{
    homePage_ = new QWidget(stack_);
    homePage_->setObjectName(QStringLiteral("homePage"));

    auto* layout = new QVBoxLayout(homePage_);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(0);
    layout->addStretch(3);

    auto* logo = new QLabel(homePage_);
    logo->setTextFormat(Qt::RichText);
    logo->setAlignment(Qt::AlignCenter);
    logo->setText(QStringLiteral(
        "<span style=\"font-family:'Segoe UI','Noto Sans',Arial;font-weight:600;"
        "font-size:66px;letter-spacing:-3px;\">"
        "<span style=\"color:#4285F4;\">6</span>"
        "<span style=\"color:#EA4335;\">7</span>"
        "<span style=\"color:#FBBC05;\">B</span>"
        "<span style=\"color:#4285F4;\">r</span>"
        "<span style=\"color:#34A853;\">o</span>"
        "<span style=\"color:#EA4335;\">w</span>"
        "<span style=\"color:#FBBC05;\">s</span>"
        "<span style=\"color:#4285F4;\">e</span>"
        "<span style=\"color:#34A853;\">r</span>"
        "</span>"));
    layout->addWidget(logo, 0, Qt::AlignHCenter);
    layout->addSpacing(30);

    homeSearch_ = new QLineEdit(homePage_);
    homeSearch_->setObjectName(QStringLiteral("homeSearch"));
    homeSearch_->setPlaceholderText(QStringLiteral("Search 67 or type a URL"));
    homeSearch_->setFixedWidth(560);
    homeSearch_->setFixedHeight(48);
    homeSearch_->addAction(Icons::search(), QLineEdit::LeadingPosition);
    homeSearch_->installEventFilter(this);

    auto* searchRow = new QHBoxLayout;
    searchRow->addStretch(1);
    searchRow->addWidget(homeSearch_);
    searchRow->addStretch(1);
    layout->addLayout(searchRow);
    layout->addSpacing(28);

    auto* searchButton = new QPushButton(QStringLiteral("67 Search"), homePage_);
    searchButton->setObjectName(QStringLiteral("googleButton"));
    searchButton->setCursor(Qt::PointingHandCursor);
    auto* luckyButton = new QPushButton(QStringLiteral("I'm Feeling 67"), homePage_);
    luckyButton->setObjectName(QStringLiteral("googleButton"));
    luckyButton->setCursor(Qt::PointingHandCursor);

    auto* buttonRow = new QHBoxLayout;
    buttonRow->setSpacing(12);
    buttonRow->addStretch(1);
    buttonRow->addWidget(searchButton);
    buttonRow->addWidget(luckyButton);
    buttonRow->addStretch(1);
    layout->addLayout(buttonRow);
    layout->addStretch(4);

    connect(homeSearch_, &QLineEdit::returnPressed, this, [this] {
        runSearch(homeSearch_->text());
    });
    connect(searchButton, &QPushButton::clicked, this, [this] {
        runSearch(homeSearch_->text());
    });
    connect(luckyButton, &QPushButton::clicked, this, [this] {
        runSearch(homeSearch_->text(), true, true);
    });

    auto* hint = new QLabel(QStringLiteral("Search powered by DuckDuckGo"), homePage_);
    hint->setAlignment(Qt::AlignCenter);
    hint->setStyleSheet(QStringLiteral("color:#9aa0a6;font-size:11px;"));
    layout->addWidget(hint);
}

void MainWindow::buildResultsPage()
{
    resultsPage_ = new QWidget(stack_);
    resultsPage_->setStyleSheet(QStringLiteral("background:#ffffff;"));

    auto* pageLayout = new QVBoxLayout(resultsPage_);
    pageLayout->setContentsMargins(0, 0, 0, 0);
    pageLayout->setSpacing(0);

    auto* scroll = new QScrollArea(resultsPage_);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* host = new QWidget;
    auto* hostLayout = new QVBoxLayout(host);
    hostLayout->setContentsMargins(16, 22, 16, 40);
    hostLayout->setSpacing(0);

    auto* centerRow = new QHBoxLayout;
    centerRow->addStretch(1);

    resultsColumn_ = new QWidget(host);
    resultsColumn_->setFixedWidth(652);
    resultsLayout_ = new QVBoxLayout(resultsColumn_);
    resultsLayout_->setContentsMargins(0, 0, 0, 0);
    resultsLayout_->setSpacing(0);
    resultsLayout_->setAlignment(Qt::AlignTop);

    centerRow->addWidget(resultsColumn_);
    centerRow->addStretch(1);
    hostLayout->addLayout(centerRow);
    hostLayout->addStretch(1);

    scroll->setWidget(host);
    pageLayout->addWidget(scroll);
}

void MainWindow::showHome(bool push)
{
    if (pageIndex_ >= 0 && pages_.at(pageIndex_).kind == PageState::Home && push) {
        stack_->setCurrentWidget(homePage_);
        refreshChrome();
        homeSearch_->setFocus();
        return;
    }

    PageState state;
    state.kind = PageState::Home;
    state.title = QStringLiteral("67 Browser");

    if (pageIndex_ < 0) {
        pages_.append(state);
        pageIndex_ = 0;
    } else if (push) {
        pushState(state);
    } else {
        pages_.clear();
        pages_.append(state);
        pageIndex_ = 0;
    }

    stack_->setCurrentWidget(homePage_);
    homeSearch_->clear();
    refreshChrome();
    homeSearch_->setFocus();
}

void MainWindow::pushState(const PageState& state)
{
    if (pageIndex_ + 1 < pages_.size())
        pages_.erase(pages_.begin() + pageIndex_ + 1, pages_.end());

    pages_.append(state);
    pageIndex_ = pages_.size() - 1;

    if (pages_.size() > 60) {
        const int drop = pages_.size() - 60;
        pages_.erase(pages_.begin(), pages_.begin() + drop);
        pageIndex_ -= drop;
    }
}

void MainWindow::showState(int index)
{
    if (index < 0 || index >= pages_.size())
        return;

    pageIndex_ = index;
    cancelPageLoad();
    PageState& state = pages_[index];

    switch (state.kind) {
    case PageState::Home:
        stack_->setCurrentWidget(homePage_);
        break;
    case PageState::Search:
        stack_->setCurrentWidget(resultsPage_);
        if (state.loaded) {
            showSearchResults();
        } else {
            showSearchLoading();
            searchClient_->search(state.query);
        }
        break;
    case PageState::Web:
        stack_->setCurrentWidget(pageView_);
        if (state.html.isEmpty()) {
            showWebLoading(state.url);
            loadWebPage(state.url);
        } else {
            setViewHtml(pageView_, state.html, state.url);
        }
        break;
    }

    refreshChrome();
}

void MainWindow::runSearch(const QString& rawQuery, bool push, bool lucky)
{
    const QString query = rawQuery.trimmed();
    if (query.isEmpty()) {
        homeSearch_->setFocus();
        return;
    }

    luckyPending_ = lucky;
    cancelPageLoad();

    PageState state;
    state.kind = PageState::Search;
    state.query = query;
    state.url = SearchClient::searchUrl(query);
    state.title = QStringLiteral("67 Search: ") + query;

    if (push || pageIndex_ < 0)
        pushState(state);
    else
        pages_[pageIndex_] = state;

    stack_->setCurrentWidget(resultsPage_);
    showSearchLoading();
    refreshChrome();
    searchClient_->search(query);
}

void MainWindow::navigateTo(const QUrl& rawUrl, bool push)
{
    QUrl url = rawUrl;
    if (url.scheme().isEmpty())
        url = QUrl::fromUserInput(url.toString());
    if (!url.isValid())
        return;

    if (url.scheme() != QLatin1String("http") && url.scheme() != QLatin1String("https")) {
        QDesktopServices::openUrl(url);
        return;
    }

    if (url.host().endsWith(QLatin1String("duckduckgo.com"))) {
        const QUrlQuery params(url);
        if (params.hasQueryItem(QStringLiteral("q"))) {
            runSearch(params.queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded),
                      push);
            return;
        }
    }

    cancelPageLoad();

    PageState state;
    state.kind = PageState::Web;
    state.url = url;
    state.title = url.host();

    if (push || pageIndex_ < 0)
        pushState(state);
    else
        pages_[pageIndex_] = state;

    stack_->setCurrentWidget(pageView_);
    showWebLoading(url);
    refreshChrome();
    loadWebPage(url);
}

void MainWindow::loadWebPage(const QUrl& url)
{
    cancelPageLoad();
    const quint64 token = ++navToken_;

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    request.setRawHeader("Accept", "text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8");
    request.setRawHeader("Accept-Language", "en-US,en;q=0.9");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(20000);

    QNetworkReply* reply = net_->get(request);
    pageReply_ = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply, token, url] {
        if (pageReply_ == reply)
            pageReply_ = nullptr;
        if (token != navToken_)
            return;

        PageState* state = currentState();
        if (!state || state->kind != PageState::Web || state->url != url)
            return;

        const QUrl finalUrl = reply->url();
        const QByteArray body = reply->readAll();
        const int status =
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        if ((reply->error() != QNetworkReply::NoError || (status != 0 && status >= 400))
            && body.isEmpty()) {
            showWebError(finalUrl, reply->errorString());
            return;
        }

        const QString html = QString::fromUtf8(body);
        QString title = extractTitle(html);
        if (title.isEmpty())
            title = finalUrl.host();

        state->url = finalUrl;
        state->title = title;
        state->html = html;

        setViewHtml(pageView_, html, finalUrl);
        refreshChrome();
        store_.recordVisit(title, finalUrl.toString());
    });
}

void MainWindow::cancelPageLoad()
{
    ++navToken_;
    if (!pageReply_)
        return;
    disconnect(pageReply_, nullptr, this, nullptr);
    pageReply_->abort();
    pageReply_->deleteLater();
    pageReply_ = nullptr;
}

void MainWindow::reloadCurrent()
{
    PageState* state = currentState();
    if (!state || state->kind == PageState::Home)
        return;

    cancelPageLoad();

    if (state->kind == PageState::Search) {
        state->results.clear();
        state->loaded = false;
        stack_->setCurrentWidget(resultsPage_);
        showSearchLoading();
        refreshChrome();
        searchClient_->search(state->query);
    } else {
        state->html.clear();
        stack_->setCurrentWidget(pageView_);
        showWebLoading(state->url);
        loadWebPage(state->url);
        refreshChrome();
    }
}

void MainWindow::goBack()
{
    if (pageIndex_ > 0)
        showState(pageIndex_ - 1);
}

void MainWindow::goForward()
{
    if (pageIndex_ >= 0 && pageIndex_ + 1 < pages_.size())
        showState(pageIndex_ + 1);
}

void MainWindow::refreshChrome()
{
    PageState* state = currentState();
    updateAddressBar();

    backButton_->setEnabled(pageIndex_ > 0);
    forwardButton_->setEnabled(pageIndex_ >= 0 && pageIndex_ + 1 < pages_.size());
    reloadButton_->setEnabled(state && state->kind != PageState::Home);

    updateStar();

    if (state && state->kind == PageState::Home)
        setWindowTitle(QStringLiteral("67 Browser"));
    else if (state && state->kind == PageState::Search)
        setWindowTitle(state->query + QStringLiteral(" - 67 Browser"));
    else if (state && !state->title.isEmpty())
        setWindowTitle(state->title + QStringLiteral(" - 67 Browser"));
    else
        setWindowTitle(QStringLiteral("67 Browser"));
}

void MainWindow::updateAddressBar()
{
    PageState* state = currentState();
    if (!state) {
        addressBar_->clear();
        return;
    }

    if (state->kind == PageState::Home) {
        addressBar_->clear();
    } else if (state->kind == PageState::Search) {
        addressBar_->setText(state->query);
        addressBar_->setCursorPosition(0);
    } else {
        addressBar_->setText(state->url.toString());
        addressBar_->setCursorPosition(0);
    }
}

void MainWindow::updateStar()
{
    PageState* state = currentState();
    const bool usable = state && state->kind != PageState::Home;
    const bool bookmarked = usable && store_.isBookmarked(currentBookmarkUrl());

    starButton_->setEnabled(usable);
    starButton_->setIcon(Icons::star(bookmarked));
    starButton_->setToolTip(bookmarked
                                ? QStringLiteral("Remove bookmark (Ctrl+D)")
                                : QStringLiteral("Bookmark this page (Ctrl+D)"));
}

void MainWindow::updateBookmarksBar()
{
    auto* layout = qobject_cast<QHBoxLayout*>(bookmarksBar_->layout());
    if (!layout)
        return;

    clearLayout(layout);

    if (store_.bookmarks().isEmpty()) {
        bookmarksBar_->hide();
        return;
    }

    for (const Bookmark& bookmark : store_.bookmarks()) {
        auto* chip = new QToolButton(bookmarksBar_);
        chip->setObjectName(QStringLiteral("bookmarkChip"));
        chip->setText(elideTitle(bookmark.title));
        chip->setToolTip(bookmark.title + QStringLiteral("\n") + bookmark.url);
        chip->setCursor(Qt::PointingHandCursor);
        chip->setAutoRaise(true);
        connect(chip, &QToolButton::clicked, this, [this, bookmark] {
            navigateTo(QUrl(bookmark.url));
        });
        layout->addWidget(chip);
    }

    layout->addStretch(1);
    bookmarksBar_->show();
}

void MainWindow::toggleBookmark()
{
    PageState* state = currentState();
    if (!state || state->kind == PageState::Home)
        return;

    const QString url = currentBookmarkUrl();
    if (url.isEmpty())
        return;

    if (store_.isBookmarked(url)) {
        store_.removeBookmark(url);
    } else {
        QString title;
        if (state->kind == PageState::Search)
            title = QStringLiteral("67 Search: ") + state->query;
        else
            title = state->title.isEmpty() ? state->url.toString() : state->title;
        store_.addBookmark(title, url);
    }

    updateStar();
    updateBookmarksBar();
}

void MainWindow::openBookmarksDialog()
{
    BookmarksDialog dialog(
        store_, this,
        [this](const QUrl& url) { navigateTo(url); },
        [this] {
            updateStar();
            updateBookmarksBar();
        });
    dialog.exec();
}

void MainWindow::openHistoryDialog()
{
    HistoryDialog dialog(store_, this, [this](const QUrl& url) { navigateTo(url); });
    dialog.exec();
}

void MainWindow::openCurrentInBrowser()
{
    PageState* state = currentState();
    if (!state || state->kind == PageState::Home) {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://duckduckgo.com/")));
        return;
    }
    QDesktopServices::openUrl(state->url);
}

void MainWindow::handleAddressEntered()
{
    const QString text = addressBar_->text().trimmed();
    if (text.isEmpty())
        return;

    addressBar_->clearFocus();

    if (looksLikeUrl(text)) {
        QUrl url = QUrl::fromUserInput(text);
        navigateTo(url);
    } else {
        runSearch(text);
    }
}

void MainWindow::showSearchLoading()
{
    clearLayout(resultsLayout_);
    resultsLayout_->addSpacing(54);

    auto* loading = new QLabel(QStringLiteral("Searching 67\u2026"), resultsColumn_);
    loading->setStyleSheet(QStringLiteral("color:#5f6368;font-size:15px;"));
    resultsLayout_->addWidget(loading);

    resultsLayout_->addStretch(1);
    stack_->setCurrentWidget(resultsPage_);
}

void MainWindow::showSearchResults()
{
    PageState* state = currentState();
    if (!state || state->kind != PageState::Search)
        return;

    clearLayout(resultsLayout_);
    resultsLayout_->addSpacing(4);

    if (state->results.isEmpty()) {
        auto* empty = new QLabel(
            QStringLiteral(
                "<div style=\"font-size:16px;color:#202124;\">Your search for <b>%1</b> "
                "did not match any documents.</div>"
                "<div style=\"font-size:14px;color:#5f6368;margin-top:14px;\">"
                "Try different words, or check your internet connection.</div>")
                .arg(state->query.toHtmlEscaped()),
            resultsColumn_);
        empty->setTextFormat(Qt::RichText);
        empty->setWordWrap(true);
        resultsLayout_->addWidget(empty);
        resultsLayout_->addStretch(1);
        return;
    }

    auto* count = new QLabel(
        state->results.size() == 1
            ? QStringLiteral("1 result")
            : QStringLiteral("%1 results").arg(state->results.size()),
        resultsColumn_);
    count->setStyleSheet(QStringLiteral("color:#70757a;font-size:13px;"));
    resultsLayout_->addWidget(count);
    resultsLayout_->addSpacing(18);

    for (const SearchResult& result : state->results) {
        auto* box = new QWidget(resultsColumn_);
        auto* boxLayout = new QVBoxLayout(box);
        boxLayout->setContentsMargins(0, 0, 0, 0);
        boxLayout->setSpacing(3);

        auto* title = new QLabel(box);
        title->setTextFormat(Qt::RichText);
        title->setOpenExternalLinks(false);
        title->setTextInteractionFlags(Qt::LinksAccessibleByMouse
                                       | Qt::LinksAccessibleByKeyboard);
        title->setWordWrap(true);
        title->setText(
            QStringLiteral("<a href=\"%1\" style=\"color:#1a0dab;text-decoration:none;\">%2</a>")
                .arg(result.url.toHtmlEscaped(), result.title.toHtmlEscaped()));
        title->setStyleSheet(QStringLiteral("font-size:20px;line-height:1.3;"));
        connect(title, &QLabel::linkActivated, this, [this](const QString& link) {
            navigateTo(QUrl(link));
        });
        boxLayout->addWidget(title);

        auto* address = new QLabel(prettyUrl(QUrl(result.url)), box);
        address->setTextFormat(Qt::PlainText);
        address->setStyleSheet(QStringLiteral("color:#006621;font-size:13px;"));
        boxLayout->addWidget(address);

        if (!result.snippet.isEmpty()) {
            auto* snippet = new QLabel(result.snippet, box);
            snippet->setTextFormat(Qt::PlainText);
            snippet->setWordWrap(true);
            snippet->setTextInteractionFlags(Qt::TextSelectableByMouse);
            snippet->setStyleSheet(QStringLiteral("color:#4d5156;font-size:14px;"));
            boxLayout->addWidget(snippet);
        }

        resultsLayout_->addWidget(box);
        resultsLayout_->addSpacing(26);
    }

    resultsLayout_->addStretch(1);
    stack_->setCurrentWidget(resultsPage_);
}

void MainWindow::showSearchError(const QString& message)
{
    PageState* state = currentState();
    if (!state)
        return;

    clearLayout(resultsLayout_);
    resultsLayout_->addSpacing(54);

    auto* heading = new QLabel(QStringLiteral("Search is unavailable"), resultsColumn_);
    heading->setStyleSheet(QStringLiteral("font-size:22px;color:#202124;"));
    resultsLayout_->addWidget(heading);
    resultsLayout_->addSpacing(10);

    auto* detail = new QLabel(
        message + QStringLiteral("\n\nCheck your internet connection and try again."),
        resultsColumn_);
    detail->setWordWrap(true);
    detail->setStyleSheet(QStringLiteral("color:#5f6368;font-size:14px;"));
    resultsLayout_->addWidget(detail);
    resultsLayout_->addSpacing(20);

    auto* row = new QHBoxLayout;
    row->setSpacing(10);
    auto* retry = new QPushButton(QStringLiteral("Try again"), resultsColumn_);
    auto* external = new QPushButton(QStringLiteral("Open DuckDuckGo"), resultsColumn_);
    row->addWidget(retry);
    row->addWidget(external);
    row->addStretch(1);
    resultsLayout_->addLayout(row);

    connect(retry, &QPushButton::clicked, this, [this] {
        PageState* current = currentState();
        if (current && current->kind == PageState::Search)
            reloadCurrent();
    });
    connect(external, &QPushButton::clicked, this, [this] {
        PageState* current = currentState();
        if (current && current->kind == PageState::Search)
            QDesktopServices::openUrl(current->url);
    });

    resultsLayout_->addStretch(1);
    stack_->setCurrentWidget(resultsPage_);
}

void MainWindow::showWebLoading(const QUrl& url)
{
    const QString body = QStringLiteral(
                             "<p style=\"color:#5f6368;font-size:15px;\">Loading\u2026</p>"
                             "<p style=\"color:#9aa0a6;font-size:12px;\">%1</p>")
                             .arg(url.toString().toHtmlEscaped());
    setViewHtml(pageView_, htmlPage(body), url);
    stack_->setCurrentWidget(pageView_);
}

void MainWindow::showWebError(const QUrl& url, const QString& message)
{
    PageState* state = currentState();
    if (!state)
        return;

    const QString body =
        QStringLiteral(
            "<div style=\"font-size:24px;color:#202124;margin-bottom:10px;\">"
            "Can't reach this page</div>"
            "<div style=\"font-size:14px;color:#5f6368;\">%1</div>"
            "<div style=\"font-size:13px;color:#5f6368;margin-top:18px;\">%2</div>"
            "<div style=\"font-size:13px;color:#5f6368;margin-top:20px;\">"
            "Check the address, your connection, or open the page in your browser. "
            "Some sites need JavaScript, which this viewer does not run.</div>")
            .arg(url.toString().toHtmlEscaped(), message.toHtmlEscaped());

    const QString html = htmlPage(body);
    state->title = QStringLiteral("Can't reach this page");
    state->html = html;
    state->url = url;

    setViewHtml(pageView_, html, url);
    stack_->setCurrentWidget(pageView_);
    refreshChrome();
}

MainWindow::PageState* MainWindow::currentState()
{
    if (pageIndex_ < 0 || pageIndex_ >= pages_.size())
        return nullptr;
    return &pages_[pageIndex_];
}

QString MainWindow::currentBookmarkUrl() const
{
    if (pageIndex_ < 0 || pageIndex_ >= pages_.size())
        return {};
    const PageState& state = pages_.at(pageIndex_);
    if (state.kind == PageState::Home)
        return {};
    if (state.kind == PageState::Search)
        return SearchClient::searchUrl(state.query).toString();
    return state.url.toString();
}

QString MainWindow::currentTitle() const
{
    if (pageIndex_ < 0 || pageIndex_ >= pages_.size())
        return QStringLiteral("67 Browser");
    const PageState& state = pages_.at(pageIndex_);
    if (state.kind == PageState::Home)
        return QStringLiteral("67 Browser");
    return state.title;
}

QString MainWindow::extractTitle(const QString& html) const
{
    static const QRegularExpression titleRegex(
        QStringLiteral("<title[^>]*>([\\s\\S]*?)</title>"),
        QRegularExpression::CaseInsensitiveOption
        | QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch match = titleRegex.match(html);
    if (!match.hasMatch())
        return {};

    QString title = QTextDocumentFragment::fromHtml(match.captured(1)).toPlainText().simplified();
    if (title.size() > 180)
        title = title.left(177) + QStringLiteral("\u2026");
    return title;
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == addressBar_) {
        if (event->type() == QEvent::FocusIn) {
            QTimer::singleShot(0, addressBar_, &QLineEdit::selectAll);
        } else if (event->type() == QEvent::KeyPress) {
            auto* keyEvent = static_cast<QKeyEvent*>(event);
            if (keyEvent->key() == Qt::Key_Escape) {
                updateAddressBar();
                addressBar_->clearFocus();
                return true;
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}
