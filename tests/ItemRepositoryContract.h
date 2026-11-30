#pragma once

#include <QtTest>

#include <cstdint>
#include <string>
#include <vector>

#include "storage/IItemRepository.h"

// Контракт IItemRepository: ті самі перевірки виконуються і на фейку, і на SQLite.
// Функції викликаються зі слотів; QVERIFY у них реєструє збій тесту.
namespace notebar::test::contract {

using Ids = std::vector<std::int64_t>;

inline ClipItem makeItem(ItemKind kind, const std::string& payload, std::int64_t createdAt) {
    ClipItem item;
    item.kind = kind;
    if (kind == ItemKind::Image) {
        item.imagePath = payload + ".png";
    } else {
        item.content = payload;
    }
    item.hash = "hash-" + payload;
    item.createdAt = createdAt;
    return item;
}

inline Ids idsOf(const std::vector<ClipItem>& items) {
    Ids result;
    for (const ClipItem& item : items) {
        result.push_back(item.id);
    }
    return result;
}

inline void addAssignsIncreasingIdsAndRoundTrips(IItemRepository& repo) {
    const std::int64_t first = repo.add(makeItem(ItemKind::Text, "one", 100));
    const std::int64_t second = repo.add(makeItem(ItemKind::Text, "two", 200));
    QVERIFY(first > 0);
    QVERIFY(second > first);

    ClipItem expected = makeItem(ItemKind::Text, "one", 100);
    expected.id = first;
    const std::optional<ClipItem> loaded = repo.get(first);
    QVERIFY(loaded.has_value());
    QVERIFY(*loaded == expected);
    QVERIFY(!repo.get(second + 100).has_value());
}

inline void roundTripsAllKindsAndOptionalFields(IItemRepository& repo) {
    ClipItem text = makeItem(ItemKind::Text, "привіт", 10);
    text.expiresAt = 500;
    ClipItem url = makeItem(ItemKind::Url, "https://example.com", 20);
    url.pinned = true;
    ClipItem image = makeItem(ItemKind::Image, "abc", 30);

    for (ClipItem* item : {&text, &url, &image}) {
        item->id = repo.add(*item);
        const std::optional<ClipItem> loaded = repo.get(item->id);
        QVERIFY(loaded.has_value());
        QVERIFY(*loaded == *item);
    }
}

inline void listsNewestFirstWithIdTieBreak(IItemRepository& repo) {
    const std::int64_t a = repo.add(makeItem(ItemKind::Text, "a", 100));
    const std::int64_t b = repo.add(makeItem(ItemKind::Text, "b", 300));
    const std::int64_t c = repo.add(makeItem(ItemKind::Text, "c", 300));
    const std::int64_t d = repo.add(makeItem(ItemKind::Text, "d", 200));

    ItemQuery query;
    const Ids newest{c, b, d, a};
    QVERIFY(idsOf(repo.list(query)) == newest);

    query.order = SortOrder::OldestFirst;
    const Ids oldest{a, d, b, c};
    QVERIFY(idsOf(repo.list(query)) == oldest);
}

inline void filtersByKind(IItemRepository& repo) {
    const std::int64_t text1 = repo.add(makeItem(ItemKind::Text, "t1", 1));
    const std::int64_t url = repo.add(makeItem(ItemKind::Url, "https://a.example", 2));
    const std::int64_t image = repo.add(makeItem(ItemKind::Image, "img", 3));
    const std::int64_t text2 = repo.add(makeItem(ItemKind::Text, "t2", 4));

    ItemQuery query;
    query.filter.kind = ItemKind::Text;
    const Ids texts{text2, text1};
    QVERIFY(idsOf(repo.list(query)) == texts);

    query.filter.kind = ItemKind::Url;
    const Ids urls{url};
    QVERIFY(idsOf(repo.list(query)) == urls);

    query.filter.kind = ItemKind::Image;
    const Ids images{image};
    QVERIFY(idsOf(repo.list(query)) == images);
}

inline void filtersByDateRangeInclusive(IItemRepository& repo) {
    const std::int64_t a = repo.add(makeItem(ItemKind::Text, "a", 100));
    const std::int64_t b = repo.add(makeItem(ItemKind::Text, "b", 200));
    const std::int64_t c = repo.add(makeItem(ItemKind::Text, "c", 300));
    const std::int64_t d = repo.add(makeItem(ItemKind::Text, "d", 400));

    ItemQuery query;
    query.filter.createdFrom = 200;
    query.filter.createdTo = 300;
    const Ids middle{c, b};
    QVERIFY(idsOf(repo.list(query)) == middle);

    query.filter.createdTo.reset();
    const Ids fromOnly{d, c, b};
    QVERIFY(idsOf(repo.list(query)) == fromOnly);

    query.filter.createdFrom.reset();
    query.filter.createdTo = 200;
    const Ids toOnly{b, a};
    QVERIFY(idsOf(repo.list(query)) == toOnly);

    query.filter.createdFrom = 1000;
    query.filter.createdTo.reset();
    QVERIFY(repo.list(query).empty());
}

inline void pagesWithLimitAndOffset(IItemRepository& repo) {
    std::vector<std::int64_t> created; // у порядку додавання, час зростає
    for (int i = 1; i <= 5; ++i) {
        created.push_back(repo.add(makeItem(ItemKind::Text, "n" + std::to_string(i), i)));
    }
    // Від нових до старих: created[4], [3], [2], [1], [0].

    ItemQuery query;
    query.limit = 2;
    const Ids firstPage{created[4], created[3]};
    QVERIFY(idsOf(repo.list(query)) == firstPage);

    query.offset = 2;
    const Ids secondPage{created[2], created[1]};
    QVERIFY(idsOf(repo.list(query)) == secondPage);

    query.limit = 0; // лише offset
    query.offset = 3;
    const Ids rest{created[1], created[0]};
    QVERIFY(idsOf(repo.list(query)) == rest);

    query.limit = 10;
    query.offset = 4;
    const Ids last{created[0]};
    QVERIFY(idsOf(repo.list(query)) == last);

    query.offset = 10;
    QVERIFY(repo.list(query).empty());
}

inline void pinnedFirstAndPinnedFilter(IItemRepository& repo) {
    const std::int64_t old = repo.add(makeItem(ItemKind::Text, "old", 100));
    const std::int64_t mid = repo.add(makeItem(ItemKind::Text, "mid", 200));
    const std::int64_t fresh = repo.add(makeItem(ItemKind::Text, "fresh", 300));
    QVERIFY(repo.pin(old));

    ItemQuery query;
    query.pinnedFirst = true;
    const Ids newestPinnedFirst{old, fresh, mid};
    QVERIFY(idsOf(repo.list(query)) == newestPinnedFirst);

    query.order = SortOrder::OldestFirst;
    const Ids oldestPinnedFirst{old, mid, fresh};
    QVERIFY(idsOf(repo.list(query)) == oldestPinnedFirst);

    ItemQuery pinnedOnly;
    pinnedOnly.filter.pinned = true;
    const Ids onlyPinned{old};
    QVERIFY(idsOf(repo.list(pinnedOnly)) == onlyPinned);

    pinnedOnly.filter.pinned = false;
    const Ids notPinned{fresh, mid};
    QVERIFY(idsOf(repo.list(pinnedOnly)) == notPinned);
}

inline void pinAndUnpinManageExpiry(IItemRepository& repo) {
    ClipItem item = makeItem(ItemKind::Text, "x", 100);
    item.expiresAt = 999;
    const std::int64_t id = repo.add(item);

    QVERIFY(repo.pin(id));
    std::optional<ClipItem> loaded = repo.get(id);
    QVERIFY(loaded.has_value());
    QVERIFY(loaded->pinned);
    QVERIFY(!loaded->expiresAt.has_value());

    QVERIFY(repo.unpin(id, 777));
    loaded = repo.get(id);
    QVERIFY(loaded.has_value());
    QVERIFY(!loaded->pinned);
    QVERIFY(loaded->expiresAt == std::optional<std::int64_t>(777));

    QVERIFY(repo.unpin(id, std::nullopt));
    loaded = repo.get(id);
    QVERIFY(loaded.has_value());
    QVERIFY(!loaded->expiresAt.has_value());

    QVERIFY(!repo.pin(id + 100));
    QVERIFY(!repo.unpin(id + 100, 1));
}

inline void updateReplacesFields(IItemRepository& repo) {
    ClipItem item = makeItem(ItemKind::Text, "old", 100);
    item.id = repo.add(item);

    item.content = "new";
    item.hash = "hash-new";
    item.expiresAt = 900;
    QVERIFY(repo.update(item));

    const std::optional<ClipItem> loaded = repo.get(item.id);
    QVERIFY(loaded.has_value());
    QVERIFY(*loaded == item);

    ClipItem ghost = item;
    ghost.id = item.id + 100;
    QVERIFY(!repo.update(ghost));
}

inline void removeDeletesOnlyTheTarget(IItemRepository& repo) {
    const std::int64_t keep = repo.add(makeItem(ItemKind::Text, "keep", 1));
    const std::int64_t drop = repo.add(makeItem(ItemKind::Text, "drop", 2));

    QVERIFY(repo.remove(drop));
    QVERIFY(!repo.get(drop).has_value());
    QVERIFY(repo.get(keep).has_value());
    QVERIFY(!repo.remove(drop));
    QCOMPARE(repo.count(ItemFilter{}), std::size_t{1});
}

inline void countsMatchingItems(IItemRepository& repo) {
    const std::int64_t text = repo.add(makeItem(ItemKind::Text, "t", 10));
    repo.add(makeItem(ItemKind::Url, "https://a.example", 20));
    repo.add(makeItem(ItemKind::Image, "i", 30));
    QVERIFY(repo.pin(text));

    QCOMPARE(repo.count(ItemFilter{}), std::size_t{3});

    ItemFilter byKind;
    byKind.kind = ItemKind::Url;
    QCOMPARE(repo.count(byKind), std::size_t{1});

    ItemFilter pinned;
    pinned.pinned = true;
    QCOMPARE(repo.count(pinned), std::size_t{1});

    ItemFilter range;
    range.createdFrom = 15;
    range.createdTo = 30;
    QCOMPARE(repo.count(range), std::size_t{2});
}

inline void findsByHashAndCountsImageReferences(IItemRepository& repo) {
    ClipItem older = makeItem(ItemKind::Text, "same", 100);
    ClipItem newer = makeItem(ItemKind::Text, "same", 200);
    older.id = repo.add(older);
    newer.id = repo.add(newer);

    const std::optional<ClipItem> found = repo.findByHash("hash-same");
    QVERIFY(found.has_value());
    QVERIFY(found->id == newer.id); // найновіший
    QVERIFY(!repo.findByHash("hash-missing").has_value());

    const std::int64_t first = repo.add(makeItem(ItemKind::Image, "pic", 300));
    repo.add(makeItem(ItemKind::Image, "pic", 400));
    QCOMPARE(repo.countByImagePath("pic.png"), std::size_t{2});
    QVERIFY(repo.remove(first));
    QCOMPARE(repo.countByImagePath("pic.png"), std::size_t{1});
    QCOMPARE(repo.countByImagePath("missing.png"), std::size_t{0});
}

inline void rejectsInvalidItems(IItemRepository& repo) {
    const auto rejects = [&repo](const ClipItem& item) {
        try {
            repo.add(item);
        } catch (const InvalidItemError&) {
            return true;
        }
        return false;
    };

    ClipItem emptyText = makeItem(ItemKind::Text, "x", 1);
    emptyText.content.clear();
    QVERIFY(rejects(emptyText));

    ClipItem imageWithoutPath = makeItem(ItemKind::Image, "x", 1);
    imageWithoutPath.imagePath.clear();
    QVERIFY(rejects(imageWithoutPath));

    ClipItem imageWithText = makeItem(ItemKind::Image, "x", 1);
    imageWithText.content = "text";
    QVERIFY(rejects(imageWithText));

    ClipItem textWithImage = makeItem(ItemKind::Text, "x", 1);
    textWithImage.imagePath = "x.png";
    QVERIFY(rejects(textWithImage));

    ClipItem withoutHash = makeItem(ItemKind::Text, "x", 1);
    withoutHash.hash.clear();
    QVERIFY(rejects(withoutHash));

    ClipItem negativeTime = makeItem(ItemKind::Text, "x", -1);
    QVERIFY(rejects(negativeTime));

    ClipItem pinnedWithExpiry = makeItem(ItemKind::Text, "x", 1);
    pinnedWithExpiry.pinned = true;
    pinnedWithExpiry.expiresAt = 5;
    QVERIFY(rejects(pinnedWithExpiry));

    QCOMPARE(repo.count(ItemFilter{}), std::size_t{0});

    // update теж перевіряє інваріанти і не псує збережений запис.
    ClipItem valid = makeItem(ItemKind::Text, "valid", 1);
    valid.id = repo.add(valid);
    ClipItem broken = valid;
    broken.content.clear();
    bool threw = false;
    try {
        repo.update(broken);
    } catch (const InvalidItemError&) {
        threw = true;
    }
    QVERIFY(threw);
    const std::optional<ClipItem> loaded = repo.get(valid.id);
    QVERIFY(loaded.has_value());
    QVERIFY(*loaded == valid);
}

} // namespace notebar::test::contract