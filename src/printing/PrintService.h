#pragma once

#include <QPrinter>

#include "pdf/PdfEngine.h"

#include <memory>

class PrintService : public QObject
{
    Q_OBJECT

public:
    explicit PrintService(QObject *parent = nullptr);

    void printDocument(QWidget *parent, const std::shared_ptr<pdf::Document> &document);

private:
    void renderToPrinter(QPrinter *printer, const std::shared_ptr<pdf::Document> &document);
};
