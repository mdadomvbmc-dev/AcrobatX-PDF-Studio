#include "ui/MainWindow.h"

#include "app/Application.h"
#include "ui/SettingsDialog.h"
#include "ui/ToolsDialogs.h"
#include "utilities/PageGeometry.h"
#include "utilities/Paths.h"

#include <QAction>
#include <QActionGroup>
#include <QCloseEvent>
#include <QClipboard>
#include <QComboBox>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QInputDialog>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QSpinBox>
#include <QStatusBar>
#include <QToolBar>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace {

constexpr int MaxZoomPercent = 6400;
constexpr int MinZoomPercent = 25;

QString activeModeLabel(PdfView *view)
{
    if (!view)
        return QString();
    switch (view->viewMode()) {
    case geometry::ViewMode::SinglePage: return QObject::tr("Single page");
    case geometry::ViewMode::Continuous: return QObject::tr("Continuous");
    case geometry::ViewMode::TwoPages: return QObject::tr("Two pages");
    }
    return QString();
}

} // namespace

// ---------------------------------------------------------------------------
// Background full-document search
// ---------------------------------------------------------------------------
struct MainWindow::SearchTask : public QRunnable
{
    std::shared_ptr<pdf::Document> document;
    QPointer<MainWindow> window;
    QString needle;

    SearchTask(std::shared_ptr<pdf::Document> doc, QPointer<MainWindow> w, QString n)
        : document(std::move(doc)), window(std::move(w)), needle(std::move(n))
    {
        setAutoDelete(true);
    }

    void run() override
    {
        if (!document)
            return;
        const int pageCount = document->pageCount();
        std::vector<pdf::PageHit> hits;
        for (int page = 0; page < pageCount; ++page) {
            pdf::PageHit hit = document->searchPage(page, needle, 256);
            if (!hit.quads.empty())
                hits.push_back(std::move(hit));
            if (!window)
                return; // window closed: abort search
        }
        if (!window)
            return;
        QMetaObject::invokeMethod(window.data(), [window = this->window, hits]() {
            if (window)
                window->onSearchFinished(hits);
        }, Qt::QueuedConnection);
    }
};

MainWindow::MainWindow(Settings *settings, QWidget *parent)
    : QMainWindow(parent)
    , m_settings(settings)
    , m_printService(new PrintService(this))
{
    setWindowTitle(tr("AcrobatX PDF Studio"));
    setWindowIcon(QIcon(QStringLiteral(":/icons/app/acrobatx.ico")));
    setAcceptDrops(true);
    setDockNestingEnabled(false);

    m_statusLabel = new QLabel(tr("Ready"), this);
    m_modeLabel = new QLabel(this);
    statusBar()->addWidget(m_statusLabel, 1);
    statusBar()->addPermanentWidget(m_modeLabel);

    buildChrome();
    buildPanels();
    buildActions();
    buildMenus();
    buildToolbar();

    const QByteArray geometry = m_settings->windowGeometry();
    if (!geometry.isEmpty())
        restoreGeometry(geometry);
    else
        resize(1200, 800);

    updateWindowTitle();
    updateStatusBar();
}

MainWindow::~MainWindow() = default;

// ---------------------------------------------------------------------------
// Construction helpers
// ---------------------------------------------------------------------------
void MainWindow::buildChrome()
{
    m_tabs = new QTabWidget(this);
    m_tabs->setTabsClosable(true);
    m_tabs->setMovable(true);
    m_tabs->setDocumentMode(true);
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, &MainWindow::onCloseTab);
    connect(m_tabs, &QTabWidget::currentChanged, this, &MainWindow::onTabChanged);

    m_findBar = new FindBar(this);
    m_findBar->hide();
    connect(m_findBar, &FindBar::findRequested, this, &MainWindow::onFindRequested);
    connect(m_findBar, &FindBar::findNext, this, &MainWindow::onFindNext);
    connect(m_findBar, &FindBar::findPrevious, this, &MainWindow::onFindPrevious);
    connect(m_findBar, &FindBar::closed, this, [this] {
        m_findBar->hide();
        if (PdfView *view = currentView())
            view->setFocus();
    });

    m_presentationOverlay = new QLabel(m_tabs);
    m_presentationOverlay->setAlignment(Qt::AlignCenter);
    m_presentationOverlay->setStyleSheet(
        QStringLiteral("background: rgba(35, 35, 39, 190);"
                       "color: #f5f5f7; border-radius: 6px; padding: 4px 14px;"
                       "font-size: 13pt;"));
    m_presentationOverlay->hide();
    m_presentationOverlayTimer.setSingleShot(true);
    connect(&m_presentationOverlayTimer, &QTimer::timeout,
            m_presentationOverlay, &QLabel::hide);

    auto *centralLayout = new QVBoxLayout;
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);
    centralLayout->addWidget(m_tabs, 1);
    centralLayout->addWidget(m_findBar);

    auto *central = new QWidget(this);
    central->setLayout(centralLayout);
    setCentralWidget(central);
}

