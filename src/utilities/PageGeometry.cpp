#include "utilities/PageGeometry.h"

#include <QRectF>
#include <QRegularExpression>
#include <algorithm>

namespace geometry {

QSizeF rotatedSize(const QSizeF &baseSize, int rotation)
{
    const int normalized = ((rotation % 360) + 360) % 360;
    if (normalized == 90 || normalized == 270)
        return QSizeF(baseSize.height(), baseSize.width());
    return baseSize;
}

LayoutResult layoutPages(const std::vector<QSizeF> &baseSizes, ViewMode mode,
                         int currentPage, qreal zoom, int rotation,
                         qreal spacing, qreal margin)
{
    LayoutResult result;
    if (baseSizes.empty())
        return result;

    currentPage = std::max(0, std::min<int>(currentPage, int(baseSizes.size()) - 1));

    auto scaled = [&](int index) {
        return rotatedSize(baseSizes[size_t(index)], rotation) * zoom;
    };

    if (mode == ViewMode::SinglePage) {
        const QSizeF size = scaled(currentPage);
        result.canvasSize = QSizeF(size.width() + margin * 2, size.height() + margin * 2);
        PageSlot slot;
        slot.pageIndex = currentPage;
        slot.rect = QRectF(margin, margin, size.width(), size.height());
        result.pageSlots.push_back(slot);
        return result;
    }

    if (mode == ViewMode::TwoPages) {
        int leftIndex = currentPage;
        if (leftIndex % 2 != 0)
            leftIndex -= 1;
        const int rightIndex = leftIndex + 1 < int(baseSizes.size()) ? leftIndex + 1 : -1;

        QSizeF leftSize = scaled(leftIndex);
        QSizeF rightSize = rightIndex >= 0 ? scaled(rightIndex) : QSizeF(0, 0);
        const qreal width = leftSize.width() + (rightIndex >= 0 ? spacing + rightSize.width() : 0.0);
        const qreal height = std::max(leftSize.height(), rightSize.height());

        result.canvasSize = QSizeF(width + margin * 2, height + margin * 2);

        PageSlot leftSlot;
        leftSlot.pageIndex = leftIndex;
        leftSlot.rect = QRectF(margin, margin + (height - leftSize.height()) / 2.0,
                               leftSize.width(), leftSize.height());
        result.pageSlots.push_back(leftSlot);

        if (rightIndex >= 0) {
            PageSlot rightSlot;
            rightSlot.pageIndex = rightIndex;
            rightSlot.rect = QRectF(margin + leftSize.width() + spacing,
                                    margin + (height - rightSize.height()) / 2.0,
                                    rightSize.width(), rightSize.height());
            result.pageSlots.push_back(rightSlot);
        }
        return result;
    }

    // Continuous vertical layout. Odd page counts in two-up continuous mode
    // keep single pages on their natural side.
    const bool twoUp = false;
    Q_UNUSED(twoUp);

    qreal yOffset = margin;
    qreal maxWidth = 0.0;
    std::vector<QSizeF> sizes;
    sizes.reserve(baseSizes.size());
    for (int i = 0; i < int(baseSizes.size()); ++i) {
        const QSizeF size = scaled(i);
        sizes.push_back(size);
        maxWidth = std::max(maxWidth, size.width());
    }

    for (int i = 0; i < int(sizes.size()); ++i) {
        const QSizeF size = sizes[size_t(i)];
        const qreal xOffset = margin + (maxWidth - size.width()) / 2.0;
        PageSlot slot;
        slot.pageIndex = i;
        slot.rect = QRectF(xOffset, yOffset, size.width(), size.height());
        result.pageSlots.push_back(slot);
        yOffset += size.height() + spacing;
    }

    const qreal canvasWidth = maxWidth + margin * 2;
    result.canvasSize = QSizeF(canvasWidth, std::max(yOffset - spacing + margin, canvasWidth));
    return result;
}

qreal fitZoom(const QSizeF &basePageSize, const QSizeF &viewportSize,
              int rotation, bool fitWidthOnly, bool twoUp)
{
    const QSizeF size = rotatedSize(basePageSize, rotation);
    if (size.width() <= 0 || size.height() <= 0)
        return 1.0;

    const qreal usableWidth = std::max<qreal>(viewportSize.width() - 24.0, 50.0);
    const qreal usableHeight = std::max<qreal>(viewportSize.height() - 24.0, 50.0);
    const qreal width = twoUp ? size.width() * 2.0 : size.width();

    qreal zoom = fitWidthOnly
                     ? std::min(usableWidth / width, 12.0)
                     : std::min(usableWidth / width, usableHeight / size.height());
    zoom = std::min(zoom, 12.0);
    zoom = std::max(zoom, 0.04);
    return zoom;
}

bool parsePageRanges(const QString &spec, int pageCount, std::vector<int> &outPages)
{
    outPages.clear();
    if (spec.trimmed().isEmpty() || pageCount <= 0)
        return false;

    static const QRegularExpression tokenSplit(QStringLiteral("[,;\\s]+"));
    const QStringList tokens = spec.split(tokenSplit, QString::SkipEmptyParts);

    static const QRegularExpression rangeRe(QStringLiteral("^(\\d+)(?:\\s*-\\s*(\\d+))?$"));

    for (const QString &token : tokens) {
        const auto match = rangeRe.match(token);
        if (!match.hasMatch())
            return false;
        bool okStart = false, okEnd = false;
        const int start = match.captured(1).toInt(&okStart);
        const int end = match.captured(2).isEmpty() ? start : match.captured(2).toInt(&okEnd);
        if (!okStart || (!match.captured(2).isEmpty() && !okEnd))
            return false;
        const int lo = std::min(start, end);
        const int hi = std::max(start, end);
        if (lo < 1 || hi > pageCount)
            return false;
        for (int p = lo; p <= hi; ++p)
            outPages.push_back(p - 1);
    }

    std::sort(outPages.begin(), outPages.end());
    outPages.erase(std::unique(outPages.begin(), outPages.end()), outPages.end());
    return !outPages.empty();
}

} // namespace geometry
