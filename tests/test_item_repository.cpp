#include <QtTest>

#include <filesystem>

#include "FakeItemRepository.h"
#include "ItemRepositoryContract.h"
#include "TestSupport.h"
#include "storage/Database.h"
#include "storage/Migrations.h"
#include "storage/SqliteItemRepository.h"

namespace fs = std::filesystem;
using namespace notebar;
namespace contract = notebar::test::contract;

namespace {

// Справжня база в пам'яті з накоченою схемою.
struct SqliteFixture {
    Database db{Database::kInMemory};
    SqliteItemRepository repository{db};

    SqliteFixture() { Migrations::apply(db); }
};

} // namespace

// ------------------------------------------------ фейк у пам'яті

class TestFakeItemRepository : public QObject {
    Q_OBJECT

private slots:
    void addAssignsIncreasingIdsAndRoundTrips() {
        notebar::test::FakeItemRepository repo;
        contract::addAssignsIncreasingIdsAndRoundTrips(repo);
    }
    void roundTripsAllKindsAndOptionalFields() {
        notebar::test::FakeItemRepository repo;
        contract::roundTripsAllKindsAndOptionalFields(repo);
    }
    void listsNewestFirstWithIdTieBreak() {
        notebar::test::FakeItemRepository repo;
        contract::listsNewestFirstWithIdTieBreak(repo);
    }
    void filtersByKind() {
        notebar::test::FakeItemRepository repo;
        contract::filtersByKind(repo);
    }
    void filtersByDateRangeInclusive() {
        notebar::test::FakeItemRepository repo;
        contract::filtersByDateRangeInclusive(repo);
    }
    void pagesWithLimitAndOffset() {
        notebar::test::FakeItemRepository repo;
        contract::pagesWithLimitAndOffset(repo);
    }
    void pinnedFirstAndPinnedFilter() {
        notebar::test::FakeItemRepository repo;
        contract::pinnedFirstAndPinnedFilter(repo);
    }
    void pinAndUnpinManageExpiry() {
        notebar::test::FakeItemRepository repo;
        contract::pinAndUnpinManageExpiry(repo);
    }
    void updateReplacesFields() {
        notebar::test::FakeItemRepository repo;
        contract::updateReplacesFields(repo);
    }
    void removeDeletesOnlyTheTarget() {
        notebar::test::FakeItemRepository repo;
        contract::removeDeletesOnlyTheTarget(repo);
    }
    void countsMatchingItems() {
        notebar::test::FakeItemRepository repo;
        contract::countsMatchingItems(repo);
    }
    void findsByHashAndCountsImageReferences() {
        notebar::test::FakeItemRepository repo;
        contract::findsByHashAndCountsImageReferences(repo);
    }
    void rejectsInvalidItems() {
        notebar::test::FakeItemRepository repo;
        contract::rejectsInvalidItems(repo);
    }
};

// ------------------------------------------------ справжній SQLite

class TestSqliteItemRepository : public QObject {
    Q_OBJECT

private slots:
    void addAssignsIncreasingIdsAndRoundTrips() {
        SqliteFixture f;
        contract::addAssignsIncreasingIdsAndRoundTrips(f.repository);
    }
    void roundTripsAllKindsAndOptionalFields() {
        SqliteFixture f;
        contract::roundTripsAllKindsAndOptionalFields(f.repository);
    }
    void listsNewestFirstWithIdTieBreak() {
        SqliteFixture f;
        contract::listsNewestFirstWithIdTieBreak(f.repository);
    }
    void filtersByKind() {
        SqliteFixture f;
        contract::filtersByKind(f.repository);
    }
    void filtersByDateRangeInclusive() {
        SqliteFixture f;
        contract::filtersByDateRangeInclusive(f.repository);
    }
    void pagesWithLimitAndOffset() {
        SqliteFixture f;
        contract::pagesWithLimitAndOffset(f.repository);
    }
    void pinnedFirstAndPinnedFilter() {
        SqliteFixture f;
        contract::pinnedFirstAndPinnedFilter(f.repository);
    }
    void pinAndUnpinManageExpiry() {
        SqliteFixture f;
        contract::pinAndUnpinManageExpiry(f.repository);
    }
    void updateReplacesFields() {
        SqliteFixture f;
        contract::updateReplacesFields(f.repository);
    }
    void removeDeletesOnlyTheTarget() {
        SqliteFixture f;
        contract::removeDeletesOnlyTheTarget(f.repository);
    }
    void countsMatchingItems() {
        SqliteFixture f;
        contract::countsMatchingItems(f.repository);
    }
    void findsByHashAndCountsImageReferences() {
        SqliteFixture f;
        contract::findsByHashAndCountsImageReferences(f.repository);
    }
    void rejectsInvalidItems() {
        SqliteFixture f;
        contract::rejectsInvalidItems(f.repository);
    }