void MainWindow::buildPanels()
{
    m_thumbnails = new ThumbnailsPanel(this);
    m_outline = new OutlinePanel(this);
    m_searchResults = new QListWidget(this);
    m_searchResults->setFrameShape(QFrame::NoFrame);
    m_searchResults->setAlternatingRowColors(true);

    m_thumbnailsDock = new QDockWidget(tr("Page Thumbnails"), this);
    m_thumbnailsDock->setObjectName(QStringLiteral("thumbnailsDock"));
    m_thumbnailsDock->setWidget(m_thumbnails);
    addDockWidget(Qt::LeftDockWidgetArea, m_thumbnailsDock);

    m_outlineDock = new QDockWidget(tr("Bookmarks and Outline"), this);
    m_outlineDock->setObjectName(QStringLiteral("outlineDock"));
    m_outlineDock->setWidget(m_outline);
    addDockWidget(Qt::LeftDockWidgetArea, m_outlineDock);
    tabifyDockWidget(m_thumbnailsDock, m_outlineDock);
    m_thumbnailsDock->raise();

    m_searchDock = new QDockWidget(tr("Search Results"), this);
    m_searchDock->setObjectName(QStringLiteral("searchDock"));
    m_searchDock->setWidget(m_searchResults);
    addDockWidget(Qt::LeftDockWidgetArea, m_searchDock);
    tabifyDockWidget(m_outlineDock, m_searchDock);
    m_searchDock->hide();

    connect(m_thumbnails, &ThumbnailsPanel::pageSelected, this, [this](int page) {
        if (PdfView *view = currentView())
            view->goToPage(page);
    });
    connect(m_outline, &OutlinePanel::pageSelected, this, [this](int page) {
        if (PdfView *view = currentView())
            view->goToPage(page);
    });
    connect(m_searchResults, &QListWidget::itemClicked, this, &MainWindow::onSearchResultClicked);
}

void MainWindow::buildActions()
{
    m_actionSave = new QAction(tr("&Save"), this);
    m_actionSave->setShortcut(QKeySequence::Save);
    connect(m_actionSave, &QAction::triggered, this, &MainWindow::onSave);
    addAction(m_actionSave);

    m_actionPrint = new QAction(tr("&Print..."), this);
    m_actionPrint->setShortcut(QKeySequence::Print);
    connect(m_actionPrint, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            m_printService->printDocument(this, view->documentSharedPtr());
    });

    m_actionFindNext = new QAction(tr("Find &Next"), this);
    m_actionFindNext->setShortcut(QKeySequence::FindNext);
    connect(m_actionFindNext, &QAction::triggered, this, &MainWindow::onFindNext);

    m_actionFindPrevious = new QAction(tr("Find &Previous"), this);
    m_actionFindPrevious->setShortcut(QKeySequence::FindPrevious);
    connect(m_actionFindPrevious, &QAction::triggered, this, &MainWindow::onFindPrevious);

    m_actionHandTool = new QAction(tr("&Hand Tool"), this);
    m_actionHandTool->setCheckable(true);
    m_actionHandTool->setShortcut(tr("H"));
}

