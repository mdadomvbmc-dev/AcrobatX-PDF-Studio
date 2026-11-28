#include "ui/PdfView.h"

#include <QApplication>
#include <QClipboard>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>

#include <algorithm>

using namespace geometry;

namespace {

constexpr qreal MinZoom = 0.25;
constexpr qreal MaxZoom = 64.0;
constexpr qreal ZoomStep = 1.2;
constexpr qreal LayoutSpacing = 8.0;
constexpr qreal LayoutMargin = 8.0;

} // namespace

// ---------------------------------------------------------------------------
// Background render task
// ---------------------------------------------------------------------------
struct PdfView::RenderTask : public QRunnable
{
    std::shared_ptr<pdf::Document> document;
    QPointer<PdfView> view;
    int page;
    qreal zoom;
    int rotation;

    RenderTask(std::shared_ptr<pdf::Document> doc, QPointer<PdfView> v,
               int p, qreal z, int r)
        : document(std::move(doc)), view(std::move(v)), page(p), zoom(z), rotation(r)
    {
        setAutoDelete(true);
    }

    void run() override
    {
        const QImage image = document ? document->renderPage(page, zoom, rotation) : QImage();
        if (!view)
            return;
        QMetaObject::invokeMethod(view.data(), [view = this->view, page = this->page,
                                                zoom = this->zoom, rotation = this->rotation,
                                                image]() {
            if (view)
                view->onRendered(page, zoom, rotation, image);
        }, Qt::QueuedConnection);
    }
};

PdfView::PdfView(QWidget *parent)
    : QAbstractScrollArea(parent)
{
    viewport()->setBackgroundRole(QPalette::Dark);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    m_renderPool.setMaxThreadCount(2);
}

PdfView::~PdfView()
{
    m_renderPool.clear();
    m_renderPool.waitForDone();
}

void PdfView::setDocument(const std::shared_ptr<pdf::Document> &document)
{
    m_renderPool.clear();
    m_renderPool.waitForDone();
    m_pendingRenders = 0;

    m_document = document;
    m_cache.clear();
    m_lru.clear();
    m_cacheBytes = 0;
    m_searchHits.clear();
    m_activeMatch = -1;
    m_selection = SelectionState();
    m_currentPage = 0;
    m_rotation = 0;
    m_zoom = 1.0;

    if (m_document)
        rebuildLayout(false);
    else
        m_layout = LayoutResult();

    emit currentPageChanged(m_currentPage);
    emit zoomChanged(m_zoom);
    emit rotationChanged(m_rotation);
}

void PdfView::setViewMode(ViewMode mode)
{
    if (mode == m_viewMode)
        return;
    m_viewMode = mode;
    rebuildLayout(false);
    emit viewModeChanged(int(mode));
}

void PdfView::setZoom(qreal zoom)
{
    zoom = qBound(MinZoom, zoom, MaxZoom);
    if (qFuzzyCompare(zoom, m_zoom))
        return;
    m_zoom = zoom;
    rebuildLayout(true);
    emit zoomChanged(m_zoom);
}

void PdfView::zoomIn()
{
    setZoom(m_zoom * ZoomStep);
}

void PdfView::zoomOut()
{
    setZoom(m_zoom / ZoomStep);
}

void PdfView::fitPage()
{
    if (!m_document)
        return;
    const fz_rect bounds = m_document->pageBounds(m_currentPage);
    const QSizeF pageSize(bounds.x1 - bounds.x0, bounds.y1 - bounds.y0);
    const bool twoUp = m_viewMode == ViewMode::TwoPages;
    setZoom(fitZoom(pageSize, viewport()->size(), m_rotation, false, twoUp));
}

void PdfView::fitWidth()
{
    if (!m_document)
        return;
    const fz_rect bounds = m_document->pageBounds(m_currentPage);
    const QSizeF pageSize(bounds.x1 - bounds.x0, bounds.y1 - bounds.y0);
    const bool twoUp = m_viewMode == ViewMode::TwoPages;
    setZoom(fitZoom(pageSize, viewport()->size(), m_rotation, true, twoUp));
}

void PdfView::setRotation(int degrees)
{
    degrees = ((degrees % 360) + 360) % 360;
    if (degrees == m_rotation)
        return;
    m_rotation = degrees;
    rebuildLayout(true);
    emit rotationChanged(m_rotation);
}

void PdfView::rotate(int deltaDegrees)
{
    setRotation(m_rotation + deltaDegrees);
}

