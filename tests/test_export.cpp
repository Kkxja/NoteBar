#include <QtTest>

#include <filesystem>
#include <fstream>

#include "services/ExportService.h"
#include "storage/Database.h"
#include "storage/Migrations.h"
#include "storage/SqliteItemRepository.h"

using namespace notebar;
namespace fs = std::filesystem;

namespace {
struct Fixture {
    Database db{Database::kInMemory};
    SqliteItemRepository repository{db};
    QTemporaryDir directory;
    ImageStore images{fs::path(directory.path().toStdWString()) / "images"};
    ExportService service{repository, images};
    Fixture() { Migrations::apply(db); }
};

ClipItem textItem(std::string content, std::int64_t createdAt, bool pinned = false) {
    ClipItem item;
    item.kind = ItemKind::Text;
    item.content = std::move(content);
    item.hash = crypto::toHex(crypto::sha256(item.content));
    item.createdAt = createdAt;
    item.pinned = pinned;
    if (!pinned) item.expiresAt = createdAt + 3600;
    item.folder = "Архів";
    return item;
}
}

class TestExport : public QObject {
    Q_OBJECT
private slots:
    void exportsAndImportsEncryptedItems();
    void rejectsWrongPasswordAndTamperingWithoutWriting();
    void rejectsShortPasswords();
};

void TestExport::exportsAndImportsEncryptedItems() {
    Fixture source;
    Fixture target;
    QVERIFY(source.directory.isValid());
    QVERIFY(target.directory.isValid());

    source.repository.add(textItem("Приватний текст", 100, true));
    ClipItem url = textItem("https://example.org", 150);
    url.kind = ItemKind::Url;
    url.hash = crypto::toHex(crypto::sha256(url.content));
    source.repository.add(url);
    ClipItem image;
    image.kind = ItemKind::Image;
    const crypto::Bytes png{0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 1, 2, 3};
    const StoredImage stored = source.images.save(png);
    image.imagePath = stored.fileName;
    image.hash = stored.hash;
    image.createdAt = 200;
    image.folder = "Картинки";
    source.repository.add(image);

    const fs::path archive = fs::path(source.directory.path().toStdWString()) / "backup.nbex";
    source.service.exportEncrypted(archive, "correct horse battery");
    source.service.exportEncrypted(archive, "correct horse battery");
    QVERIFY(fs::exists(archive));
    QCOMPARE(target.service.importEncrypted(archive, "correct horse battery"), std::size_t{3});

    ItemQuery query;
    const auto restored = target.repository.list(query);
    QCOMPARE(restored.size(), std::size_t{3});
    QCOMPARE(toInt(restored[0].kind), toInt(ItemKind::Image));
    QCOMPARE(restored[0].folder, std::string("Картинки"));
    QVERIFY(target.images.verify(restored[0].imagePath));
    QCOMPARE(toInt(restored[1].kind), toInt(ItemKind::Url));
    QCOMPARE(restored[1].content, std::string("https://example.org"));
    QCOMPARE(restored[2].content, std::string("Приватний текст"));
    QVERIFY(restored[2].pinned);
    QCOMPARE(restored[2].folder, std::string("Архів"));
    QCOMPARE(target.service.importEncrypted(archive, "correct horse battery"), std::size_t{0});
}

void TestExport::rejectsWrongPasswordAndTamperingWithoutWriting() {
    Fixture source;
    Fixture target;
    source.repository.add(textItem("secret", 1));
    const fs::path archive = fs::path(source.directory.path().toStdWString()) / "backup.nbex";
    source.service.exportEncrypted(archive, "correct horse battery");
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, target.service.importEncrypted(archive, "incorrect password"));
    QCOMPARE(target.repository.count({}), std::size_t{0});

    std::fstream file(archive, std::ios::binary | std::ios::in | std::ios::out);
    file.seekg(-1, std::ios::end);
    char byte = 0;
    file.read(&byte, 1);
    byte ^= 0x80;
    file.seekp(-1, std::ios::end);
    file.write(&byte, 1);
    file.close();
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, target.service.importEncrypted(archive, "correct horse battery"));
    QCOMPARE(target.repository.count({}), std::size_t{0});
}

void TestExport::rejectsShortPasswords() {
    Fixture fixture;
    const fs::path archive = fs::path(fixture.directory.path().toStdWString()) / "backup.nbex";
    QVERIFY_THROWS_EXCEPTION(std::invalid_argument, fixture.service.exportEncrypted(archive, "short"));
}

QTEST_APPLESS_MAIN(TestExport)
#include "test_export.moc"