    // Лише для справжньої бази:
    void dataSurvivesReopeningTheFile();
    void hostileHashIsTreatedAsData();
    void searchesFullTextAndUpdatesIndex();
    void storesAndFiltersFolders();
    void isolatesRecordsByUser();
};

void TestSqliteItemRepository::dataSurvivesReopeningTheFile() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const fs::path file = test::toPath(directory.path()) / "items.db";

    std::int64_t id = 0;
    {
        Database db(file);
        Migrations::apply(db);
        SqliteItemRepository repository(db);
        id = repository.add(contract::makeItem(ItemKind::Url, "https://example.com", 42));
    }

    Database db(file);
    SqliteItemRepository repository(db);
    const std::optional<ClipItem> loaded = repository.get(id);
    QVERIFY(loaded.has_value());
    QCOMPARE(QString::fromStdString(loaded->content), QStringLiteral("https://example.com"));
    QVERIFY(loaded->createdAt == 42);
}

void TestSqliteItemRepository::hostileHashIsTreatedAsData() {
    SqliteFixture f;
    f.repository.add(contract::makeItem(ItemKind::Text, "a", 1));

    QVERIFY(!f.repository.findByHash("x'; drop table items; --").has_value());
    QCOMPARE(f.repository.count(ItemFilter{}), std::size_t{1});
}

void TestSqliteItemRepository::searchesFullTextAndUpdatesIndex() {
    SqliteFixture f;
    const std::int64_t noteId =
        f.repository.add(contract::makeItem(ItemKind::Text, "Clipboard manager", 1));
    f.repository.add(contract::makeItem(ItemKind::Url, "https://example.com/help", 2));

    ItemQuery query;
    query.searchText = "clip*";
    auto found = f.repository.list(query);
    QCOMPARE(found.size(), std::size_t{1});
    QCOMPARE(found.front().id, noteId);

    ClipItem changed = *f.repository.get(noteId);
    changed.content = "Updated record";
    QVERIFY(f.repository.update(changed));
    QVERIFY(f.repository.list(query).empty());

    query.searchText = "updated*";
    QCOMPARE(f.repository.list(query).size(), std::size_t{1});
}

void TestSqliteItemRepository::storesAndFiltersFolders() {
    SqliteFixture f;
    ClipItem first = contract::makeItem(ItemKind::Text, "one", 1);
    first.folder = "Work";
    const auto workId = f.repository.add(first);
    f.repository.add(contract::makeItem(ItemKind::Text, "two", 2));

    const auto loaded = f.repository.get(workId);
    QVERIFY(loaded.has_value());
    QCOMPARE(QString::fromStdString(loaded->folder), QStringLiteral("Work"));

    ItemQuery query;
    query.folder = "Work";
    const auto filtered = f.repository.list(query);
    QCOMPARE(filtered.size(), std::size_t{1});
    QCOMPARE(filtered.front().id, workId);
    query.foldersOnly = true;
    QCOMPARE(f.repository.list(query).size(), std::size_t{1});
    query.folder = "Other";
    QVERIFY(f.repository.list(query).empty());
}

void TestSqliteItemRepository::isolatesRecordsByUser() {
    SqliteFixture f;
    const auto defaultId = f.repository.add(contract::makeItem(ItemKind::Text, "private one", 1));
    f.db.execute("insert into users(username, password_salt, password_hash, created_at) "
                 "values ('Second', 'salt', 'hash', 1)");
    const auto secondUserId = f.db.lastInsertRowId();

    f.repository.setUserId(secondUserId);
    QVERIFY(!f.repository.get(defaultId).has_value());
    const auto secondId = f.repository.add(contract::makeItem(ItemKind::Text, "private two", 2));
    QCOMPARE(f.repository.count(ItemFilter{}), std::size_t{1});
    QVERIFY(!f.repository.findByHash("hash-private one").has_value());

    f.repository.setUserId(1);
    QCOMPARE(f.repository.count(ItemFilter{}), std::size_t{1});
    QCOMPARE(f.repository.get(defaultId)->content, std::string("private one"));
    QVERIFY(!f.repository.get(secondId).has_value());
}

int main(int argc, char** argv) {
    int status = 0;
    {
        TestFakeItemRepository fake;
        status |= QTest::qExec(&fake, argc, argv);
    }
    {
        TestSqliteItemRepository sqlite;
        status |= QTest::qExec(&sqlite, argc, argv);
    }
    return status;
}

#include "test_item_repository.moc"