void PdfView::goToPage(int page)
{
    if (!m_document)
        return;
    page = qBound(0, page, m_document->pageCount() - 1);

    int targetSlot = -1;
    for (size_t i = 0; i < m_layout.pageSlots.size(); ++i) {
        if (m_layout.pageSlots[i].pageIndex == page) {
            targetSlot = int(i);
            break;
        }
    }
    if (targetSlot < 0) {
        if (m_viewMode != ViewMode::Continuous) {
            m_currentPage = page;
            rebuildLayout(false);
            emit currentPageChanged(m_currentPage);
        }
        return;
    }

    m_currentPage = page;
    const QRectF rect = m_layout.pageSlots[size_t(targetSlot)].rect;
    verticalScrollBar()->setValue(int(rect.top()) - int(LayoutMargin));
    horizontalScrollBar()->setValue(int(rect.left()) - int(LayoutMargin));
    emit currentPageChanged(m_currentPage);
    viewport()->update();
}

void PdfView::nextPage()
{
    goToPage(m_currentPage + 1);
}

void PdfView::previousPage()
{
    goToPage(m_currentPage - 1);
}

void PdfView::setSearchResults(const std::vector<pdf::PageHit> &hits)
{
    m_searchHits = hits;
    m_activeMatch = hits.empty() ? -1 : 0;
    viewport()->update();
}

void PdfView::setActiveSearchMatch(int index)
{
    if (index < 0 || index >= int(m_searchHits.size()))
        return;
    m_activeMatch = index;
    const pdf::PageHit &hit = m_searchHits[size_t(index)];
    goToPage(hit.page);
    viewport()->update();
}

void PdfView::clearSearchResults()
{
    m_searchHits.clear();
    m_activeMatch = -1;
    viewport()->update();
}

void PdfView::clearSelection()
{
    if (m_selection.quads.empty() && !m_selection.active)
        return;
    m_selection = SelectionState();
    emit selectionChanged(false);
    viewport()->update();
}

void PdfView::setCacheBudgetBytes(qint64 bytes)
{
    m_cacheBudget = std::max<qint64>(16LL * 1024 * 1024, bytes);
    pruneCache();
}

void PdfView::setHandToolEnabled(bool enabled)
{
    m_handTool = enabled;
    viewport()->setCursor(enabled ? Qt::OpenHandCursor : Qt::IBeamCursor);
}

void PdfView::reloadLayout()
{
    rebuildLayout(true);
}

void PdfView::rebuildLayout(bool keepScroll)
{
    if (!m_document) {
        m_layout = LayoutResult();
        return;
    }

    const int pageCount = m_document->pageCount();
    std::vector<QSizeF> sizes;
    sizes.reserve(size_t(pageCount));
    for (int i = 0; i < pageCount; ++i) {
        const fz_rect bounds = m_document->pageBounds(i);
        sizes.emplace_back(bounds.x1 - bounds.x0, bounds.y1 - bounds.y0);
    }

    const qreal oldScrollY = keepScroll ? qreal(verticalScrollBar()->value()) : 0.0;

    m_layout = layoutPages(sizes, m_viewMode, m_currentPage, m_zoom, m_rotation,
                           LayoutSpacing, LayoutMargin);

    const QSize viewportSize = viewport()->size();
    const int contentWidth = int(m_layout.canvasSize.width());
    const int contentHeight = int(m_layout.canvasSize.height());

    verticalScrollBar()->setPageStep(viewportSize.height());
    horizontalScrollBar()->setPageStep(viewportSize.width());
    verticalScrollBar()->setSingleStep(32);
    horizontalScrollBar()->setSingleStep(32);
    verticalScrollBar()->setRange(0, std::max(0, contentHeight - viewportSize.height()));
    horizontalScrollBar()->setRange(0, std::max(0, contentWidth - viewportSize.width()));

    if (keepScroll) {
        verticalScrollBar()->setValue(int(std::min(oldScrollY,
                                                   qreal(verticalScrollBar()->maximum()))));
    } else if (m_viewMode != ViewMode::Continuous) {
        goToPage(m_currentPage);
    }

    updateCurrentPageFromScroll();
    viewport()->update();
}

void PdfView::requestRender(int page, qreal zoom, int rotation)
{
    if (!m_document || m_pendingRenders > 8)
        return;
    ++m_pendingRenders;
    emit renderActivity(true);
    m_renderPool.start(new RenderTask(m_document, this, page, zoom, rotation));
}

