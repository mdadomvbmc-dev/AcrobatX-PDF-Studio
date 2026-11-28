#pragma once

#include <QListWidget>
#include <QThreadPool>
#include <QHash>
#include <QPointer>

#include "pdf/PdfEngine.h"

#include <memory>

class ThumbnailsPanel : public QListWidget
{
    Q_OBJECT

public:
    explicit ThumbnailsPanel(QWidget *parent = nullptr);
    ~ThumbnailsPanel() override;

    void setDocument(const std::shared_ptr<pdf::Document> &document);
    void clearDocument();

signals:
    void pageSelected(int page);

protected:
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void refill();
    void onThumbnailReady(int page, QImage image);
    void onScrolled(int value);

private:
    struct ThumbTask;

    void requestVisibleThumbnails();
    void populateItems();

    std::shared_ptr<pdf::Document> m_document;
    QHash<int, QImage> m_cache;
    QThreadPool m_pool;
};
