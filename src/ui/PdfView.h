#pragma once

#include <QAbstractScrollArea>
#include <QLinkedList>
#include <QPointer>
#include <QThreadPool>

#include "utilities/PageGeometry.h"
#include "pdf/PdfEngine.h"

#include <memory>

class PdfView : public QAbstractScrollArea
{
    Q_OBJECT

public:
    explicit PdfView(QWidget *parent = nullptr);
    ~PdfView() override;

    void setDocument(const std::shared_ptr<pdf::Document> &document);

    pdf::Document *document() const { return m_document.get(); }
    std::shared_ptr<pdf::Document> documentSharedPtr() const { return m_document; }
    bool hasDocument() const { return m_document != nullptr; }

    geometry::ViewMode viewMode() const { return m_viewMode; }
    void setViewMode(geometry::ViewMode mode);

    qreal zoom() const { return m_zoom; }
    void setZoom(qreal zoom);
    void zoomIn();
    void zoomOut();
    void fitPage();
    void fitWidth();

    int rotation() const { return m_rotation; }
    void setRotation(int degrees);
    void rotate(int deltaDegrees);

    int currentPage() const { return m_currentPage; }
    void goToPage(int page);
    void nextPage();
    void previousPage();

    void setSearchResults(const std::vector<pdf::PageHit> &hits);
    void setActiveSearchMatch(int index);
    int searchMatchCount() const { return int(m_searchHits.size()); }
    void clearSearchResults();

    bool hasSelection() const { return !m_selection.quads.empty(); }
    QString selectedText() const { return m_selection.text; }
    int selectionPage() const { return m_selection.page; }
    std::vector<QRectF> selectionQuads() const { return m_selection.quads; }
    void clearSelection();

    void setCacheBudgetBytes(qint64 bytes);
    void setHandToolEnabled(bool enabled);

    void selectAllText();

    void reloadLayout();

signals:
    void currentPageChanged(int page);
    void zoomChanged(qreal zoom);
    void viewModeChanged(int mode);
    void rotationChanged(int degrees);
    void selectionChanged(bool hasSelection);
    void linkActivated(const QString &uri);
    void internalLinkActivated(int page, qreal y);
    void pageClicked(int page, const QPointF &pagePos);
    void renderActivity(bool busy);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void onRendered(int page, qreal zoom, int rotation, QImage image);

public:
    struct CacheKey
    {
        int page;
        int zoomPermille;
        int rotation;
        bool operator==(const CacheKey &o) const
        {
            return page == o.page && zoomPermille == o.zoomPermille && rotation == o.rotation;
        }
    };

private:
    struct RenderTask;

    void rebuildLayout(bool keepScroll);
    void requestRender(int page, qreal zoom, int rotation);
    void pruneCache();
    QPointF toContent(const QPointF &viewportPoint) const;
    int slotIndexAtContent(const QPointF &contentPoint) const;
    int pageAtViewportPoint(const QPointF &viewportPoint) const;
    void updateCurrentPageFromScroll();
    void extractSelection();
    void paintPage(QPainter &painter, const geometry::PageSlot &slot);
    void paintOverlays(QPainter &painter, const geometry::PageSlot &slot);
    const geometry::PageSlot *slotForPage(int page) const;
    QPointF pageToViewPoint(const geometry::PageSlot &slot, const QPointF &pagePoint) const;
    QRectF pageToViewRect(const geometry::PageSlot &slot, const QRectF &pageRect) const;
    QPointF viewToPagePoint(const geometry::PageSlot &slot, const QPointF &viewPoint) const;

    std::shared_ptr<pdf::Document> m_document;
    geometry::ViewMode m_viewMode = geometry::ViewMode::Continuous;
    qreal m_zoom = 1.0;
    int m_rotation = 0;
    int m_currentPage = 0;
    geometry::LayoutResult m_layout;

    QHash<CacheKey, QImage> m_cache;
    QLinkedList<CacheKey> m_lru;
    qint64 m_cacheBytes = 0;
    qint64 m_cacheBudget = 128LL * 1024 * 1024;

    QThreadPool m_renderPool;
    int m_pendingRenders = 0;

    std::vector<pdf::PageHit> m_searchHits;
    int m_activeMatch = -1;

    struct SelectionState
    {
        bool active = false;
        bool dragging = false;
        int page = -1;
        QPointF anchor;
        QPointF head;
        std::vector<QRectF> quads;
        QString text;
    } m_selection;

    bool m_handTool = false;
    QPoint m_panOrigin;
    QPoint m_panStart;
};

inline uint qHash(const PdfView::CacheKey &key, uint seed = 0)
{
    return qHash(uint(key.page) ^ (uint(key.zoomPermille) << 10) ^ (uint(key.rotation) << 26), seed);
}
