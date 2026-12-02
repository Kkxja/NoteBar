#include <QtTest>

#include <algorithm>
#include <filesystem>
#include <string>

#include "FakeItemRepository.h"
#include "TestSupport.h"
#include "services/ClipboardService.h"
#include "storage/Crypto.h"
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

ClipboardContent textContent(const std::string& text) {
    ClipboardContent content;
    content.text = text;
    return content;
}

ClipboardContent pngContent(const crypto::Bytes& png) {
    ClipboardContent content;
    content.png = png;
    return content;
}

std::string sha256Hex(const std::string& text) {
    return crypto::toHex(crypto::sha256(text));
}

std::size_t countFiles(const fs::path& directory) {
    if (!fs::exists(directory)) {
        return 0;
    }
    return static_cast<std::size_t>(std::count_if(
        fs::directory_iterator(directory), fs::directory_iterator(),
        [](const fs::directory_entry& entry) { return entry.is_regular_file(); }));
}

// Фейковий репозиторій, справжній ImageStore у тимчасовому каталозі, керований час.
struct Fixture {
    QTemporaryDir directory;
    notebar::test::FakeItemRepository repository;
    ImageStore images;
    std::int64_t now = 1000;
    ClipboardService service;

    explicit Fixture(const ClipboardPolicy& policy = ClipboardPolicy{})
        : images(test::toPath(directory.path()) / "images"),
          service(repository, images, policy, [this] { return now; }) {}

    fs::path imagesDir() const { return images.directory(); }
};

} // namespace

class TestClipboardService : public QObject {
    Q_OBJECT

private slots:
    void savesPlainText();
    void savesUrlTrimmed();
    void ignoresEmptyAndBlankContent();
    void ignoresOwnWritesAndExcludedContent();
    void ignoresTooLargeText();
    void savesImageWhenThereIsNoText();
    void prefersTextOverImage();
    void ignoresUnsupportedAndOversizedImages();
    void refreshesDuplicatesByDefault();
    void keepsDuplicatesWhenConfigured();
    void setsAndRefreshesExpiryForUnpinnedItems();
    void worksEndToEndOnSqlite();
};

void TestClipboardService::savesPlainText() {
    Fixture f;
    const CaptureResult result = f.service.handle(textContent("hello world"));

    QVERIFY(result.outcome == CaptureOutcome::Added);
    QVERIFY(result.itemId.has_value());
    const std::optional<ClipItem> item = f.repository.get(*result.itemId);
    QVERIFY(item.has_value());
    QVERIFY(item->kind == ItemKind::Text);
    QCOMPARE(QString::fromStdString(item->content), QStringLiteral("hello world"));
    QCOMPARE(QString::fromStdString(item->hash), QString::fromStdString(sha256Hex("hello world")));
    QVERIFY(item->createdAt == 1000);
    QVERIFY(!item->pinned);
    QVERIFY(!item->expiresAt.has_value());
}

void TestClipboardService::savesUrlTrimmed() {
    Fixture f;
    const CaptureResult result = f.service.handle(textContent("  https://example.com/a \n"));

    QVERIFY(result.outcome == CaptureOutcome::Added);
    const std::optional<ClipItem> item = f.repository.get(*result.itemId);
    QVERIFY(item.has_value());
    QVERIFY(item->kind == ItemKind::Url);
    QCOMPARE(QString::fromStdString(item->content), QStringLiteral("https://example.com/a"));
    QCOMPARE(QString::fromStdString(item->hash),
             QString::fromStdString(sha256Hex("https://example.com/a")));
}

void TestClipboardService::ignoresEmptyAndBlankContent() {
    Fixture f;
    QVERIFY(f.service.handle(ClipboardContent{}).outcome == CaptureOutcome::IgnoredEmpty);
    QVERIFY(f.service.handle(textContent("")).outcome == CaptureOutcome::IgnoredEmpty);
    QVERIFY(f.service.handle(textContent("  \t\r\n ")).outcome == CaptureOutcome::IgnoredEmpty);
    QVERIFY(f.service.handle(pngContent({})).outcome == CaptureOutcome::IgnoredEmpty);
    QCOMPARE(f.repository.count(ItemFilter{}), std::size_t{0});
}

