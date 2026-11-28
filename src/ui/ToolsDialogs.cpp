#include "ui/ToolsDialogs.h"

#include "utilities/PageGeometry.h"
#include "utilities/Paths.h"

#include <QApplication>
#include <QFileDialog>
#include <QInputDialog>
#include <QMessageBox>
#include <QProgressDialog>

#include <algorithm>

namespace ToolsDialogs {

namespace {

bool askSavePath(QWidget *parent, const QString &suggestedName, QString &outPath)
{
    const QString path = QFileDialog::getSaveFileName(
        parent, QObject::tr("Save PDF"),
        QDir(paths::defaultSaveLocation()).absoluteFilePath(suggestedName),
        QObject::tr("PDF files (*.pdf)"));
    if (path.isEmpty())
        return false;
    outPath = path.endsWith(QStringLiteral(".pdf"), Qt::CaseInsensitive) ? path : path + QStringLiteral(".pdf");
    return true;
}

} // namespace

void mergePdfFiles(QWidget *parent, const std::shared_ptr<pdf::Document> &current)
{
    if (!current) {
        QMessageBox::information(parent, QObject::tr("Merge"),
                                 QObject::tr("Open a PDF first; it will be the first document "
                                             "in the merged file."));
        return;
    }

    const QStringList others = QFileDialog::getOpenFileNames(
        parent, QObject::tr("Select PDF files to append"),
        paths::defaultSaveLocation(),
        QObject::tr("PDF files (*.pdf)"));
    if (others.isEmpty())
        return;

    QString error;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    std::shared_ptr<pdf::Document> merged(current->mergedWith(others, &error));
    QApplication::restoreOverrideCursor();

    if (!merged) {
        QMessageBox::warning(parent, QObject::tr("Merge Failed"), error);
        return;
    }

    QMessageBox::information(
        parent, QObject::tr("Merge"),
        QObject::tr("Merged document created with %1 pages:\n%2")
            .arg(merged->pageCount())
            .arg(merged->path()));
}

void splitPdfFile(QWidget *parent)
{
    const QString input = QFileDialog::getOpenFileName(
        parent, QObject::tr("Select PDF file to split"),
        paths::defaultSaveLocation(),
        QObject::tr("PDF files (*.pdf)"));
    if (input.isEmpty())
        return;

    bool ok = false;
    const int every = QInputDialog::getInt(parent, QObject::tr("Split PDF"),
                                           QObject::tr("Pages per output file:"), 1, 1,
                                           10000, 1, &ok);
    if (!ok)
        return;

    QString error;
    std::shared_ptr<pdf::Document> doc(pdf::Document::open(input, &error));
    if (!doc) {
        QMessageBox::warning(parent, QObject::tr("Split Failed"), error);
        return;
    }

    const QString base = QFileInfo(input).absolutePath() + QLatin1Char('/')
                         + QFileInfo(input).completeBaseName();
    const int pageCount = doc->pageCount();

    QApplication::setOverrideCursor(Qt::WaitCursor);
    int produced = 0;
    for (int start = 0; start < pageCount; start += every) {
        std::vector<int> pages;
        for (int p = start; p < std::min(start + every, pageCount); ++p)
            pages.push_back(p);
        const QString outPath = QStringLiteral("%1-part%2.pdf")
                                    .arg(base)
                                    .arg(start / every + 1, 3, 10, QChar('0'));
        if (!doc->savePagesTo(pages, outPath, &error))
            break;
        ++produced;
    }
    QApplication::restoreOverrideCursor();

    if (produced > 0)
        QMessageBox::information(parent, QObject::tr("Split"),
                                 QObject::tr("Created %1 PDF files.").arg(produced));
    else
        QMessageBox::warning(parent, QObject::tr("Split Failed"), error);
}

void extractPages(QWidget *parent, const std::shared_ptr<pdf::Document> &document)
{
    if (!document)
        return;
    const QString spec = QInputDialog::getText(
        parent, QObject::tr("Extract Pages"),
        QObject::tr("Pages to extract (e.g. 1-3,5):"));
    if (spec.isEmpty())
        return;

    std::vector<int> pages;
    if (!geometry::parsePageRanges(spec, document->pageCount(), pages)) {
        QMessageBox::warning(parent, QObject::tr("Extract Pages"),
                             QObject::tr("Invalid page range."));
        return;
    }

    QString outPath;
    if (!askSavePath(parent, QStringLiteral("extracted-pages.pdf"), outPath))
        return;

    QString error;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const bool ok = document->savePagesTo(pages, outPath, &error);
    QApplication::restoreOverrideCursor();

    if (ok)
        QMessageBox::information(parent, QObject::tr("Extract Pages"),
                                 QObject::tr("Saved %1 pages to:\n%2")
                                     .arg(pages.size())
                                     .arg(outPath));
    else
        QMessageBox::warning(parent, QObject::tr("Extract Pages"), error);
}

void exportPagesToImages(QWidget *parent, const std::shared_ptr<pdf::Document> &document)
{
    if (!document)
        return;

    const QString dir = QFileDialog::getExistingDirectory(
        parent, QObject::tr("Select output folder"), paths::defaultSaveLocation());
    if (dir.isEmpty())
        return;

    QStringList filters{ QObject::tr("PNG images (*.png)"),
                         QObject::tr("JPEG images (*.jpg)") };
    bool ok = false;
    const QString chosen = QInputDialog::getItem(parent, QObject::tr("Export Pages"),
                                                 QObject::tr("Image format:"), filters, 0,
                                                 false, &ok);
    if (!ok)
        return;
    const bool jpeg = chosen.contains(QStringLiteral("jpg"));

    const int pageCount = document->pageCount();
    QProgressDialog progress(QObject::tr("Exporting pages..."), QObject::tr("Cancel"),
                             0, pageCount, parent);
    progress.setWindowModality(Qt::WindowModal);

    const QString base = QFileInfo(document->path()).completeBaseName();
    for (int page = 0; page < pageCount; ++page) {
        progress.setValue(page);
        if (progress.wasCanceled())
            break;

        const QImage image = document->renderPage(page, 2.0, 0);
        if (image.isNull())
            continue;
        const QString outPath = QStringLiteral("%1/%2-page%3.%4")
                                    .arg(dir, base,
                                         QString::number(page + 1).rightJustified(4, QLatin1Char('0')),
                                         jpeg ? QStringLiteral("jpg") : QStringLiteral("png"));
        image.save(outPath, jpeg ? "JPEG" : "PNG", jpeg ? 90 : -1);
    }
    progress.setValue(pageCount);
}

void imagesToPdf(QWidget *parent)
{
    const QStringList images = QFileDialog::getOpenFileNames(
        parent, QObject::tr("Select images"),
        paths::defaultSaveLocation(),
        QObject::tr("Images (*.png *.jpg *.jpeg *.bmp)"));
    if (images.isEmpty())
        return;

    QString outPath;
    if (!askSavePath(parent, QStringLiteral("images.pdf"), outPath))
        return;

    QString error;
    std::shared_ptr<pdf::Document> doc(pdf::Document::fromImages(images, &error));
    if (!doc) {
        QMessageBox::warning(parent, QObject::tr("Images to PDF"), error);
        return;
    }
    if (!doc->saveAs(outPath, &error)) {
        QMessageBox::warning(parent, QObject::tr("Images to PDF"), error);
        return;
    }
    QMessageBox::information(parent, QObject::tr("Images to PDF"),
                             QObject::tr("Created %1 with %2 pages.")
                                 .arg(outPath)
                                 .arg(doc->pageCount()));
}

void rotatePages(QWidget *parent, const std::shared_ptr<pdf::Document> &document,
                 const std::vector<int> &pages, int deltaDegrees,
                 const std::function<void()> &refreshView)
{
    if (!document || pages.empty())
        return;

    QString error;
    if (!document->rotatePagesSaved(pages, deltaDegrees, &error)) {
        QMessageBox::warning(parent, QObject::tr("Rotate Pages"), error);
        return;
    }
    if (refreshView)
        refreshView();
}

} // namespace ToolsDialogs