void MainWindow::buildMenus()
{
    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));
    QAction *open = fileMenu->addAction(tr("&Open..."));
    open->setShortcut(QKeySequence::Open);
    connect(open, &QAction::triggered, this, &MainWindow::onOpen);

    m_recentMenu = fileMenu->addMenu(tr("Open &Recent"));
    rebuildRecentMenu();

    fileMenu->addSeparator();
    fileMenu->addAction(m_actionSave);
    QAction *saveAs = fileMenu->addAction(tr("Save &As..."));
    connect(saveAs, &QAction::triggered, this, &MainWindow::onSaveAs);

    fileMenu->addSeparator();
    fileMenu->addAction(m_actionPrint);

    fileMenu->addSeparator();
    QAction *properties = fileMenu->addAction(tr("Document &Properties..."));
    connect(properties, &QAction::triggered, this, &MainWindow::showDocumentProperties);

    fileMenu->addSeparator();
    QAction *exit = fileMenu->addAction(tr("E&xit"));
    exit->setShortcut(QKeySequence::Quit);
    connect(exit, &QAction::triggered, this, &MainWindow::close);

    QMenu *editMenu = menuBar()->addMenu(tr("&Edit"));
    QAction *copy = editMenu->addAction(tr("&Copy"));
    copy->setShortcut(QKeySequence::Copy);
    connect(copy, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView()) {
            const QString text = view->selectedText();
            if (!text.isEmpty())
                QApplication::clipboard()->setText(text);
        }
    });
    QAction *selectAll = editMenu->addAction(tr("Select &All"));
    selectAll->setShortcut(QKeySequence::SelectAll);
    connect(selectAll, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            view->selectAllText();
    });

    QAction *find = editMenu->addAction(tr("&Find..."));
    find->setShortcut(QKeySequence::Find);
    connect(find, &QAction::triggered, this, [this] { m_findBar->focusInput(); });
    editMenu->addAction(m_actionFindNext);
    editMenu->addAction(m_actionFindPrevious);

    QMenu *viewMenu = menuBar()->addMenu(tr("&View"));
    QAction *zoomIn = viewMenu->addAction(tr("Zoom &In"));
    zoomIn->setShortcut(QKeySequence::ZoomIn);
    connect(zoomIn, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            view->zoomIn();
    });
    QAction *zoomOut = viewMenu->addAction(tr("Zoom &Out"));
    zoomOut->setShortcut(QKeySequence::ZoomOut);
    connect(zoomOut, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            view->zoomOut();
    });

    QAction *fitPage = viewMenu->addAction(tr("&Fit Page"));
    fitPage->setShortcut(tr("Ctrl+0"));
    connect(fitPage, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            view->fitPage();
    });
    QAction *fitWidth = viewMenu->addAction(tr("Fit &Width"));
    fitWidth->setShortcut(tr("Ctrl+1"));
    connect(fitWidth, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            view->fitWidth();
    });

    viewMenu->addSeparator();
    QAction *rotateCw = viewMenu->addAction(tr("Rotate &Clockwise"));
    rotateCw->setShortcut(tr("Ctrl+Shift+Plus"));
    connect(rotateCw, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            view->rotate(90);
    });
    QAction *rotateCcw = viewMenu->addAction(tr("Rotate &Counterclockwise"));
    rotateCcw->setShortcut(tr("Ctrl+Shift+Minus"));
    connect(rotateCcw, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            view->rotate(-90);
    });

    viewMenu->addSeparator();
    QActionGroup *modeGroup = new QActionGroup(this);
    auto addMode = [this, modeGroup, viewMenu](const QString &text, geometry::ViewMode mode) {
        QAction *action = viewMenu->addAction(text);
        action->setCheckable(true);
        action->setData(int(mode));
        modeGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, mode] {
            if (PdfView *view = currentView())
                view->setViewMode(mode);
            m_settings->setDefaultViewMode(int(mode));
        });
        return action;
    };
    QAction *singleMode = addMode(tr("&Single Page View"), geometry::ViewMode::SinglePage);
    QAction *continuousMode = addMode(tr("&Continuous Scroll"), geometry::ViewMode::Continuous);
    QAction *twoPageMode = addMode(tr("&Two Page View"), geometry::ViewMode::TwoPages);
    singleMode->setChecked(m_settings->defaultViewMode() == int(geometry::ViewMode::SinglePage));
    continuousMode->setChecked(m_settings->defaultViewMode() == int(geometry::ViewMode::Continuous));
    twoPageMode->setChecked(m_settings->defaultViewMode() == int(geometry::ViewMode::TwoPages));

    viewMenu->addSeparator();
    QAction *hand = viewMenu->addAction(tr("&Hand Tool"));
    hand->setCheckable(true);
    hand->setShortcut(tr("H"));
    connect(hand, &QAction::toggled, this, [this](bool checked) {
        m_actionHandTool->setChecked(checked);
        if (PdfView *view = currentView())
            view->setHandToolEnabled(checked);
    });

    QAction *fullScreen = viewMenu->addAction(tr("&Full Screen"));
    fullScreen->setShortcut(Qt::Key_F11);
    fullScreen->setCheckable(true);
    connect(fullScreen, &QAction::toggled, this, [this](bool on) {
        if (on)
            showFullScreen();
        else
            showNormal();
    });

    QAction *presentation = viewMenu->addAction(tr("&Presentation Mode"));
    presentation->setShortcut(tr("Ctrl+L"));
    connect(presentation, &QAction::triggered, this, &MainWindow::togglePresentationMode);

    QMenu *documentMenu = menuBar()->addMenu(tr("&Document"));
    QAction *merge = documentMenu->addAction(tr("&Merge PDF Files..."));
    connect(merge, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            ToolsDialogs::mergePdfFiles(this, view->documentSharedPtr());
    });
    QAction *split = documentMenu->addAction(tr("S&plit PDF File..."));
    connect(split, &QAction::triggered, this, [this] { ToolsDialogs::splitPdfFile(this); });
    QAction *extract = documentMenu->addAction(tr("E&xtract Pages..."));
    connect(extract, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            ToolsDialogs::extractPages(this, view->documentSharedPtr());
    });
    QAction *exportImages = documentMenu->addAction(tr("Export Pages to &Images..."));
    connect(exportImages, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            ToolsDialogs::exportPagesToImages(this, view->documentSharedPtr());
    });
    QAction *imagesToPdf = documentMenu->addAction(tr("Convert &Images to PDF..."));
    connect(imagesToPdf, &QAction::triggered, this, [this] { ToolsDialogs::imagesToPdf(this); });

    documentMenu->addSeparator();
    QAction *deletePages = documentMenu->addAction(tr("&Delete Pages..."));
    connect(deletePages, &QAction::triggered, this, [this] {
        PdfView *view = currentView();
        if (!view)
            return;
        const QString spec = QInputDialog::getText(this, tr("Delete Pages"),
                                                   tr("Pages to delete (e.g. 2,5-7):"));
        if (spec.isEmpty())
            return;
        std::vector<int> pages;
        if (!geometry::parsePageRanges(spec, view->document()->pageCount(), pages)) {
            QMessageBox::warning(this, tr("Delete Pages"), tr("Invalid page range."));
            return;
        }
        const std::vector<int> all = [&] {
            std::vector<int> result;
            for (int i = 0; i < view->document()->pageCount(); ++i) {
                if (std::find(pages.begin(), pages.end(), i) == pages.end())
                    result.push_back(i);
            }
            return result;
        }();
        QString error;
        std::shared_ptr<pdf::Document> replacement(view->document()->withPageList(all, &error));
        if (!replacement) {
            QMessageBox::warning(this, tr("Delete Pages"), error);
            return;
        }
        const int index = m_tabs->currentIndex();
        const QString tabText = m_tabs->tabText(index);
        PdfView *newView = createView(replacement);
        m_tabs->removeTab(index);
        m_tabs->insertTab(index, newView, tabText);
        m_tabs->setCurrentIndex(index);
    });

    documentMenu->addSeparator();
    QAction *rotateSaved = documentMenu->addAction(tr("Rotate Current Page (in file)"));
    connect(rotateSaved, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            ToolsDialogs::rotatePages(this, view->documentSharedPtr(),
                                      { view->currentPage() }, 90, [this, view] { view->reloadLayout(); });
    });

    QMenu *toolsMenu = menuBar()->addMenu(tr("&Tools"));
    QAction *highlight = toolsMenu->addAction(tr("&Highlight Selection"));
    connect(highlight, &QAction::triggered, this, [this] {
        highlightSelection(pdf::AnnotationKind::Highlight, QColor(255, 235, 59));
    });
    QAction *underline = toolsMenu->addAction(tr("&Underline Selection"));
    connect(underline, &QAction::triggered, this, [this] {
        highlightSelection(pdf::AnnotationKind::Underline, QColor(21, 101, 192));
    });
    QAction *strikeOut = toolsMenu->addAction(tr("&Strikethrough Selection"));
    connect(strikeOut, &QAction::triggered, this, [this] {
        highlightSelection(pdf::AnnotationKind::StrikeOut, QColor(198, 40, 40));
    });
    QAction *note = toolsMenu->addAction(tr("Add &Sticky Note"));
    connect(note, &QAction::triggered, this, [this] {
        m_annotationNotePending = true;
        m_statusLabel->setText(tr("Click a location on the page to place the sticky note."));
    });

    QMenu *windowMenu = menuBar()->addMenu(tr("&Window"));
    QAction *thumbnailsToggle = m_thumbnailsDock->toggleViewAction();
    QAction *outlineToggle = m_outlineDock->toggleViewAction();
    QAction *searchToggle = m_searchDock->toggleViewAction();
    windowMenu->addAction(thumbnailsToggle);
    windowMenu->addAction(outlineToggle);
    windowMenu->addAction(searchToggle);

    QMenu *helpMenu = menuBar()->addMenu(tr("&Help"));
    QAction *settings = helpMenu->addAction(tr("&Settings..."));
    settings->setShortcut(tr("Ctrl+,"));
    connect(settings, &QAction::triggered, this, &MainWindow::showSettings);
    QAction *aboutAction = helpMenu->addAction(tr("&About AcrobatX PDF Studio"));
    connect(aboutAction, &QAction::triggered, this, &MainWindow::about);

    // keep checked mode actions in sync when the tab changes
    connect(this, &MainWindow::onTabChanged, this, [this, singleMode, continuousMode, twoPageMode] {
        if (PdfView *view = currentView()) {
            singleMode->setChecked(view->viewMode() == geometry::ViewMode::SinglePage);
            continuousMode->setChecked(view->viewMode() == geometry::ViewMode::Continuous);
            twoPageMode->setChecked(view->viewMode() == geometry::ViewMode::TwoPages);
        }
    });
}

