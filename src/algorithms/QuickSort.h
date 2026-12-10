#pragma once

#include <iterator>
#include <utility>

namespace notebar {

template <typename RandomIt, typename Compare>
void quickSort(RandomIt first, RandomIt last, Compare compare) {
    const auto length = last - first;
    if (length < 2) {
        return;
    }

    using Value = typename std::iterator_traits<RandomIt>::value_type;
    Value pivot = *(first + length / 2);
    RandomIt left = first;
    RandomIt right = last - 1;
    while (left <= right) {
        while (compare(*left, pivot)) {
            ++left;
        }
        while (compare(pivot, *right)) {
            --right;
        }
        if (left <= right) {
            std::iter_swap(left, right);
            ++left;
            if (right == first) {
                break;
            }
            --right;
        }
    }

    if (first < right + 1) {
        quickSort(first, right + 1, compare);
    }
    if (left < last) {
        quickSort(left, last, compare);
    }
}

template <typename RandomIt>
void quickSort(RandomIt first, RandomIt last) {
    using Value = typename std::iterator_traits<RandomIt>::value_type;
    quickSort(first, last, [](const Value& a, const Value& b) { return a < b; });
}

} // namespace notebar
