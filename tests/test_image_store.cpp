#include <QtTest>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

#include "TestSupport.h"
#include "storage/Crypto.h"
#include "storage/ImageStore.h"

namespace fs = std::filesystem;
using namespace notebar;

namespace {

// Мінімальні "PNG" для тестів: сигнатура + довільне тіло (сховище перевіряє лише сигнатуру).
crypto::Bytes makePng(std::uint8_t seed, std::size_t payload = 64) {
    crypto::Bytes bytes{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    for (std::size_t i = 0; i < payload; ++i) {
        bytes.push_back(static_cast<std::uint8_t>(seed + i));
    }
    return bytes;
}

std::size_t countFiles(const fs::path& directory) {
    return static_cast<std::size_t>(std::count_if(
        fs::directory_iterator(directory), fs::directory_iterator(),
        [](const fs::directory_entry& entry) { return entry.is_regular_file(); }));
}

std::string sha256Hex(const crypto::Bytes& bytes) {
    return crypto::toHex(
        crypto::sha256(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())));
}

} // namespace

class TestImageStore : public QObject {
    Q_OBJECT

private slots:
    void savesPngUnderItsHashName();
    void identicalImagesAreStoredOnce();
    void differentImagesGetDifferentFiles();
    void createsMissingDirectory();
    void rejectsEmptyOversizedAndNonPngData();
    void loadReturnsSameBytes();
    void removeDeletesTheFile();
    void rejectsUnsafeFileNames();
    void verifyDetectsModifiedFile();
    void repairsTruncatedFileOnSave();
    void leavesNoTemporaryFiles();
};

void TestImageStore::savesPngUnderItsHashName() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    ImageStore store(test::toPath(directory.path()) / "images");

    const crypto::Bytes png = makePng(1);
    const StoredImage stored = store.save(png);

    QCOMPARE(QString::fromStdString(stored.hash), QString::fromStdString(sha256Hex(png)));
    QCOMPARE(QString::fromStdString(stored.fileName), QString::fromStdString(stored.hash + ".png"));
    QVERIFY(!stored.alreadyExisted);
    QVERIFY(store.exists(stored.fileName));
    QVERIFY(ImageStore::isValidFileName(stored.fileName));
}

void TestImageStore::identicalImagesAreStoredOnce() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const fs::path images = test::toPath(directory.path()) / "images";
    ImageStore store(images);

    const StoredImage first = store.save(makePng(2));
    const StoredImage second = store.save(makePng(2));

    QVERIFY(!first.alreadyExisted);
    QVERIFY(second.alreadyExisted);
    QCOMPARE(QString::fromStdString(first.fileName), QString::fromStdString(second.fileName));
    QCOMPARE(countFiles(images), std::size_t{1});
}

void TestImageStore::differentImagesGetDifferentFiles() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const fs::path images = test::toPath(directory.path()) / "images";
    ImageStore store(images);

    const StoredImage a = store.save(makePng(3));
    const StoredImage b = store.save(makePng(4));

    QVERIFY(a.fileName != b.fileName);
    QCOMPARE(countFiles(images), std::size_t{2});
}

void TestImageStore::createsMissingDirectory() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const fs::path images = test::toPath(directory.path()) / "deep" / "images";
    QVERIFY(!fs::exists(images));

    ImageStore store(images);
    store.save(makePng(5));
    QVERIFY(fs::is_directory(images));
}

void TestImageStore::rejectsEmptyOversizedAndNonPngData() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    ImageStore store(test::toPath(directory.path()) / "images", 100);

    QVERIFY_THROWS_EXCEPTION(ImageStoreError, store.save(crypto::Bytes{}));
    QVERIFY_THROWS_EXCEPTION(ImageStoreError, store.save(makePng(6, 200))); // більше за ліміт
    const crypto::Bytes jpeg{0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 'J', 'F', 'I', 'F'};
    QVERIFY_THROWS_EXCEPTION(ImageStoreError, store.save(jpeg));
}

void TestImageStore::loadReturnsSameBytes() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    ImageStore store(test::toPath(directory.path()) / "images");

    const crypto::Bytes png = makePng(7);
    const StoredImage stored = store.save(png);

    const std::optional<crypto::Bytes> loaded = store.load(stored.fileName);
    QVERIFY(loaded.has_value());
    QVERIFY(*loaded == png);

    const std::string missing = std::string(64, 'a') + ".png";
    QVERIFY(!store.load(missing).has_value());
}

void TestImageStore::removeDeletesTheFile() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    ImageStore store(test::toPath(directory.path()) / "images");

    const StoredImage stored = store.save(makePng(8));
    QVERIFY(store.remove(stored.fileName));
    QVERIFY(!store.exists(stored.fileName));
    QVERIFY(!store.remove(stored.fileName)); // вдруге файлу вже немає
}

void TestImageStore::rejectsUnsafeFileNames() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    ImageStore store(test::toPath(directory.path()) / "images");

    const std::string hex(64, 'a');
    const std::string unsafeNames[] = {
        "",
        "evil.png",
        "../" + hex + ".png",
        "..\\" + hex + ".png",
        hex + "/x.png",
        std::string(63, 'a') + ".png",
        std::string(64, 'A') + ".png", // великі літери не допускаються
        std::string(64, 'g') + ".png", // не hex
        hex + ".jpg",
        hex + ".png.tmp",
    };
    for (const std::string& name : unsafeNames) {
        QVERIFY(!ImageStore::isValidFileName(name));
        QVERIFY_THROWS_EXCEPTION(ImageStoreError, store.pathFor(name));
        QVERIFY_THROWS_EXCEPTION(ImageStoreError, store.load(name));
        QVERIFY_THROWS_EXCEPTION(ImageStoreError, store.remove(name));
    }
}

void TestImageStore::verifyDetectsModifiedFile() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    ImageStore store(test::toPath(directory.path()) / "images");

    const StoredImage stored = store.save(makePng(9));
    QVERIFY(store.verify(stored.fileName));

    {
        std::ofstream out(store.pathFor(stored.fileName), std::ios::binary | std::ios::trunc);
        out << "tampered";
    }
    QVERIFY(!store.verify(stored.fileName));
    QVERIFY(!store.verify(std::string(64, 'b') + ".png")); // файлу немає
}

void TestImageStore::repairsTruncatedFileOnSave() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    ImageStore store(test::toPath(directory.path()) / "images");

    const crypto::Bytes png = makePng(10);
    const StoredImage first = store.save(png);
    {
        std::ofstream out(store.pathFor(first.fileName), std::ios::binary | std::ios::trunc);
        out << "cut"; // файл обрізано
    }

    const StoredImage second = store.save(png);
    QVERIFY(!second.alreadyExisted); // не вважаємо пошкоджений файл "вже збереженим"
    const std::optional<crypto::Bytes> loaded = store.load(second.fileName);
    QVERIFY(loaded.has_value());
    QVERIFY(*loaded == png);
    QVERIFY(store.verify(second.fileName));
}

void TestImageStore::leavesNoTemporaryFiles() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const fs::path images = test::toPath(directory.path()) / "images";
    ImageStore store(images);

    store.save(makePng(11));
    store.save(makePng(12));

    for (const fs::directory_entry& entry : fs::directory_iterator(images)) {
        QVERIFY(entry.path().extension() != ".tmp");
    }
}

QTEST_APPLESS_MAIN(TestImageStore)
#include "test_image_store.moc"