void TestClipboardService::ignoresOwnWritesAndExcludedContent() {
    Fixture f;

    ClipboardContent own = textContent("secret");
    own.ownedByThisProcess = true;
    QVERIFY(f.service.handle(own).outcome == CaptureOutcome::IgnoredOwn);

    ClipboardContent excluded = textContent("secret");
    excluded.excludedFromMonitoring = true;
    QVERIFY(f.service.handle(excluded).outcome == CaptureOutcome::IgnoredExcluded);

    ClipboardContent excludedImage = pngContent(makePng(1));
    excludedImage.excludedFromMonitoring = true;
    QVERIFY(f.service.handle(excludedImage).outcome == CaptureOutcome::IgnoredExcluded);

    ClipboardContent both = own;
    both.excludedFromMonitoring = true;
    QVERIFY(f.service.handle(both).outcome == CaptureOutcome::IgnoredOwn);

    QCOMPARE(f.repository.count(ItemFilter{}), std::size_t{0});
    QCOMPARE(countFiles(f.imagesDir()), std::size_t{0}); // картинку навіть не збережено
}

void TestClipboardService::ignoresTooLargeText() {
    ClipboardPolicy policy;
    policy.maxTextBytes = 10;
    Fixture f(policy);

    QVERIFY(f.service.handle(textContent("01234567890")).outcome == CaptureOutcome::IgnoredTooLarge);
    QVERIFY(f.service.handle(textContent("0123456789")).outcome == CaptureOutcome::Added);
    QCOMPARE(f.repository.count(ItemFilter{}), std::size_t{1});
}

void TestClipboardService::savesImageWhenThereIsNoText() {
    Fixture f;
    const crypto::Bytes png = makePng(3);
    const CaptureResult result = f.service.handle(pngContent(png));

    QVERIFY(result.outcome == CaptureOutcome::Added);
    const std::optional<ClipItem> item = f.repository.get(*result.itemId);
    QVERIFY(item.has_value());
    QVERIFY(item->kind == ItemKind::Image);
    QVERIFY(item->content.empty());
    QCOMPARE(QString::fromStdString(item->imagePath), QString::fromStdString(item->hash + ".png"));
    QVERIFY(f.images.exists(item->imagePath));
    QVERIFY(f.images.verify(item->imagePath));
}

void TestClipboardService::prefersTextOverImage() {
    Fixture f;
    ClipboardContent content = textContent("table cells");
    content.png = makePng(4); // Excel кладе в буфер і текст, і малюнок

    const CaptureResult result = f.service.handle(content);
    QVERIFY(result.outcome == CaptureOutcome::Added);
    QVERIFY(f.repository.get(*result.itemId)->kind == ItemKind::Text);
    QCOMPARE(countFiles(f.imagesDir()), std::size_t{0});

    // Порожній текст не заважає зберегти картинку.
    ClipboardContent blankWithImage = textContent("   ");
    blankWithImage.png = makePng(5);
    QVERIFY(f.service.handle(blankWithImage).outcome == CaptureOutcome::Added);
    QCOMPARE(countFiles(f.imagesDir()), std::size_t{1});
}

void TestClipboardService::ignoresUnsupportedAndOversizedImages() {
    ClipboardPolicy policy;
    policy.maxImageBytes = 100;
    Fixture f(policy);

    const crypto::Bytes notPng{1, 2, 3, 4, 5, 6, 7, 8, 9};
    QVERIFY(f.service.handle(pngContent(notPng)).outcome == CaptureOutcome::IgnoredUnsupported);
    QVERIFY(f.service.handle(pngContent(makePng(1, 200))).outcome == CaptureOutcome::IgnoredTooLarge);
    QCOMPARE(f.repository.count(ItemFilter{}), std::size_t{0});
    QCOMPARE(countFiles(f.imagesDir()), std::size_t{0});
}