void PdfView::onRendered(int page, qreal zoom, int rotation, QImage image)
{
    m_pendingRenders = std::max(0, m_pendingRenders - 1);
    if (m_pendingRenders == 0)
        emit renderActivity(false);

    if (image.isNull() || !m_document)
        return;

    const CacheKey key{ page, int(zoom * 1000.0), rotation };
    const qint64 bytes = qint64(image.width()) * image.height() * 3;

    auto it = m_cache.find(key);
    if (it != m_cache.end()) {
        m_cacheBytes -= qint64(it->width()) * it->height() * 3;
        m_lru.removeOne(key);
        m_cache.erase(it);
    }

    m_cache.insert(key, image);
    m_lru.append(key);
    m_cacheBytes += bytes;
    pruneCache();

    if (qFuzzyCompare(zoom, m_zoom) && rotation == m_rotation)
        viewport()->update();
}

void PdfView::pruneCache()
{
    while (m_cacheBytes > m_cacheBudget && !m_lru.isEmpty()) {
        const CacheKey oldest = m_lru.first();
        m_lru.removeFirst();
        auto it = m_cache.find(oldest);
        if (it != m_cache.end()) {
            m_cacheBytes -= qint64(it->width()) * it->height() * 3;
            m_cache.erase(it);
        }
    }
}

QPointF PdfView::toContent(const QPointF &viewportPoint) const
{
    return QPointF(viewportPoint.x() + horizontalScrollBar()->value(),
                   viewportPoint.y() + verticalScrollBar()->value());
}

int PdfView::slotIndexAtContent(const QPointF &contentPoint) const
{
    for (size_t i = 0; i < m_layout.pageSlots.size(); ++i) {
        if (m_layout.pageSlots[i].rect.contains(contentPoint))
            return int(i);
    }
    return -1;
}

int PdfView::pageAtViewportPoint(const QPointF &viewportPoint) const
{
    const int slot = slotIndexAtContent(toContent(viewportPoint));
    return slot >= 0 ? m_layout.pageSlots[size_t(slot)].pageIndex : -1;
}

void PdfView::updateCurrentPageFromScroll()
{
    if (m_layout.pageSlots.empty())
        return;
    const QPointF viewCenter = QPointF(viewport()->width() / 2.0, viewport()->height() / 2.0);
    const int page = pageAtViewportPoint(viewCenter);
    if (page >= 0 && page != m_currentPage) {
        m_currentPage = page;
        emit currentPageChanged(m_currentPage);
    }
}

void PdfView::extractSelection()
{
    m_selection.quads.clear();
    m_selection.text.clear();
    if (!m_document || !m_selection.active || m_selection.page < 0)
        return;

    const geometry::PageSlot *slot = slotForPage(m_selection.page);
    if (!slot)
        return;
    const QPointF pageAnchor = viewToPagePoint(*slot, m_selection.anchor);
    const QPointF pageHead = viewToPagePoint(*slot, m_selection.head);
    const QRectF selRect = QRectF(pageAnchor, pageHead).normalized();
    const pdf::PageText text = m_document->extractText(m_selection.page);

    for (const pdf::TextBlock &block : text.blocks) {
        for (const pdf::TextLine &line : block.lines) {
            QString lineText;
            std::vector<QRectF> lineQuads;
            for (const pdf::TextChar &ch : line.chars) {
                if (selRect.intersects(ch.quad)) {
                    lineText.append(QChar(ch.code));
                    lineQuads.push_back(ch.quad);
                }
            }
            if (!lineText.trimmed().isEmpty()) {
                m_selection.text += lineText + QLatin1Char('\n');
                m_selection.quads.insert(m_selection.quads.end(),
                                         lineQuads.begin(), lineQuads.end());
            }
        }
    }

    if (!m_selection.text.isEmpty())
        emit selectionChanged(true);
}

void PdfView::selectAllText()
{
    if (!m_document || m_layout.pageSlots.empty())
        return;

    m_selection = SelectionState();
    m_selection.page = m_currentPage;

    const pdf::PageText text = m_document->extractText(m_currentPage);
    QString pageText;
    for (const pdf::TextBlock &block : text.blocks) {
        for (const pdf::TextLine &line : block.lines) {
            for (const pdf::TextChar &ch : line.chars) {
                m_selection.quads.push_back(ch.quad);
                pageText.append(QChar(ch.code));
            }
            pageText.append(QLatin1Char('\n'));
        }
    }
    m_selection.text = pageText;

    if (!m_selection.text.trimmed().isEmpty()) {
        emit selectionChanged(true);
        viewport()->update();
    }
}

