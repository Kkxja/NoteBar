#include <QtTest>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "FakeItemRepository.h"
#include "TestSupport.h"
#include "services/ExpiryCollector.h"
#include "services/ItemService.h"
#include "storage/Database.h"
#include "storage/ImageStore.h"
#include "storage/Migrations.h"
#include "storage/SqliteItemRepository.h"

namespace fs = std::filesystem;
using namespace notebar;

namespace {

using Ids = std::vector<std::int64_t>;

crypto::Bytes makePng(std::uint8_t seed, std::size_t payload = 64) {
    crypto::Bytes bytes{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    for (std::size_t i = 0; i < payload; ++i) {
        bytes.push_back(static_cast<std::uint8_t>(seed + i));
    }
    return bytes;
}

std::unique_ptr<Database> openDatabase(bool sqlite) {
    if (!sqlite) {
        return nullptr;
    }
    auto db = std::make_unique<Database>(Database::kInMemory);
    Migrations::apply(*db);
    return db;
}

std::unique_ptr<IItemRepository> makeRepository(Database* db) {
    if (db != nullptr) {
        return std::make_unique<SqliteItemRepository>(*db);
    }
    return std::make_unique<notebar::test::FakeItemRepository>();
}

// Одне й те саме середовище для фейкового і справжнього репозиторію.
struct Env {
    QTemporaryDir directory;
    std::unique_ptr<Database> db; // лише для SQLite
    std::unique_ptr<IItemRepository> repository;
    ImageStore images;
    std::int64_t now = 1000;
    ItemService items;
    ExpiryCollector collector;

    explicit Env(bool sqlite)
        : db(openDatabase(sqlite)),
          repository(makeRepository(db.get())),
          images(test::toPath(directory.path()) / "images"),
          items(*repository, images, ItemPolicy{}, [this] { return now; }),
          collector(*repository, items, images, [this] { return now; }) {}

    std::int64_t addText(const std::string& content, std::optional<std::int64_t> expiresAt,
                         bool pinned = false) {
        ClipItem item;
        item.content = content;
        item.hash = "hash-" + content;
        item.createdAt = now;
        item.pinned = pinned;
        item.expiresAt = expiresAt;
        return repository->add(item);
    }

    struct ImageItem {
        std::int64_t id = 0;
        std::string fileName;
    };

    // Однакові seed дають спільний файл для кількох записів.
    ImageItem addImage(std::uint8_t seed, std::optional<std::int64_t> expiresAt) {
        const StoredImage stored = images.save(makePng(seed));
        ClipItem item;
        item.kind = ItemKind::Image;
        item.imagePath = stored.fileName;
        item.hash = stored.hash;
        item.createdAt = now;
        item.expiresAt = expiresAt;
        return ImageItem{repository->add(item), stored.fileName};
    }
};

void addBackends() {
    QTest::addColumn<bool>("sqlite");
    QTest::newRow("fake") << false;
    QTest::newRow("sqlite") << true;
}

} // namespace

class TestExpiryCollector : public QObject {
    Q_OBJECT

private slots:
    void removesOnlyExpiredUnpinnedItems_data() { addBackends(); }
    void removesOnlyExpiredUnpinnedItems();
    void listExpiredOrdersByExpiryAndHonoursLimit_data() { addBackends(); }
    void listExpiredOrdersByExpiryAndHonoursLimit();
    void removesImageFilesOfExpiredItems_data() { addBackends(); }
    void removesImageFilesOfExpiredItems();
    void sweepsOrphanImageFiles_data() { addBackends(); }
    void sweepsOrphanImageFiles();
    void processesMoreThanOneBatch_data() { addBackends(); }
    void processesMoreThanOneBatch();
    void doesNothingOnEmptyStore_data() { addBackends(); }
    void doesNothingOnEmptyStore();
};

void TestExpiryCollector::removesOnlyExpiredUnpinnedItems() {
    QFETCH(bool, sqlite);
    Env env(sqlite);

    const std::int64_t expired = env.addText("expired", 500);
    const std::int64_t boundary = env.addText("boundary", 1000); // термін рівно зараз
    const std::int64_t future = env.addText("future", 1500);
    const std::int64_t pinned = env.addText("pinned", std::nullopt, true);
    const std::int64_t permanent = env.addText("forever", std::nullopt);

    const ExpiryReport report = env.collector.collect();

    QCOMPARE(report.expiredItems, std::size_t{2});
    QVERIFY(!env.repository->get(expired).has_value());
    QVERIFY(!env.repository->get(boundary).has_value());
    QVERIFY(env.repository->get(future).has_value());
    QVERIFY(env.repository->get(pinned).has_value());
    QVERIFY(env.repository->get(permanent).has_value());
}

void TestExpiryCollector::listExpiredOrdersByExpiryAndHonoursLimit() {
    QFETCH(bool, sqlite);
    Env env(sqlite);

    const std::int64_t late = env.addText("a", 700);
    const std::int64_t early1 = env.addText("b", 500);
    const std::int64_t early2 = env.addText("c", 500);
    env.addText("not yet", 2000);
    env.addText("pinned", std::nullopt, true);

    const auto idsOf = [](const std::vector<ClipItem>& items) {
        Ids ids;
        for (const ClipItem& item : items) {
            ids.push_back(item.id);
        }
        return ids;
    };

    const Ids all{early1, early2, late};
    QVERIFY(idsOf(env.repository->listExpired(1000, 0)) == all);

    const Ids firstTwo{early1, early2};
    QVERIFY(idsOf(env.repository->listExpired(1000, 2)) == firstTwo);

    QVERIFY(env.repository->listExpired(100, 0).empty());
}

void TestExpiryCollector::removesImageFilesOfExpiredItems() {
    QFETCH(bool, sqlite);
    Env env(sqlite);

    const Env::ImageItem solo = env.addImage(1, 500);          // єдине посилання, прострочено
    const Env::ImageItem sharedExpired = env.addImage(2, 500); // спільний файл, прострочено
    const Env::ImageItem sharedAlive = env.addImage(2, 5000);  // той самий файл, ще живий
    QVERIFY(sharedExpired.fileName == sharedAlive.fileName);

    const ExpiryReport report = env.collector.collect();

    QCOMPARE(report.expiredItems, std::size_t{2});
    QCOMPARE(report.imageFilesDeleted, std::size_t{1}); // лише файл solo
    QVERIFY(!env.images.exists(solo.fileName));
    QVERIFY(env.images.exists(sharedAlive.fileName));
    QVERIFY(env.repository->get(sharedAlive.id).has_value());
}

void TestExpiryCollector::sweepsOrphanImageFiles() {
    QFETCH(bool, sqlite);
    Env env(sqlite);

    const Env::ImageItem kept = env.addImage(3, std::nullopt);
    const StoredImage orphan = env.images.save(makePng(4)); // файл без запису
    const fs::path stranger = env.images.directory() / "notes.txt";
    {
        std::ofstream out(stranger);
        out << "not ours";
    }

    const ExpiryReport report = env.collector.collect();
    QCOMPARE(report.expiredItems, std::size_t{0});
    QCOMPARE(report.orphanFilesDeleted, std::size_t{1});
    QVERIFY(!env.images.exists(orphan.fileName));
    QVERIFY(env.images.exists(kept.fileName));
    QVERIFY(fs::exists(stranger)); // сторонні файли не чіпаємо

    const ExpiryReport again = env.collector.collect();
    QCOMPARE(again.orphanFilesDeleted, std::size_t{0}); // нічого зайвого вдруге
}

void TestExpiryCollector::processesMoreThanOneBatch() {
    QFETCH(bool, sqlite);
    Env env(sqlite);

    const std::size_t total = ExpiryCollector::kBatchSize * 2 + 50;
    for (std::size_t i = 0; i < total; ++i) {
        env.addText("item " + std::to_string(i), 500);
    }
    const std::int64_t survivor = env.addText("survivor", std::nullopt);

    const ExpiryReport report = env.collector.collect();

    QCOMPARE(report.expiredItems, total);
    QCOMPARE(env.repository->count(ItemFilter{}), std::size_t{1});
    QVERIFY(env.repository->get(survivor).has_value());
}

void TestExpiryCollector::doesNothingOnEmptyStore() {
    QFETCH(bool, sqlite);
    Env env(sqlite); // каталогу images\ ще немає

    const ExpiryReport report = env.collector.collect();
    QCOMPARE(report.expiredItems, std::size_t{0});
    QCOMPARE(report.imageFilesDeleted, std::size_t{0});
    QCOMPARE(report.orphanFilesDeleted, std::size_t{0});
}

QTEST_APPLESS_MAIN(TestExpiryCollector)
#include "test_expiry_collector.moc"