void MainWindow::buildToolbar()
{
    m_toolbar = addToolBar(tr("Main Toolbar"));
    m_toolbar->setObjectName(QStringLiteral("mainToolbar"));
    m_toolbar->setMovable(false);
    m_toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    QAction *open = m_toolbar->addAction(tr("Open"));
    connect(open, &QAction::triggered, this, &MainWindow::onOpen);
    m_toolbar->addAction(m_actionSave);
    m_toolbar->addAction(m_actionPrint);

    m_toolbar->addSeparator();
    QAction *prev = m_toolbar->addAction(tr("< Prev"));
    connect(prev, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            view->previousPage();
    });

    m_pageBox = new QSpinBox(m_toolbar);
    m_pageBox->setRange(1, 1);
    m_pageBox->setMinimumWidth(70);
    connect(m_pageBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) {
        if (PdfView *view = currentView()) {
            const QSignalBlocker blocker(m_pageBox);
            Q_UNUSED(blocker);
            view->goToPage(value - 1);
        }
    });
    m_toolbar->addWidget(m_pageBox);

    m_pageTotalLabel = new QLabel(tr("/ 0"), m_toolbar);
    m_toolbar->addWidget(m_pageTotalLabel);

    QAction *next = m_toolbar->addAction(tr("Next >"));
    connect(next, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            view->nextPage();
    });

    m_toolbar->addSeparator();
    QAction *zoomOutAction = m_toolbar->addAction(tr("Zoom -"));
    connect(zoomOutAction, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            view->zoomOut();
    });

    m_zoomLabel = new QLabel(tr("100%"), m_toolbar);
    m_zoomLabel->setMinimumWidth(52);
    m_zoomLabel->setAlignment(Qt::AlignCenter);
    m_toolbar->addWidget(m_zoomLabel);

    QAction *zoomInAction = m_toolbar->addAction(tr("Zoom +"));
    connect(zoomInAction, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            view->zoomIn();
    });

    QAction *fitPageAction = m_toolbar->addAction(tr("Fit Page"));
    connect(fitPageAction, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            view->fitPage();
    });
    QAction *fitWidthAction = m_toolbar->addAction(tr("Fit Width"));
    connect(fitWidthAction, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            view->fitWidth();
    });

    QAction *rotate = m_toolbar->addAction(tr("Rotate"));
    connect(rotate, &QAction::triggered, this, [this] {
        if (PdfView *view = currentView())
            view->rotate(90);
    });

    m_toolbar->addSeparator();
    QAction *find = m_toolbar->addAction(tr("Search"));
    connect(find, &QAction::triggered, this, [this] { m_findBar->focusInput(); });

    updateToolbarState();
}

