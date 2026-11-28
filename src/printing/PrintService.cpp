#include "printing/PrintService.h"

#include <QPrintDialog>
#include <QPrintPreviewDialog>
#include <QPainter>
#include <QProgressDialog>

#include <algorithm>

namespace {
// Cap rendered print resolution to keep memory use reasonable on 4 GB machines.
constexpr int MaxPrintDpi = 300;
} // namespace

PrintService::PrintService(QObject *parent)
    : QObject(parent)
{
}

void PrintService::printDocument(QWidget *parent, const std::shared_ptr<pdf::Document> &document)
{
    if (!document)
        return;

    QPrinter printer(QPrinter::HighResolution);
    printer.setFullPage(false);

    QPrintPreviewDialog preview(&printer, parent);
    preview.setWindowTitle(QObject::tr("Print Preview"));
    QObject::connect(&preview, &QPrintPreviewDialog::paintRequested,
                     [&document, this](QPrinter *target) {
                         renderToPrinter(target, document);
                     });

    preview.exec();
}

void PrintService::renderToPrinter(QPrinter *printer, const std::shared_ptr<pdf::Document> &document)
{
    const int pageCount = document->pageCount();
    if (pageCount <= 0)
        return;

    QPainter painter;
    if (!painter.begin(printer))
        return;

    const qreal dpiScale = std::min(qreal(printer->resolution()), qreal(MaxPrintDpi)) / 72.0;

    QProgressDialog progress(QObject::tr("Preparing pages for printing..."),
                             QObject::tr("Cancel"), 0, pageCount);
    progress.setWindowTitle(QObject::tr("Print"));
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(300);

    bool firstPage = true;
    for (int page = 0; page < pageCount; ++page) {
        progress.setValue(page);
        if (progress.wasCanceled())
            break;

        const fz_rect bounds = document->pageBounds(page);
        const QSizeF pageSize(bounds.x1 - bounds.x0, bounds.y1 - bounds.y0);
        if (pageSize.width() <= 0 || pageSize.height() <= 0)
            continue;

        const QImage image = document->renderPage(page, dpiScale, 0);
        if (image.isNull())
            continue;

        if (!firstPage)
            printer->newPage();
        firstPage = false;

        const QRectF target = painter.viewport();
        const QSizeF scaled = pageSize.scaled(target.size(), Qt::KeepAspectRatio);
        const QPointF topLeft((target.width() - scaled.width()) / 2.0,
                              (target.height() - scaled.height()) / 2.0);
        const QRectF source(0, 0, image.width(), image.height());
        painter.drawImage(QRectF(topLeft, scaled), image, source);
    }

    progress.setValue(pageCount);
    painter.end();
}
