#pragma once

#include <QRectF>
#include <QSizeF>
#include <QString>
#include <vector>

namespace geometry {

enum class ViewMode
{
    SinglePage,
    Continuous,
    TwoPages
};

struct PageSlot
{
    int pageIndex = -1;
    QRectF rect;
};

struct LayoutResult
{
    QSizeF canvasSize;
    std::vector<PageSlot> pageSlots;
};

QSizeF rotatedSize(const QSizeF &baseSize, int rotation);
LayoutResult layoutPages(const std::vector<QSizeF> &baseSizes, ViewMode mode,
                         int currentPage, qreal zoom, int rotation,
                         qreal spacing, qreal margin);
qreal fitZoom(const QSizeF &basePageSize, const QSizeF &viewportSize,
              int rotation, bool fitWidthOnly, bool twoUp);
bool parsePageRanges(const QString &spec, int pageCount, std::vector<int> &outPages);

} // namespace geometry
