#pragma once

#include <QTreeWidget>

#include "pdf/PdfEngine.h"

#include <memory>

class OutlinePanel : public QTreeWidget
{
    Q_OBJECT

public:
    explicit OutlinePanel(QWidget *parent = nullptr);

    void setOutline(const pdf::OutlineItem &root);
    void clearOutline();

signals:
    void pageSelected(int page);
};