void PdfView::paintEvent(QPaintEvent *)
{
    QPainter painter(viewport());
    painter.fillRect(viewport()->rect(), QColor(0x5a, 0x5a, 0x60));

    if (!m_document || m_layout.pageSlots.empty()) {
        painter.setPen(QColor(0xdd, 0xdd, 0xdd));
        painter.drawText(viewport()->rect(), Qt::AlignCenter,
                         tr("Open a PDF document to begin"));
        return;
    }

    const QPointF scrollOffset(horizontalScrollBar()->value(), verticalScrollBar()->value());
    const QRectF viewportRect(0, 0, viewport()->width(), viewport()->height());

    for (const PageSlot &slot : m_layout.pageSlots) {
        const QRectF screenRect = slot.rect.translated(-scrollOffset);
        if (!screenRect.intersects(viewportRect))
            continue;
        paintPage(painter, slot);
        paintOverlays(painter, slot);
    }
}

void PdfView::paintPage(QPainter &painter, const PageSlot &slot)
{
    const QPointF scrollOffset(horizontalScrollBar()->value(), verticalScrollBar()->value());
    const QRectF screenRect = slot.rect.translated(-scrollOffset);

    painter.save();
    painter.setPen(QPen(QColor(0x2b, 0x2b, 0x31), 1));
    painter.setBrush(QColor(0xff, 0xff, 0xff));
    painter.drawRect(screenRect);

    const CacheKey key{ slot.pageIndex, int(m_zoom * 1000.0), m_rotation };
    auto it = m_cache.find(key);
    if (it != m_cache.end()) {
        painter.drawImage(screenRect.topLeft(), it.value());
    } else {
        painter.setBrush(QColor(0xf2, 0xf2, 0xf2));
        painter.drawRect(screenRect);
        painter.setPen(QColor(0xaa, 0xaa, 0xaa));
        painter.drawText(screenRect, Qt::AlignCenter, QString::number(slot.pageIndex + 1));
        requestRender(slot.pageIndex, m_zoom, m_rotation);
    }
    painter.restore();
}

const geometry::PageSlot *PdfView::slotForPage(int page) const
{
    for (const PageSlot &slot : m_layout.pageSlots) {
        if (slot.pageIndex == page)
            return &slot;
    }
    return nullptr;
}

QPointF PdfView::pageToViewPoint(const PageSlot &slot, const QPointF &pagePoint) const
{
    const QPointF scaled(pagePoint.x() * m_zoom, pagePoint.y() * m_zoom);
    const QRectF &rect = slot.rect;
    switch (m_rotation) {
    case 90:
        return rect.topLeft() + QPointF(rect.width() - scaled.y(), scaled.x());
    case 180:
        return rect.topLeft() + QPointF(rect.width() - scaled.x(), rect.height() - scaled.y());
    case 270:
        return rect.topLeft() + QPointF(scaled.y(), rect.height() - scaled.x());
    default:
        return rect.topLeft() + scaled;
    }
}

QRectF PdfView::pageToViewRect(const PageSlot &slot, const QRectF &pageRect) const
{
    const QPointF a = pageToViewPoint(slot, pageRect.topLeft());
    const QPointF b = pageToViewPoint(slot, pageRect.bottomRight());
    return QRectF(a, b).normalized();
}

QPointF PdfView::viewToPagePoint(const PageSlot &slot, const QPointF &viewPoint) const
{
    const QRectF &rect = slot.rect;
    const QPointF rel = viewPoint - rect.topLeft();
    switch (m_rotation) {
    case 90:
        return QPointF(rel.y(), rect.width() - rel.x()) / m_zoom;
    case 180:
        return QPointF(rect.width() - rel.x(), rect.height() - rel.y()) / m_zoom;
    case 270:
        return QPointF(rect.height() - rel.y(), rel.x()) / m_zoom;
    default:
        return rel / m_zoom;
    }
}

void PdfView::paintOverlays(QPainter &painter, const PageSlot &slot)
{
    const QPointF scrollOffset(horizontalScrollBar()->value(), verticalScrollBar()->value());
    const QPointF pageOrigin = slot.rect.topLeft() - scrollOffset;

    for (const pdf::PageHit &hit : m_searchHits) {
        if (hit.page != slot.pageIndex)
            continue;
        for (const QRectF &quad : hit.quads)
            painter.fillRect(pageToViewRect(slot, quad).translated(-scrollOffset),
                             QColor(255, 210, 60, 90));
    }

    if (m_activeMatch >= 0 && m_activeMatch < int(m_searchHits.size())) {
        const pdf::PageHit &hit = m_searchHits[size_t(m_activeMatch)];
        if (hit.page == slot.pageIndex) {
            for (const QRectF &quad : hit.quads)
                painter.fillRect(pageToViewRect(slot, quad).translated(-scrollOffset),
                                 QColor(255, 150, 20, 120));
        }
    }

    if (m_selection.page == slot.pageIndex && !m_selection.quads.empty()) {
        painter.setBrush(QColor(70, 130, 220, 80));
        painter.setPen(Qt::NoPen);
        for (const QRectF &quad : m_selection.quads)
            painter.drawRect(pageToViewRect(slot, quad).translated(-scrollOffset));
    } else if (m_selection.active && m_selection.dragging && m_selection.page == slot.pageIndex) {
        const QRectF selRect = QRectF(m_selection.anchor, m_selection.head).normalized();
        painter.setBrush(QColor(70, 130, 220, 40));
        painter.setPen(QPen(QColor(70, 130, 220, 120), 1));
        painter.drawRect(selRect.translated(pageOrigin));
    }
}

