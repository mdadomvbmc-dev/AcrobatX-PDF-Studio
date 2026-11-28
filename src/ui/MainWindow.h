#pragma once

#include <QMainWindow>
#include <QTabWidget>
#include <QLabel>
#include <QListWidget>
#include <QPointer>
#include <QProgressDialog>
#include <QTimer>

#include "pdf/PdfEngine.h"
#include "settings/Settings.h"
#include "ui/PdfView.h"
#include "ui/ThumbnailsPanel.h"
#include "ui/OutlinePanel.h"
#include "ui/FindBar.h"
#include "printing/PrintService.h"

#include <functional>
#include <memory>

class QAction;
class QActionGroup;
class QMenu;
class QToolBar;
class QSpinBox;
class QComboBox;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(Settings *settings, QWidget *parent = nullptr);
    ~MainWindow() override;

    bool openFile(const QString &path, bool activate = true);
    void openFiles(const QStringList &paths);

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    void onOpen();
    void onSave();
    void onSaveAs();
    void onCloseTab(int index);
    void onTabChanged(int index);
    void onFindRequested(const QString &text);
    void onFindNext();
    void onFindPrevious();
    void onCurrentPageChanged(int page);
    void onZoomChanged(qreal zoom);
    void onRenderActivity(bool busy);
    void onLinkActivated(const QString &uri);
    void onPageClicked(int page, const QPointF &pagePos);
    void onSearchResultClicked(QListWidgetItem *item);
    void onSearchFinished(const std::vector<pdf::PageHit> &hits);

    void togglePresentationMode();
    void showDocumentProperties();
    void showSettings();
    void applySettings();
    void about();

private:
    PdfView *currentView() const;
    PdfView *viewAt(int index) const;
    int indexOfDocument(const QString &path) const;
    PdfView *createView(const std::shared_ptr<pdf::Document> &document);

    void buildChrome();
    void buildPanels();
    void buildActions();
    void buildMenus();
    void buildToolbar();
    void rebuildRecentMenu();
    void updateStatusBar();
    void updatePresentationOverlay(int page);
    void updateToolbarState();
    void updateWindowTitle();
    void highlightSelection(pdf::AnnotationKind kind, const QColor &color);
    void addStickyNoteAt(int page, const QPointF &pos);
    void startBackgroundSearch(const QString &needle);

    struct SearchTask;

    Settings *m_settings;
    PrintService *m_printService;

    QTabWidget *m_tabs;
    FindBar *m_findBar;
    QDockWidget *m_thumbnailsDock;
    QDockWidget *m_outlineDock;
    QDockWidget *m_searchDock;
    ThumbnailsPanel *m_thumbnails;
    OutlinePanel *m_outline;
    QListWidget *m_searchResults;

    QToolBar *m_toolbar;
    QSpinBox *m_pageBox;
    QLabel *m_pageTotalLabel;
    QLabel *m_zoomLabel;
    QLabel *m_statusLabel;
    QLabel *m_modeLabel;

    QLabel *m_presentationOverlay = nullptr;
    QTimer m_presentationOverlayTimer;

    QMenu *m_recentMenu;
    QAction *m_actionSave;
    QAction *m_actionPrint;
    QAction *m_actionFindNext;
    QAction *m_actionFindPrevious;
    QAction *m_actionHandTool;

    std::vector<pdf::PageHit> m_searchHits;
    QString m_activeSearch;
    bool m_annotationNotePending = false;
};