// ---------------------------------------------------------------------------
// Document handling
// ---------------------------------------------------------------------------
void MainWindow::openFiles(const QStringList &paths)
{
    int opened = 0;
    for (const QString &path : paths) {
        if (openFile(path, false))
            ++opened;
    }
    if (opened > 0) {
        raise();
        activateWindow();
    }
}

bool MainWindow::openFile(const QString &path, bool activate)
{
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile())
        return false;

    const QString canonical = info.canonicalFilePath();
    const int existing = indexOfDocument(canonical);
    if (existing >= 0) {
        m_tabs->setCurrentIndex(existing);
        return true;
    }

    QString error;
    std::shared_ptr<pdf::Document> document(pdf::Document::open(canonical, &error));
    if (!document) {
        QMessageBox::warning(this, tr("Open Failed"), error);
        return false;
    }

    if (document->needsPassword()) {
        bool authenticated = false;
        for (int attempt = 0; attempt < 3 && !authenticated; ++attempt) {
            const QString password = QInputDialog::getText(
                this, tr("Password Required"),
                tr("%1 is protected. Enter the password:").arg(document->fileName()),
                QLineEdit::Password);
            if (password.isEmpty())
                return false;
            authenticated = document->authenticate(password);
            if (!authenticated)
                QMessageBox::warning(this, tr("Password Required"),
                                     tr("Incorrect password. Please try again."));
        }
        if (!authenticated)
            return false;
    }

    PdfView *view = createView(document);
    const int index = m_tabs->addTab(view, document->fileName());
    if (activate)
        m_tabs->setCurrentIndex(index);

    if (m_settings->rememberDocuments()) {
        m_settings->addRecentDocument(canonical);
        rebuildRecentMenu();
    }
    return true;
}

PdfView *MainWindow::createView(const std::shared_ptr<pdf::Document> &document)
{
    PdfView *view = new PdfView(this);
    view->setDocument(document);
    view->setZoom(m_settings->defaultZoom());
    view->setViewMode(geometry::ViewMode(m_settings->defaultViewMode()));
    view->setCacheBudgetBytes(qint64(m_settings->cacheBudgetMb()) * 1024 * 1024);
    view->setHandToolEnabled(m_actionHandTool ? m_actionHandTool->isChecked() : false);

    connect(view, &PdfView::currentPageChanged, this, &MainWindow::onCurrentPageChanged);
    connect(view, &PdfView::zoomChanged, this, &MainWindow::onZoomChanged);
    connect(view, &PdfView::renderActivity, this, &MainWindow::onRenderActivity);
    connect(view, &PdfView::linkActivated, this, &MainWindow::onLinkActivated);
    connect(view, &PdfView::pageClicked, this, &MainWindow::onPageClicked);

    m_thumbnails->setDocument(document);
    const pdf::OutlineItem outline = document->loadOutline();
    m_outline->setOutline(outline);

    updateToolbarState();
    updateWindowTitle();
    return view;
}