void PdfView::resizeEvent(QResizeEvent *event)
{
    QAbstractScrollArea::resizeEvent(event);
    rebuildLayout(true);
}

void PdfView::mousePressEvent(QMouseEvent *event)
{
    if (!m_document)
        return;

    if (event->button() == Qt::LeftButton && m_handTool) {
        m_panOrigin = QPoint(horizontalScrollBar()->value(), verticalScrollBar()->value());
        m_panStart = event->pos();
        viewport()->setCursor(Qt::ClosedHandCursor);
        return;
    }

    if (event->button() != Qt::LeftButton)
        return;

    const QPointF contentPoint = toContent(event->pos());
    const int slotIndex = slotIndexAtContent(contentPoint);
    if (slotIndex < 0)
        return;

    const PageSlot &slot = m_layout.pageSlots[size_t(slotIndex)];
    const QPointF pagePoint = contentPoint - slot.rect.topLeft();

    for (const pdf::Link &link : m_document->loadLinks(slot.pageIndex)) {
        if (link.rect.contains(pagePoint)) {
            if (link.targetPage >= 0) {
                goToPage(link.targetPage);
                if (link.targetY != 0.0f)
                    verticalScrollBar()->setValue(int(link.targetY * m_zoom) - int(LayoutMargin));
            } else if (!link.uri.isEmpty()) {
                emit linkActivated(link.uri);
            }
            return;
        }
    }

    m_selection.active = true;
    m_selection.dragging = true;
    m_selection.page = slot.pageIndex;
    m_selection.anchor = pagePoint;
    m_selection.head = pagePoint;
    viewport()->update();
}

void PdfView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_handTool && (event->buttons() & Qt::LeftButton)) {
        const QPoint delta = event->pos() - m_panStart;
        horizontalScrollBar()->setValue(m_panOrigin.x() - delta.x());
        verticalScrollBar()->setValue(m_panOrigin.y() - delta.y());
        return;
    }

    if (m_selection.active && m_selection.dragging) {
        const int slotIndex = slotIndexAtContent(toContent(event->pos()));
        if (slotIndex >= 0 && m_layout.pageSlots[size_t(slotIndex)].pageIndex == m_selection.page) {
            m_selection.head = toContent(event->pos())
                               - m_layout.pageSlots[size_t(slotIndex)].rect.topLeft();
            viewport()->update();
        }
    }
}

void PdfView::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_handTool && event->button() == Qt::LeftButton) {
        viewport()->setCursor(Qt::OpenHandCursor);
        return;
    }
    if (m_selection.active && m_selection.dragging && event->button() == Qt::LeftButton) {
        m_selection.dragging = false;
        const bool moved = (m_selection.head - m_selection.anchor).manhattanLength() > 3.0;
        if (moved)
            extractSelection();
        else
            emit pageClicked(m_selection.page, m_selection.anchor);
        viewport()->update();
    }
}

void PdfView::mouseDoubleClickEvent(QMouseEvent *event)
{
    Q_UNUSED(event);
}

void PdfView::wheelEvent(QWheelEvent *event)
{
    if (event->modifiers() & Qt::ControlModifier) {
        if (event->angleDelta().y() > 0)
            zoomIn();
        else if (event->angleDelta().y() < 0)
            zoomOut();
        event->accept();
        return;
    }
    QAbstractScrollArea::wheelEvent(event);
    updateCurrentPageFromScroll();
}

void PdfView::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_PageDown:
    case Qt::Key_Space:
        if (m_viewMode == ViewMode::SinglePage) {
            nextPage();
            return;
        }
        break;
    case Qt::Key_PageUp:
        if (m_viewMode == ViewMode::SinglePage) {
            previousPage();
            return;
        }
        break;
    case Qt::Key_Escape:
        clearSelection();
        break;
    default:
        break;
    }
    QAbstractScrollArea::keyPressEvent(event);
    updateCurrentPageFromScroll();
}
