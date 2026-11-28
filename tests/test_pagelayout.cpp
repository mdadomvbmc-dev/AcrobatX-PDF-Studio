#include <QtTest/QtTest>

#include "utilities/PageGeometry.h"

#include <vector>

using namespace geometry;

class TestPageLayout : public QObject
{
    Q_OBJECT

private slots:
    void rotatedSizeSwapsFor90()
    {
        const QSizeF rotated = rotatedSize(QSizeF(612, 792), 90);
        QCOMPARE(rotated.width(), 792.0);
        QCOMPARE(rotated.height(), 612.0);
    }

    void rotatedSizeKeepsFor180()
    {
        const QSizeF rotated = rotatedSize(QSizeF(612, 792), 180);
        QCOMPARE(rotated.width(), 612.0);
        QCOMPARE(rotated.height(), 792.0);
    }

    void singlePageLayoutContainsOnlyCurrentPage()
    {
        std::vector<QSizeF> sizes { QSizeF(612, 792), QSizeF(612, 792), QSizeF(612, 792) };
        const LayoutResult result = layoutPages(sizes, ViewMode::SinglePage, 1, 1.0, 0, 8, 8);
        QCOMPARE(result.pageSlots.size(), size_t(1));
        QCOMPARE(result.pageSlots.front().pageIndex, 1);
    }

    void continuousLayoutStacksAllPages()
    {
        std::vector<QSizeF> sizes { QSizeF(612, 792), QSizeF(612, 792) };
        const LayoutResult result = layoutPages(sizes, ViewMode::Continuous, 0, 1.0, 0, 8, 8);
        QCOMPARE(result.pageSlots.size(), size_t(2));
        QVERIFY(result.pageSlots[0].rect.top() < result.pageSlots[1].rect.top());
    }

    void twoPageLayoutPutsTwoPagesSideBySide()
    {
        std::vector<QSizeF> sizes { QSizeF(612, 792), QSizeF(612, 792) };
        const LayoutResult result = layoutPages(sizes, ViewMode::TwoPages, 0, 1.0, 0, 8, 8);
        QCOMPARE(result.pageSlots.size(), size_t(2));
        QVERIFY(result.pageSlots[0].rect.right() < result.pageSlots[1].rect.left());
    }

    void fitZoomShrinksLargePage()
    {
        const qreal zoom = fitZoom(QSizeF(612, 792), QSizeF(400, 400), 0, false, false);
        QVERIFY(zoom < 0.7);
        QVERIFY(zoom > 0.1);
    }

    void parsePageRangesBasic()
    {
        std::vector<int> pages;
        QVERIFY(parsePageRanges(QStringLiteral("1-3,5"), 10, pages));
        QCOMPARE(pages.size(), size_t(4));
        QCOMPARE(pages[0], 0);
        QCOMPARE(pages[1], 1);
        QCOMPARE(pages[2], 2);
        QCOMPARE(pages[3], 4);
    }

    void parsePageRangesRejectsOutOfRange()
    {
        std::vector<int> pages;
        QVERIFY(!parsePageRanges(QStringLiteral("1-99"), 10, pages));
        QVERIFY(!parsePageRanges(QStringLiteral("abc"), 10, pages));
        QVERIFY(!parsePageRanges(QString(), 10, pages));
    }
};

QTEST_MAIN(TestPageLayout)
#include "test_pagelayout.moc"