void TestClipboardService::refreshesDuplicatesByDefault() {
    Fixture f;
    const CaptureResult first = f.service.handle(textContent("same"));
    QVERIFY(first.outcome == CaptureOutcome::Added);

    f.now = 2000;
    const CaptureResult second = f.service.handle(textContent("same"));
    QVERIFY(second.outcome == CaptureOutcome::Refreshed);
    QVERIFY(second.itemId == first.itemId);
    QCOMPARE(f.repository.count(ItemFilter{}), std::size_t{1});
    QVERIFY(f.repository.get(*first.itemId)->createdAt == 2000);

    // Закріплений запис лишається закріпленим.
    QVERIFY(f.repository.pin(*first.itemId));
    f.now = 3000;
    QVERIFY(f.service.handle(textContent("same")).outcome == CaptureOutcome::Refreshed);
    const std::optional<ClipItem> pinned = f.repository.get(*first.itemId);
    QVERIFY(pinned.has_value());
    QVERIFY(pinned->pinned);
    QVERIFY(pinned->createdAt == 3000);
    QVERIFY(!pinned->expiresAt.has_value());

    // Те саме для зображень.
    const CaptureResult image1 = f.service.handle(pngContent(makePng(7)));
    f.now = 4000;
    const CaptureResult image2 = f.service.handle(pngContent(makePng(7)));
    QVERIFY(image2.outcome == CaptureOutcome::Refreshed);
    QVERIFY(image2.itemId == image1.itemId);
}

void TestClipboardService::keepsDuplicatesWhenConfigured() {
    ClipboardPolicy policy;
    policy.duplicates = DuplicatePolicy::KeepSeparate;
    Fixture f(policy);

    const CaptureResult first = f.service.handle(textContent("same"));
    f.now = 2000;
    const CaptureResult second = f.service.handle(textContent("same"));
    QVERIFY(first.outcome == CaptureOutcome::Added);
    QVERIFY(second.outcome == CaptureOutcome::Added);
    QVERIFY(first.itemId != second.itemId);
    QCOMPARE(f.repository.count(ItemFilter{}), std::size_t{2});

    // Два записи з однаковою картинкою ділять один файл.
    const CaptureResult image1 = f.service.handle(pngContent(makePng(8)));
    const CaptureResult image2 = f.service.handle(pngContent(makePng(8)));
    QVERIFY(image1.itemId != image2.itemId);
    const std::string path = f.repository.get(*image1.itemId)->imagePath;
    QCOMPARE(f.repository.countByImagePath(path), std::size_t{2});
    QCOMPARE(countFiles(f.imagesDir()), std::size_t{1});
}

void TestClipboardService::setsAndRefreshesExpiryForUnpinnedItems() {
    ClipboardPolicy policy;
    policy.unpinnedLifetimeSeconds = 100;
    Fixture f(policy);

    const CaptureResult added = f.service.handle(textContent("a"));
    QVERIFY(f.repository.get(*added.itemId)->expiresAt == std::optional<std::int64_t>(1100));

    f.now = 1500;
    QVERIFY(f.service.handle(textContent("a")).outcome == CaptureOutcome::Refreshed);
    QVERIFY(f.repository.get(*added.itemId)->expiresAt == std::optional<std::int64_t>(1600));

    QVERIFY(f.repository.pin(*added.itemId));
    f.now = 2000;
    QVERIFY(f.service.handle(textContent("a")).outcome == CaptureOutcome::Refreshed);
    QVERIFY(!f.repository.get(*added.itemId)->expiresAt.has_value());
}

void TestClipboardService::worksEndToEndOnSqlite() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database db(Database::kInMemory);
    Migrations::apply(db);
    SqliteItemRepository repository(db);
    ImageStore images(test::toPath(directory.path()) / "images");
    std::int64_t now = 100;
    ClipboardService service(repository, images, ClipboardPolicy{}, [&now] { return now; });

    QVERIFY(service.handle(textContent("first")).outcome == CaptureOutcome::Added);
    now = 200;
    QVERIFY(service.handle(textContent("https://example.com")).outcome == CaptureOutcome::Added);
    now = 300;
    QVERIFY(service.handle(pngContent(makePng(1))).outcome == CaptureOutcome::Added);

    const std::vector<ClipItem> items = repository.list(ItemQuery{});
    QVERIFY(items.size() == 3);
    QVERIFY(items[0].kind == ItemKind::Image);
    QVERIFY(items[1].kind == ItemKind::Url);
    QVERIFY(items[2].kind == ItemKind::Text);
    QCOMPARE(repository.countByImagePath(items[0].imagePath), std::size_t{1});
    QVERIFY(images.verify(items[0].imagePath));
}

QTEST_APPLESS_MAIN(TestClipboardService)
#include "test_clipboard_service.moc"