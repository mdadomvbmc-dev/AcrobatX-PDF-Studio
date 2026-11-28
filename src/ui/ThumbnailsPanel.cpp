#include "ui/ThumbnailsPanel.h"

#include <QScrollBar>
#include <QVBoxLayout>

#include <algorithm>

namespace {
constexpr int ThumbWidth = 110;
constexpr int ThumbSpacing = 6;
} // namespace

struct ThumbnailsPanel::ThumbTask : public QRunnable
{
    std::shared_ptr<pdf::Document> document;
    QPointer<ThumbnailsPanel> panel;
    int page;

    ThumbTask(std::shared_ptr<pdf::Document> doc, QPointer<ThumbnailsPanel> p, int pg)
        : document(std::move(doc)), panel(std::move(p)), page(pg)
    {
        setAutoDelete(true);
    }

    void run() override
    {
        const QImage image = document ? document->renderThumbnail(page, ThumbWidth) : QImage();
        if (!panel)
            return;
        QMetaObject::invokeMethod(panel.data(), [panel = this->panel, page = this->page, image]() {
            if (panel)
                panel->onThumbnailReady(page, image);
        }, Qt::QueuedConnection);
    }
};

ThumbnailsPanel::ThumbnailsPanel(QWidget *parent)
    : QListWidget(parent)
{
    setViewMode(IconMode);
    setResizeMode(Adjust);
    setIconSize(QSize(ThumbWidth, int(ThumbWidth * 1.5)));
    setGridSize(QSize(ThumbWidth + 12, int(ThumbWidth * 1.5) + 24));
    setSpacing(ThumbSpacing);
    setUniformItemSizes(false);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setFrameShape(QFrame::NoFrame);
    m_pool.setMaxThreadCount(1);

    connect(this, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (item)
            emit pageSelected(item->data(Qt::UserRole).toInt());
    });
    connect(this, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        if (item)
            emit pageSelected(item->data(Qt::UserRole).toInt());
    });
    connect(verticalScrollBar(), &QScrollBar::valueChanged,
            this, &ThumbnailsPanel::onScrolled);
}

ThumbnailsPanel::~ThumbnailsPanel()
{
    m_pool.clear();
    m_pool.waitForDone();
}

void ThumbnailsPanel::setDocument(const std::shared_ptr<pdf::Document> &document)
{
    m_pool.clear();
    m_pool.waitForDone();
    m_document = document;
    m_cache.clear();
    clear();
    populateItems();
    requestVisibleThumbnails();
}

void ThumbnailsPanel::clearDocument()
{
    m_pool.clear();
    m_pool.waitForDone();
    m_document.reset();
    m_cache.clear();
    clear();
}

void ThumbnailsPanel::populateItems()
{
    if (!m_document)
        return;
    const int pageCount = m_document->pageCount();
    setUpdatesEnabled(false);
    for (int i = 0; i < pageCount; ++i) {
        auto *item = new QListWidgetItem(this);
        item->setData(Qt::UserRole, i);
        item->setText(QString::number(i + 1));
        item->setTextAlignment(Qt::AlignHCenter | Qt::AlignBottom);
        item->setSizeHint(QSize(ThumbWidth + 12, int(ThumbWidth * 1.5) + 24));
    }
    setUpdatesEnabled(true);
}

void ThumbnailsPanel::refill()
{
    populateItems();
    requestVisibleThumbnails();
}

void ThumbnailsPanel::resizeEvent(QResizeEvent *event)
{
    QListWidget::resizeEvent(event);
    requestVisibleThumbnails();
}

void ThumbnailsPanel::onScrolled(int)
{
    requestVisibleThumbnails();
}

void ThumbnailsPanel::requestVisibleThumbnails()
{
    if (!m_document)
        return;

    const QRect visible = viewport()->rect();
    int first = -1, last = -1;
    const int itemCount = count();

    for (int i = 0; i < itemCount; ++i) {
        const QRect itemRect = visualItemRect(item(i));
        if (itemRect.bottom() < 0 || itemRect.top() > visible.height())
            continue;
        if (first < 0)
            first = i;
        last = i;
    }
    if (first < 0)
        return;

    first = std::max(0, first - 2);
    last = std::min(itemCount - 1, last + 2);

    for (int page = first; page <= last; ++page) {
        if (m_cache.contains(page))
            continue;
        m_cache.insert(page, QImage()); // placeholder to avoid duplicate requests
        m_pool.start(new ThumbTask(m_document, this, page));
    }
}

void ThumbnailsPanel::onThumbnailReady(int page, QImage image)
{
    if (image.isNull())
        return;
    m_cache.insert(page, image);

    QListWidgetItem *item = this->item(page);
    if (item)
        item->setIcon(QIcon(QPixmap::fromImage(image)));
}
