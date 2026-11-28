#pragma once

#include <QWidget>
#include <QStringList>
#include <functional>

#include "pdf/PdfEngine.h"

#include <memory>

namespace ToolsDialogs {

// All helpers show their own file dialogs and report failures through
// message boxes. They operate on the given open document when applicable.
void mergePdfFiles(QWidget *parent, const std::shared_ptr<pdf::Document> &current);
void splitPdfFile(QWidget *parent);
void extractPages(QWidget *parent, const std::shared_ptr<pdf::Document> &document);
void exportPagesToImages(QWidget *parent, const std::shared_ptr<pdf::Document> &document);
void imagesToPdf(QWidget *parent);
void rotatePages(QWidget *parent, const std::shared_ptr<pdf::Document> &document,
                 const std::vector<int> &pages, int deltaDegrees,
                 const std::function<void()> &refreshView);

} // namespace ToolsDialogs