PdfView *MainWindow::currentView() const
{
    return qobject_cast<PdfView *>(m_tabs->currentWidget());
}

PdfView *MainWindow::viewAt(int index) const
{
    return qobject_cast<PdfView *>(m_tabs->widget(index));
}

int MainWindow::indexOfDocument(const QString &path) const
{
    for (int i = 0; i < m_tabs->count(); ++i) {
        const PdfView *view = viewAt(i);
        if (view && view->document() && view->document()->path() == path)
            return i;
    }
    return -1;
}

void MainWindow::onOpen()
{
    const QStringList files = QFileDialog::getOpenFileNames(
        this, tr("Open PDF Documents"), paths::defaultSaveLocation(),
        tr("PDF files (*.pdf);;All files (*.*)"));
    for (const QString &file : files)
        openFile(file);
}

void MainWindow::onSave()
{
    PdfView *view = currentView();
    if (!view || !view->document())
        return;
    QString error;
    if (!view->document()->saveIncremental(&error))
        QMessageBox::warning(this, tr("Save Failed"), error);
    else
        m_statusLabel->setText(tr("Saved"));
}

void MainWindow::onSaveAs()
{
    PdfView *view = currentView();
    if (!view || !view->document())
        return;
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Save PDF As"),
        QDir(paths::defaultSaveLocation()).absoluteFilePath(view->document()->fileName()),
        tr("PDF files (*.pdf)"));
    if (path.isEmpty())
        return;
    QString error;
    if (!view->document()->saveAs(path, &error))
        QMessageBox::warning(this, tr("Save As Failed"), error);
}

void MainWindow::onCloseTab(int index)
{
    PdfView *view = viewAt(index);
    if (view && view->document() && view->document()->isModified()) {
        const QMessageBox::StandardButton answer = QMessageBox::question(
            this, tr("Close Document"),
            tr("The document has unsaved changes. Close anyway?"),
            QMessageBox::Yes | QMessageBox::No);
        if (answer != QMessageBox::Yes)
            return;
    }
    m_tabs->removeTab(index);
    if (currentView()) {
        m_thumbnails->setDocument(std::shared_ptr<pdf::Document>(currentView()->document(), [](pdf::Document *) {}));
        m_outline->setOutline(currentView()->document()->loadOutline());
    } else {
        m_thumbnails->clearDocument();
        m_outline->clearOutline();
    }
    updateToolbarState();
    updateWindowTitle();
}

void MainWindow::onTabChanged(int index)
{
    Q_UNUSED(index);
    if (PdfView *view = currentView()) {
        m_thumbnails->setDocument(view->documentSharedPtr());
        m_outline->setOutline(view->document()->loadOutline());
        m_pageBox->setRange(1, std::max(1, view->document()->pageCount()));
        m_pageTotalLabel->setText(tr("/ %1").arg(view->document()->pageCount()));
        onZoomChanged(view->zoom());
        onCurrentPageChanged(view->currentPage());
    } else {
        m_thumbnails->clearDocument();
        m_outline->clearOutline();
    }
    updateToolbarState();
    updateWindowTitle();
}

// ---------------------------------------------------------------------------
// Search
// ---------------------------------------------------------------------------
void MainWindow::onFindRequested(const QString &text)
{
    if (text.isEmpty())
        return;
    if (text != m_activeSearch)
        startBackgroundSearch(text);
    else
        onFindNext();
}

void MainWindow::startBackgroundSearch(const QString &needle)
{
    PdfView *view = currentView();
    if (!view || !view->document())
        return;

    m_activeSearch = needle;
    m_searchHits.clear();
    m_searchResults->clear();
    view->clearSearchResults();
    m_searchDock->show();
    m_searchResults->addItem(tr("Searching for \"%1\"...").arg(needle));

    QThreadPool::globalInstance()->start(new SearchTask(
        view->documentSharedPtr(),
        this, needle));
}

void MainWindow::onFindNext()
{
    PdfView *view = currentView();
    if (!view || m_searchHits.empty())
        return;
    int next = 0;
    for (size_t i = 0; i < m_searchHits.size(); ++i) {
        if (m_searchHits[i].page >= view->currentPage()) {
            next = int(i);
            break;
        }
        next = int(i);
    }
    view->setSearchResults(m_searchHits);
    view->setActiveSearchMatch(next);
    m_findBar->setMatchSummary(next, int(m_searchHits.size()));
    m_searchResults->setCurrentRow(next);
}

void MainWindow::onFindPrevious()
{
    PdfView *view = currentView();
    if (!view || m_searchHits.empty())
        return;
    int previous = int(m_searchHits.size()) - 1;
    for (int i = int(m_searchHits.size()) - 1; i >= 0; --i) {
        if (m_searchHits[size_t(i)].page <= view->currentPage()) {
            previous = i;
            break;
        }
        previous = i;
    }
    view->setSearchResults(m_searchHits);
    view->setActiveSearchMatch(previous);
    m_findBar->setMatchSummary(previous, int(m_searchHits.size()));
    m_searchResults->setCurrentRow(previous);
}

