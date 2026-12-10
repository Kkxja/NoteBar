#include <QtTest>

#include <vector>

#include "algorithms/QuickSort.h"

class TestQuickSort : public QObject {
    Q_OBJECT

private slots:
    void sortsMixedValues();
    void handlesDuplicatesAndEmptyRanges();
    void supportsCustomComparator();
};

void TestQuickSort::sortsMixedValues() {
    std::vector<int> values{8, -2, 4, 4, 0, 19, 1};
    notebar::quickSort(values.begin(), values.end());
    QCOMPARE(values, (std::vector<int>{-2, 0, 1, 4, 4, 8, 19}));
}

void TestQuickSort::handlesDuplicatesAndEmptyRanges() {
    std::vector<int> values(32, 7);
    notebar::quickSort(values.begin(), values.end());
    QCOMPARE(values.size(), std::size_t(32));
    notebar::quickSort(values.begin(), values.begin());
    QCOMPARE(values.front(), 7);
}

void TestQuickSort::supportsCustomComparator() {
    std::vector<int> values{1, 5, 3, 2};
    notebar::quickSort(values.begin(), values.end(), std::greater<int>{});
    QCOMPARE(values, (std::vector<int>{5, 3, 2, 1}));
}

QTEST_GUILESS_MAIN(TestQuickSort)
#include "test_quicksort.moc"
