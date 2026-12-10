#include <QtTest>

#include <filesystem>
#include <string>

#include "FakeItemRepository.h"
#include "TestSupport.h"
#include "services/ItemService.h"
#include "services/TextItem.h"
#include "storage/Database.h"
#include "storage/ImageStore.h"
#include "storage/Migrations.h"
#include "storage/SqliteItemRepository.h"

namespace fs = std::filesystem;
using namespace notebar;

namespace {

crypto::Bytes makePng(std::uint8_t seed, std::size_t payload = 64) {
    crypto::Bytes bytes{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    for (std::size_t i = 0; i < payload; ++i) {
        bytes.push_back(static_cast<std::uint8_t>(seed + i));
    }
    return bytes;
}

// Фейковий репозиторій, справжній ImageStore у тимчасовому каталозі, керований час.
struct Fixture {
    QTemporaryDir directory;
    notebar::test::FakeItemRepository repository;
    ImageStore images;
    std::int64_t now = 1000;
    ItemService service;

    explicit Fixture(const ItemPolicy& policy = ItemPolicy{})
        : images(test::toPath(directory.path()) / "images"),
          service(repository, images, policy, [this] { return now; }) {}

    // Зображення зберігається у файл, і додається запис на нього. Однакові seed
    // дають спільний файл для кількох записів.
    std::int64_t addImage(std::uint8_t seed) {
        const StoredImage stored = images.save(makePng(seed));
        ClipItem item;
        item.kind = ItemKind::Image;
        item.imagePath = stored.fileName;
        item.hash = stored.hash;
        item.createdAt = now;
        return repository.add(item);
    }
};

} // namespace

class TestItemService : public QObject {
    Q_OBJECT

private slots:
    void addsNotesAndClassifiesUrls();
    void pinAndUnpinManageExpiry();
    void removeDeletesUnreferencedImageFile();
    void removeKeepsImageFileSharedWithAnotherItem();
    void removeToleratesBrokenImagePath();
    void removeOfMissingItemDoesNothing();
    void editChangesTextKindAndHash();
    void editKeepsPinnedItemWithoutExpiry();
    void editRejectsInvalidRequests();
    void assignsAndValidatesFolderNames();
    void worksEndToEndOnSqlite();
};

void TestItemService::addsNotesAndClassifiesUrls() {
    ItemPolicy policy;
    policy.unpinnedLifetimeSeconds = 100;
    policy.maxTextBytes = 25;
    Fixture f(policy);

    const AddTextResult note = f.service.addText("my note");
    QVERIFY(note.outcome == TextOutcome::Ok);
    QVERIFY(note.id.has_value());
    const std::optional<ClipItem> noteItem = f.repository.get(*note.id);
    QVERIFY(noteItem.has_value());
    QVERIFY(noteItem->kind == ItemKind::Text);
    QVERIFY(noteItem->createdAt == 1000);
    QVERIFY(!noteItem->pinned);
    QVERIFY(noteItem->expiresAt == std::optional<std::int64_t>(1100));

    const AddTextResult link = f.service.addText(" https://example.com ");
    QVERIFY(link.outcome == TextOutcome::Ok);
    const std::optional<ClipItem> linkItem = f.repository.get(*link.id);
    QVERIFY(linkItem.has_value());
    QVERIFY(linkItem->kind == ItemKind::Url);
    QCOMPARE(QString::fromStdString(linkItem->content), QStringLiteral("https://example.com"));

    const AddTextResult pinned = f.service.addText("keep me", true);
    QVERIFY(pinned.outcome == TextOutcome::Ok);
    const std::optional<ClipItem> pinnedItem = f.repository.get(*pinned.id);
    QVERIFY(pinnedItem.has_value());
    QVERIFY(pinnedItem->pinned);
    QVERIFY(!pinnedItem->expiresAt.has_value());

    const AddTextResult blank = f.service.addText("  \n");
    QVERIFY(blank.outcome == TextOutcome::Empty);
    QVERIFY(!blank.id.has_value());
    QVERIFY(f.service.addText(std::string(26, 'x')).outcome == TextOutcome::TooLarge);
    QCOMPARE(f.repository.count(ItemFilter{}), std::size_t{3});
}

void TestItemService::pinAndUnpinManageExpiry() {
    ItemPolicy policy;
    policy.unpinnedLifetimeSeconds = 100;
    Fixture f(policy);
    const std::int64_t id = *f.service.addText("a").id;

    QVERIFY(f.service.pin(id));
    std::optional<ClipItem> item = f.repository.get(id);
    QVERIFY(item.has_value());
    QVERIFY(item->pinned);
    QVERIFY(!item->expiresAt.has_value());

    f.now = 2000;
    QVERIFY(f.service.unpin(id));
    item = f.repository.get(id);
    QVERIFY(item.has_value());
    QVERIFY(!item->pinned);
    QVERIFY(item->expiresAt == std::optional<std::int64_t>(2100));

    // Уже відкріплений запис не отримує новий термін.
    f.now = 3000;
    QVERIFY(f.service.unpin(id));
    QVERIFY(f.repository.get(id)->expiresAt == std::optional<std::int64_t>(2100));

    QVERIFY(!f.service.pin(id + 100));
    QVERIFY(!f.service.unpin(id + 100));

    // Без політики терміну відкріплений запис не спливає.
    Fixture noLifetime;
    const std::int64_t other = *noLifetime.service.addText("b", true).id;
    QVERIFY(noLifetime.service.unpin(other));
    QVERIFY(!noLifetime.repository.get(other)->expiresAt.has_value());
}

void TestItemService::removeDeletesUnreferencedImageFile() {
    Fixture f;
    const std::int64_t id = f.addImage(1);
    const std::string fileName = f.repository.get(id)->imagePath;
    QVERIFY(f.images.exists(fileName));

    const RemoveResult result = f.service.remove(id);
    QVERIFY(result.removed);
    QVERIFY(result.imageFileDeleted);
    QVERIFY(!f.repository.get(id).has_value());
    QVERIFY(!f.images.exists(fileName));
}

void TestItemService::removeKeepsImageFileSharedWithAnotherItem() {
    Fixture f;
    const std::int64_t first = f.addImage(2);
    const std::int64_t second = f.addImage(2); // той самий файл
    const std::string fileName = f.repository.get(first)->imagePath;

    const RemoveResult firstResult = f.service.remove(first);
    QVERIFY(firstResult.removed);
    QVERIFY(!firstResult.imageFileDeleted);
    QVERIFY(f.images.exists(fileName));

    const RemoveResult secondResult = f.service.remove(second);
    QVERIFY(secondResult.removed);
    QVERIFY(secondResult.imageFileDeleted);
    QVERIFY(!f.images.exists(fileName));
}

void TestItemService::removeToleratesBrokenImagePath() {
    Fixture f;
    ClipItem item;
    item.kind = ItemKind::Image;
    item.imagePath = "../evil.png"; // як після підміни значення в базі
    item.hash = "h";
    item.createdAt = 1;
    const std::int64_t id = f.repository.add(item);

    const RemoveResult result = f.service.remove(id); // не кидає виняток
    QVERIFY(result.removed);
    QVERIFY(!result.imageFileDeleted);
    QVERIFY(!f.repository.get(id).has_value());
}

void TestItemService::removeOfMissingItemDoesNothing() {
    Fixture f;
    const std::int64_t keep = *f.service.addText("keep").id;

    const RemoveResult result = f.service.remove(keep + 100);
    QVERIFY(!result.removed);
    QVERIFY(!result.imageFileDeleted);
    QVERIFY(f.repository.get(keep).has_value());
}

void TestItemService::editChangesTextKindAndHash() {
    ItemPolicy policy;
    policy.unpinnedLifetimeSeconds = 100;
    Fixture f(policy);
    const std::int64_t id = *f.service.addText("old text").id; // створено о 1000, термін 1100

    f.now = 5000;
    QVERIFY(f.service.editText(id, "  https://example.com/new ") == TextOutcome::Ok);

    const std::optional<ClipItem> item = f.repository.get(id);
    QVERIFY(item.has_value());
    QVERIFY(item->kind == ItemKind::Url);
    QCOMPARE(QString::fromStdString(item->content), QStringLiteral("https://example.com/new"));
    QCOMPARE(QString::fromStdString(item->hash),
             QString::fromStdString(makeTextItem("https://example.com/new")->hash));
    QVERIFY(item->createdAt == 1000);                                    // дата не змінюється
    QVERIFY(item->expiresAt == std::optional<std::int64_t>(5100));       // термін продовжено
    QVERIFY(!item->pinned);
}

void TestItemService::editKeepsPinnedItemWithoutExpiry() {
    ItemPolicy policy;
    policy.unpinnedLifetimeSeconds = 100;
    Fixture f(policy);
    const std::int64_t id = *f.service.addText("note", true).id;

    f.now = 6000;
    QVERIFY(f.service.editText(id, "edited note") == TextOutcome::Ok);

    const std::optional<ClipItem> item = f.repository.get(id);
    QVERIFY(item.has_value());
    QVERIFY(item->kind == ItemKind::Text);
    QVERIFY(item->pinned);
    QVERIFY(!item->expiresAt.has_value());
    QVERIFY(item->createdAt == 1000);
}

void TestItemService::editRejectsInvalidRequests() {
    ItemPolicy policy;
    policy.maxTextBytes = 50;
    Fixture f(policy);
    const std::int64_t textId = *f.service.addText("keep").id;
    const std::int64_t imageId = f.addImage(3);

    QVERIFY(f.service.editText(textId + 1000, "x") == TextOutcome::NotFound);
    QVERIFY(f.service.editText(imageId, "x") == TextOutcome::NotEditable);
    QVERIFY(f.service.editText(textId, "   ") == TextOutcome::Empty);
    QVERIFY(f.service.editText(textId, std::string(51, 'x')) == TextOutcome::TooLarge);

    const std::optional<ClipItem> item = f.repository.get(textId);
    QVERIFY(item.has_value());
    QCOMPARE(QString::fromStdString(item->content), QStringLiteral("keep")); // не змінився
}

void TestItemService::assignsAndValidatesFolderNames() {
    Fixture f;
    const std::int64_t id = *f.service.addText("note").id;
    QVERIFY(f.service.setFolder(id, "Projects"));
    QCOMPARE(QString::fromStdString(f.repository.get(id)->folder), QStringLiteral("Projects"));
    QVERIFY(!f.service.setFolder(id, "invalid\\path"));
    QVERIFY(!f.service.setFolder(id + 10, "Missing"));
}

void TestItemService::worksEndToEndOnSqlite() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database db(Database::kInMemory);
    Migrations::apply(db);
    SqliteItemRepository repository(db);
    ImageStore images(test::toPath(directory.path()) / "images");
    std::int64_t now = 100;
    ItemPolicy policy;
    policy.unpinnedLifetimeSeconds = 50;
    ItemService service(repository, images, policy, [&now] { return now; });

    const std::int64_t id = *service.addText("first").id;
    QVERIFY(service.pin(id));
    QVERIFY(repository.get(id)->pinned);

    now = 200;
    QVERIFY(service.unpin(id));
    QVERIFY(repository.get(id)->expiresAt == std::optional<std::int64_t>(250));

    now = 300;
    QVERIFY(service.editText(id, "https://example.com") == TextOutcome::Ok);
    QVERIFY(repository.get(id)->kind == ItemKind::Url);
    QVERIFY(repository.get(id)->expiresAt == std::optional<std::int64_t>(350));

    const StoredImage stored = images.save(makePng(9));
    ClipItem image;
    image.kind = ItemKind::Image;
    image.imagePath = stored.fileName;
    image.hash = stored.hash;
    image.createdAt = now;
    const std::int64_t imageId = repository.add(image);

    const RemoveResult removed = service.remove(imageId);
    QVERIFY(removed.removed);
    QVERIFY(removed.imageFileDeleted);
    QVERIFY(!images.exists(stored.fileName));
    QVERIFY(service.remove(id).removed);
    QCOMPARE(repository.count(ItemFilter{}), std::size_t{0});
}

QTEST_APPLESS_MAIN(TestItemService)
#include "test_item_service.moc"