void MainWindow::onSearchFinished(const std::vector<pdf::PageHit> &hits)
{
    m_searchHits = hits;
    m_searchResults->clear();

    for (const pdf::PageHit &hit : hits)
        m_searchResults->addItem(tr("Page %1:  %2").arg(hit.page + 1).arg(hit.snippet));

    if (m_searchHits.empty())
        m_searchResults->addItem(tr("No matches found"));

    if (PdfView *view = currentView())
        view->setSearchResults(m_searchHits);
    m_findBar->setMatchSummary(hits.empty() ? -1 : 0, int(hits.size()));
}

void MainWindow::onSearchResultClicked(QListWidgetItem *item)
{
    PdfView *view = currentView();
    if (!view || !item)
        return;
    const int index = m_searchResults->row(item);
    view->setSearchResults(m_searchHits);
    view->setActiveSearchMatch(index);
    m_findBar->setMatchSummary(index, int(m_searchHits.size()));
}

// ---------------------------------------------------------------------------
// Annotation helpers
// ---------------------------------------------------------------------------
void MainWindow::highlightSelection(pdf::AnnotationKind kind, const QColor &color)
{
    PdfView *view = currentView();
    if (!view || !view->document()) {
        QMessageBox::information(this, tr("Annotate"), tr("Open a PDF document first."));
        return;
    }
    if (!view->hasSelection()) {
        QMessageBox::information(this, tr("Annotate"),
                                 tr("Select text on the page first, then apply the annotation."));
        return;
    }
    QString error;
    if (!view->document()->addAnnotation(kind, view->selectionPage(),
                                         view->selectionQuads(), QString(), color, &error))
        QMessageBox::warning(this, tr("Annotate"), error);
    else
        m_statusLabel->setText(tr("Annotation added. Use File > Save to keep it."));
}

void MainWindow::onPageClicked(int page, const QPointF &pagePos)
{
    if (!m_annotationNotePending)
        return;
    m_annotationNotePending = false;
    addStickyNoteAt(page, pagePos);
}

void MainWindow::addStickyNoteAt(int page, const QPointF &pos)
{
    PdfView *view = currentView();
    if (!view || !view->document())
        return;
    QString error;
    const std::vector<QRectF> quads{ QRectF(pos.x(), pos.y() - 20.0, 20.0, 20.0) };
    if (!view->document()->addAnnotation(pdf::AnnotationKind::StickyNote, page,
                                         quads, tr("Note"), QColor(255, 213, 79), &error))
        QMessageBox::warning(this, tr("Sticky Note"), error);
    else
        m_statusLabel->setText(tr("Sticky note added. Use File > Save to keep it."));
}

// ---------------------------------------------------------------------------
// UI updates
// ---------------------------------------------------------------------------
void MainWindow::onCurrentPageChanged(int page)
{
    const QSignalBlocker blocker(m_pageBox);
    Q_UNUSED(blocker);
    m_pageBox->setValue(page + 1);
    updateStatusBar();
    updatePresentationOverlay(page);
}

void MainWindow::updatePresentationOverlay(int page)
{
    if (!m_presentationOverlay)
        return;
    PdfView *view = currentView();
    if (!isFullScreen() || !view || !view->document()) {
        m_presentationOverlay->hide();
        return;
    }
    m_presentationOverlay->setText(tr("%1 / %2")
                                       .arg(page + 1)
                                       .arg(view->document()->pageCount()));
    const QSize size = m_presentationOverlay->sizeHint();
    m_presentationOverlay->setGeometry(
        (width() - size.width()) / 2, height() - size.height() - 48,
        size.width() + 24, size.height() + 8);
    m_presentationOverlay->show();
    m_presentationOverlay->raise();
    m_presentationOverlayTimer.start(1600);
}

void MainWindow::onZoomChanged(qreal zoom)
{
    m_zoomLabel->setText(tr("%1%").arg(int(zoom * 100)));
    updateStatusBar();
}

void MainWindow::onRenderActivity(bool busy)
{
    m_statusLabel->setText(busy ? tr("Rendering...") : tr("Ready"));
}

void MainWindow::onLinkActivated(const QString &uri)
{
    QMessageBox::information(this, tr("External Link"), uri);
}

void MainWindow::togglePresentationMode()
{
    if (isFullScreen()) {
        showNormal();
        menuBar()->show();
        m_toolbar->show();
        statusBar()->show();
        m_thumbnailsDock->show();
        if (m_presentationOverlay)
            m_presentationOverlay->hide();
    } else {
        if (PdfView *view = currentView())
            view->setViewMode(geometry::ViewMode::SinglePage);
        m_thumbnailsDock->hide();
        m_findBar->hide();
        menuBar()->hide();
        m_toolbar->hide();
        statusBar()->hide();
        showFullScreen();
    }
}

void MainWindow::showDocumentProperties()
{
    PdfView *view = currentView();
    if (!view || !view->document())
        return;
    const QVariantMap meta = view->document()->metadata();
    QString text;
    text += tr("File: %1\n").arg(view->document()->path());
    text += tr("Format: %1\n").arg(meta.value(QStringLiteral("format")).toString());
    text += tr("Title: %1\n").arg(meta.value(QStringLiteral("title")).toString());
    text += tr("Author: %1\n").arg(meta.value(QStringLiteral("author")).toString());
    text += tr("Subject: %1\n").arg(meta.value(QStringLiteral("subject")).toString());
    text += tr("Keywords: %1\n").arg(meta.value(QStringLiteral("keywords")).toString());
    text += tr("Creator: %1\n").arg(meta.value(QStringLiteral("creator")).toString());
    text += tr("Producer: %1\n").arg(meta.value(QStringLiteral("producer")).toString());
    text += tr("Pages: %1\n").arg(meta.value(QStringLiteral("pages")).toInt());
    text += tr("Encryption: %1").arg(meta.value(QStringLiteral("encryption")).toString());
    QMessageBox::information(this, tr("Document Properties"), text);
}

void MainWindow::showSettings()
{
    SettingsDialog dialog(m_settings, this);
    connect(&dialog, &SettingsDialog::settingsApplied, this, &MainWindow::applySettings);
    dialog.exec();
}

void MainWindow::applySettings()
{
    qobject_cast<Application *>(qApp)->applyTheme();
    for (int i = 0; i < m_tabs->count(); ++i) {
        if (PdfView *view = viewAt(i))
            view->setCacheBudgetBytes(qint64(m_settings->cacheBudgetMb()) * 1024 * 1024);
    }
}

void MainWindow::about()
{
    QMessageBox::about(this, tr("About AcrobatX PDF Studio"),
                       tr("<b>AcrobatX PDF Studio %1</b><br/><br/>"
                          "A fast, lightweight PDF reader and document manager.<br/>"
                          "Built with Qt 5 and MuPDF. Free and open source.<br/><br/>"
                          "This program is distributed under the terms of the "
                          "GNU AGPL v3.").arg(QApplication::applicationVersion()));
}

void MainWindow::rebuildRecentMenu()
{
    m_recentMenu->clear();
    const QStringList recent = m_settings->recentDocuments();
    if (recent.isEmpty()) {
        QAction *empty = m_recentMenu->addAction(tr("(No recent documents)"));
        empty->setEnabled(false);
        return;
    }
    for (const QString &path : recent) {
        QAction *action = m_recentMenu->addAction(QFileInfo(path).fileName());
        action->setToolTip(path);
        connect(action, &QAction::triggered, this, [this, path] { openFile(path); });
    }
    m_recentMenu->addSeparator();
    QAction *clear = m_recentMenu->addAction(tr("Clear Recent Documents"));
    connect(clear, &QAction::triggered, this, [this] {
        m_settings->clearRecentDocuments();
        rebuildRecentMenu();
    });
}

void MainWindow::updateStatusBar()
{
    PdfView *view = currentView();
    if (!view || !view->document()) {
        m_statusLabel->setText(tr("Ready"));
        m_modeLabel->setText(QString());
        return;
    }
    m_statusLabel->setText(tr("Page %1 of %2")
                               .arg(view->currentPage() + 1)
                               .arg(view->document()->pageCount()));
    m_modeLabel->setText(activeModeLabel(view));
}

void MainWindow::updateToolbarState()
{
    const bool hasDoc = currentView() != nullptr;
    m_actionSave->setEnabled(hasDoc);
    m_actionPrint->setEnabled(hasDoc);
    m_pageBox->setEnabled(hasDoc);
}

void MainWindow::updateWindowTitle()
{
    PdfView *view = currentView();
    if (view && view->document())
        setWindowTitle(tr("%1 - AcrobatX PDF Studio").arg(view->document()->fileName()));
    else
        setWindowTitle(tr("AcrobatX PDF Studio"));
}

// ---------------------------------------------------------------------------
// Window lifecycle & drag and drop
// ---------------------------------------------------------------------------
void MainWindow::closeEvent(QCloseEvent *event)
{
    m_settings->setWindowGeometry(saveGeometry());
    m_settings->sync();
    event->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    for (const QUrl &url : urls) {
        if (url.toLocalFile().endsWith(QStringLiteral(".pdf"), Qt::CaseInsensitive)) {
            event->acceptProposedAction();
            return;
        }
    }
}

void MainWindow::dropEvent(QDropEvent *event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    for (const QUrl &url : urls)
        openFile(url.toLocalFile());
    event->acceptProposedAction();
}
