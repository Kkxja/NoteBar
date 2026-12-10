#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QtTest>

#include <atomic>
#include <string>
#include <vector>

#include "FakeItemRepository.h"
#include "TestSupport.h"
#include "controllers/ItemListModel.h"
#include "services/ItemService.h"
#include "services/WriterThread.h"
#include "storage/ImageStore.h"

using namespace notebar;

namespace {

using Ids = std::vector<qlonglong>;

crypto::Bytes makePng(std::uint8_t seed, std::size_t payload = 64) {
    crypto::Bytes bytes{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    for (std::size_t i = 0; i < payload; ++i) {
        bytes.push_back(static_cast<std::uint8_t>(seed + i));
    }
    return bytes;
}

ClipItem textItem(const std::string& content, std::int64_t createdAt, bool pinned = false) {
    ClipItem item;
    item.content = content;
    item.hash = "hash-" + content;
    item.createdAt = createdAt;
    item.pinned = pinned;
    return item;
}

// Фейковий репозиторій читає і модель, і потік запису. Тести обмінюються даними з
// потоком запису лише після flush(), тож одночасного доступу немає.
struct Env {
    QTemporaryDir directory;
    notebar::test::FakeItemRepository repository;
    ImageStore images;
    std::atomic<std::int64_t> now{1000};
    ItemService service;
    WriterThread writer;
    ItemListModel model;

    Env()
        : images(test::toPath(directory.path()) / "images"),
          service(repository, images, ItemPolicy{}, [this] { return now.load(); }),
          model(repository, service, images, writer) {}

    ~Env() { writer.stop(); } // завдання посилаються на model: зупиняємо потік першим

    // Дочекатися завдань потоку запису й оброблення оновлень у головному потоці.
    void sync() {
        writer.flush();
        QCoreApplication::processEvents();
    }
};

QVariant roleAt(const ItemListModel& model, int row, ItemListModel::Role role) {
    return model.data(model.index(row), role);
}

Ids idsOf(const ItemListModel& model) {
    Ids ids;
    for (int row = 0; row < model.rowCount(); ++row) {
        ids.push_back(roleAt(model, row, ItemListModel::IdRole).toLongLong());
    }
    return ids;
}

QString previewAt(const ItemListModel& model, int row) {
    return roleAt(model, row, ItemListModel::PreviewRole).toString();
}

} // namespace

class TestItemListModel : public QObject {
    Q_OBJECT

private slots:
    void loadsPinnedFirstThenNewest();
    void filtersAndSortsRows();
    void filtersAndAssignsFolders();
    void exposesRolesForTextUrlAndImage();
    void truncatesLongPreviewsOnCharacterBoundaries();
    void addNoteAppearsAfterRefresh();
    void removeItemDeletesRowAndUnusedImageFile();
    void editTextUpdatesRowInPlace();
    void editTextReportsInvalidInput();
    void pinningMovesTheRowAndUnpinningMovesItBack();
    void unchangedReloadEmitsNoChanges();
    void mergesExternalChangesWithMinimalSignals();
    void coalescesRefreshRequests();
    void limitsRowCount();
    void reportsActionsOnMissingItems();
};

void TestItemListModel::loadsPinnedFirstThenNewest() {
    Env env;
    env.repository.add(textItem("old", 100));
    const std::int64_t pinned = env.repository.add(textItem("pinned", 50, true));
    const std::int64_t fresh = env.repository.add(textItem("new", 300));
    QAbstractItemModelTester tester(&env.model, QAbstractItemModelTester::FailureReportingMode::QtTest);

    QSignalSpy countSpy(&env.model, &ItemListModel::countChanged);
    env.model.reload();

    QCOMPARE(env.model.rowCount(), 3);
    QCOMPARE(env.model.count(), 3);
    QCOMPARE(countSpy.count(), 1);
    QCOMPARE(previewAt(env.model, 0), QStringLiteral("pinned"));
    QCOMPARE(previewAt(env.model, 1), QStringLiteral("new"));
    QCOMPARE(previewAt(env.model, 2), QStringLiteral("old"));
    QVERIFY(roleAt(env.model, 0, ItemListModel::IdRole).toLongLong() == pinned);
    QVERIFY(roleAt(env.model, 1, ItemListModel::IdRole).toLongLong() == fresh);
    QVERIFY(roleAt(env.model, 0, ItemListModel::PinnedRole).toBool());
    QVERIFY(!roleAt(env.model, 1, ItemListModel::PinnedRole).toBool());
}

void TestItemListModel::filtersAndSortsRows() {
    Env env;
    env.repository.add(textItem("older", 100));
    ClipItem url = textItem("https://example.com", 200);
    url.kind = ItemKind::Url;
    env.repository.add(url);
    env.repository.add(textItem("pinned", 300, true));

    env.model.setKindFilter(QStringLiteral("url"));
    QCOMPARE(env.model.rowCount(), 1);
    QCOMPARE(previewAt(env.model, 0), QStringLiteral("https://example.com"));

    env.model.setKindFilter(QStringLiteral("all"));
    env.model.setPinnedOnly(true);
    QCOMPARE(env.model.rowCount(), 1);
    QCOMPARE(previewAt(env.model, 0), QStringLiteral("pinned"));

    env.model.setPinnedOnly(false);
    env.model.setNewestFirst(false);
    QCOMPARE(previewAt(env.model, 0), QStringLiteral("older"));
}

void TestItemListModel::filtersAndAssignsFolders() {
    Env env;
    const auto first = env.repository.add(textItem("one", 100));
    env.repository.add(textItem("two", 200));
    QVERIFY(env.service.setFolder(first, "Projects"));

    env.model.setFoldersOnly(true);
    QCOMPARE(env.model.rowCount(), 1);
    QCOMPARE(roleAt(env.model, 0, ItemListModel::FolderRole).toString(), QStringLiteral("Projects"));
    QCOMPARE(env.model.folderNames(), QStringList{QStringLiteral("Projects")});

    env.model.setFolderFilter(QStringLiteral("Missing"));
    QVERIFY(env.model.rowCount() == 0);
    QCOMPARE(env.model.folderNames(), QStringList{QStringLiteral("Projects")});
}

void TestItemListModel::exposesRolesForTextUrlAndImage() {
    Env env;
    env.repository.add(textItem("hello", 100));

    ClipItem url = textItem("https://example.com", 200);
    url.kind = ItemKind::Url;
    env.repository.add(url);

    const StoredImage stored = env.images.save(makePng(1));
    ClipItem image;
    image.kind = ItemKind::Image;
    image.imagePath = stored.fileName;
    image.hash = stored.hash;
    image.createdAt = 300;
    env.repository.add(image);

    QAbstractItemModelTester tester(&env.model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    env.model.reload();
    QCOMPARE(env.model.rowCount(), 3);

    // Від нових до старих: зображення, посилання, текст.
    QCOMPARE(roleAt(env.model, 0, ItemListModel::KindRole).toString(), QStringLiteral("image"));
    QCOMPARE(roleAt(env.model, 1, ItemListModel::KindRole).toString(), QStringLiteral("url"));
    QCOMPARE(roleAt(env.model, 2, ItemListModel::KindRole).toString(), QStringLiteral("text"));

    const QUrl imageUrl = roleAt(env.model, 0, ItemListModel::ImageUrlRole).toUrl();
    QVERIFY(imageUrl.isLocalFile());
    QVERIFY(QFileInfo::exists(imageUrl.toLocalFile()));
    QVERIFY(roleAt(env.model, 0, ItemListModel::ContentRole).toString().isEmpty());
    QVERIFY(previewAt(env.model, 0).isEmpty());

    QCOMPARE(roleAt(env.model, 1, ItemListModel::ContentRole).toString(),
             QStringLiteral("https://example.com"));
    QVERIFY(!roleAt(env.model, 1, ItemListModel::ImageUrlRole).toUrl().isValid());
    QCOMPARE(roleAt(env.model, 2, ItemListModel::CreatedAtRole).toDateTime(),
             QDateTime::fromSecsSinceEpoch(100));
}

void TestItemListModel::truncatesLongPreviewsOnCharacterBoundaries() {
    Env env;
    const std::string shortText = "short";
    const std::string longAscii(1000, 'x');
    // Двобайтові символи: обрізання по байтах не повинно лишити напівсимвол.
    const std::string longCyrillic = QString(3000, QChar(0x0416)).toUtf8().toStdString();

    env.repository.add(textItem(shortText, 100));
    env.repository.add(textItem(longAscii, 200));
    env.repository.add(textItem(longCyrillic, 300));
    env.model.reload();

    QCOMPARE(previewAt(env.model, 2), QStringLiteral("short")); // без «…»

    const QString asciiPreview = previewAt(env.model, 1);
    QCOMPARE(asciiPreview.size(), ItemListModel::kPreviewChars + 1);
    QVERIFY(asciiPreview.endsWith(QChar(0x2026)));
    QCOMPARE(roleAt(env.model, 1, ItemListModel::ContentRole).toString().size(), 1000);

    const QString cyrillicPreview = previewAt(env.model, 0);
    QCOMPARE(cyrillicPreview.size(), ItemListModel::kPreviewChars + 1);
    QVERIFY(cyrillicPreview.endsWith(QChar(0x2026)));
    QVERIFY(!cyrillicPreview.contains(QChar(0xFFFD)));
    QCOMPARE(roleAt(env.model, 0, ItemListModel::ContentRole).toString().size(), 3000);
}

void TestItemListModel::addNoteAppearsAfterRefresh() {
    Env env;
    QAbstractItemModelTester tester(&env.model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    env.model.reload();
    QCOMPARE(env.model.rowCount(), 0);

    QSignalSpy insertedSpy(&env.model, &QAbstractItemModel::rowsInserted);
    env.model.addNote(QStringLiteral("my note"), true);
    env.sync();

    QCOMPARE(env.model.rowCount(), 1);
    QCOMPARE(insertedSpy.count(), 1);
    QCOMPARE(previewAt(env.model, 0), QStringLiteral("my note"));
    QVERIFY(roleAt(env.model, 0, ItemListModel::PinnedRole).toBool());
}

void TestItemListModel::removeItemDeletesRowAndUnusedImageFile() {
    Env env;
    const StoredImage stored = env.images.save(makePng(2));
    ClipItem image;
    image.kind = ItemKind::Image;
    image.imagePath = stored.fileName;
    image.hash = stored.hash;
    image.createdAt = 100;
    const std::int64_t id = env.repository.add(image);
    env.repository.add(textItem("stays", 200));

    QAbstractItemModelTester tester(&env.model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    env.model.reload();
    QCOMPARE(env.model.rowCount(), 2);

    QSignalSpy removedSpy(&env.model, &QAbstractItemModel::rowsRemoved);
    env.model.removeItem(id);
    env.sync();

    QCOMPARE(env.model.rowCount(), 1);
    QCOMPARE(removedSpy.count(), 1);
    QCOMPARE(previewAt(env.model, 0), QStringLiteral("stays"));
    QVERIFY(!env.images.exists(stored.fileName));
}

void TestItemListModel::editTextUpdatesRowInPlace() {
    Env env;
    const std::int64_t id = env.repository.add(textItem("plain", 100));

    QAbstractItemModelTester tester(&env.model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    env.model.reload();

    QSignalSpy changedSpy(&env.model, &QAbstractItemModel::dataChanged);
    QSignalSpy insertedSpy(&env.model, &QAbstractItemModel::rowsInserted);
    QSignalSpy removedSpy(&env.model, &QAbstractItemModel::rowsRemoved);
    env.model.editText(id, QStringLiteral("  https://example.com/new "));
    env.sync();

    QCOMPARE(env.model.rowCount(), 1);
    QCOMPARE(changedSpy.count(), 1); // той самий рядок, делегат не перестворюється
    QCOMPARE(insertedSpy.count(), 0);
    QCOMPARE(removedSpy.count(), 0);
    QCOMPARE(roleAt(env.model, 0, ItemListModel::KindRole).toString(), QStringLiteral("url"));
    QCOMPARE(roleAt(env.model, 0, ItemListModel::ContentRole).toString(),
             QStringLiteral("https://example.com/new"));
}

void TestItemListModel::editTextReportsInvalidInput() {
    Env env;
    const std::int64_t id = env.repository.add(textItem("keep", 100));
    env.model.reload();

    QSignalSpy failedSpy(&env.model, &ItemListModel::actionFailed);
    env.model.editText(id, QStringLiteral("   "));
    env.sync();

    QCOMPARE(failedSpy.count(), 1);
    QVERIFY(!failedSpy.at(0).at(0).toString().isEmpty());
    QCOMPARE(roleAt(env.model, 0, ItemListModel::ContentRole).toString(), QStringLiteral("keep"));
}

void TestItemListModel::pinningMovesTheRowAndUnpinningMovesItBack() {
    Env env;
    const std::int64_t a = env.repository.add(textItem("a", 100));
    const std::int64_t b = env.repository.add(textItem("b", 200));
    const std::int64_t c = env.repository.add(textItem("c", 300));

    QAbstractItemModelTester tester(&env.model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    env.model.reload();
    const Ids initial{c, b, a};
    QVERIFY(idsOf(env.model) == initial);

    QSignalSpy movedSpy(&env.model, &QAbstractItemModel::rowsMoved);
    QSignalSpy insertedSpy(&env.model, &QAbstractItemModel::rowsInserted);
    env.model.setPinned(a, true);
    env.sync();

    const Ids pinnedFirst{a, c, b};
    QVERIFY(idsOf(env.model) == pinnedFirst);
    QVERIFY(roleAt(env.model, 0, ItemListModel::PinnedRole).toBool());
    QCOMPARE(movedSpy.count(), 1);
    QCOMPARE(insertedSpy.count(), 0); // рядок переміщено, а не створено наново

    env.model.setPinned(a, false);
    env.sync();
    QVERIFY(idsOf(env.model) == initial);
    QVERIFY(!roleAt(env.model, 2, ItemListModel::PinnedRole).toBool());
}

void TestItemListModel::unchangedReloadEmitsNoChanges() {
    Env env;
    env.repository.add(textItem("a", 100));
    env.repository.add(textItem("b", 200));
    env.model.reload();

    QSignalSpy insertedSpy(&env.model, &QAbstractItemModel::rowsInserted);
    QSignalSpy removedSpy(&env.model, &QAbstractItemModel::rowsRemoved);
    QSignalSpy movedSpy(&env.model, &QAbstractItemModel::rowsMoved);
    QSignalSpy changedSpy(&env.model, &QAbstractItemModel::dataChanged);
    QSignalSpy resetSpy(&env.model, &QAbstractItemModel::modelReset);
    QSignalSpy reloadedSpy(&env.model, &ItemListModel::reloaded);

    env.model.reload();

    QCOMPARE(insertedSpy.count(), 0);
    QCOMPARE(removedSpy.count(), 0);
    QCOMPARE(movedSpy.count(), 0);
    QCOMPARE(changedSpy.count(), 0);
    QCOMPARE(resetSpy.count(), 0);
    QCOMPARE(reloadedSpy.count(), 1);
}

void TestItemListModel::mergesExternalChangesWithMinimalSignals() {
    Env env;
    const std::int64_t first = env.repository.add(textItem("a", 100));
    env.repository.add(textItem("b", 200));
    env.repository.add(textItem("c", 300));

    QAbstractItemModelTester tester(&env.model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    env.model.reload();
    QCOMPARE(env.model.rowCount(), 3);

    // Нове копіювання з'являється нагорі.
    QSignalSpy insertedSpy(&env.model, &QAbstractItemModel::rowsInserted);
    env.repository.add(textItem("d", 400));
    env.model.requestRefresh();
    QCoreApplication::processEvents();
    QCOMPARE(env.model.rowCount(), 4);
    QCOMPARE(insertedSpy.count(), 1);
    QCOMPARE(previewAt(env.model, 0), QStringLiteral("d"));

    // Запис зник (наприклад, прострочений).
    QSignalSpy removedSpy(&env.model, &QAbstractItemModel::rowsRemoved);
    QVERIFY(env.repository.remove(first));
    env.model.requestRefresh();
    QCoreApplication::processEvents();
    QCOMPARE(env.model.rowCount(), 3);
    QCOMPARE(removedSpy.count(), 1);
}

void TestItemListModel::coalescesRefreshRequests() {
    Env env;
    env.repository.add(textItem("a", 100));
    QSignalSpy reloadedSpy(&env.model, &ItemListModel::reloaded);

    for (int i = 0; i < 5; ++i) {
        env.model.requestRefresh();
    }
    QCoreApplication::processEvents();

    QCOMPARE(reloadedSpy.count(), 1);
    QCOMPARE(env.model.rowCount(), 1);

    // Після виконання запит знову працює.
    env.model.requestRefresh();
    QCoreApplication::processEvents();
    QCOMPARE(reloadedSpy.count(), 2);
}

void TestItemListModel::limitsRowCount() {
    Env env;
    const int total = static_cast<int>(ItemListModel::kMaxRows) + 5;
    for (int i = 1; i <= total; ++i) {
        env.repository.add(textItem("item " + std::to_string(i), i));
    }

    QAbstractItemModelTester tester(&env.model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    env.model.reload();

    QCOMPARE(env.model.rowCount(), static_cast<int>(ItemListModel::kMaxRows));
    QCOMPARE(roleAt(env.model, 0, ItemListModel::CreatedAtRole).toDateTime(),
             QDateTime::fromSecsSinceEpoch(total)); // найновіший
    QCOMPARE(roleAt(env.model, env.model.rowCount() - 1, ItemListModel::CreatedAtRole).toDateTime(),
             QDateTime::fromSecsSinceEpoch(total - static_cast<int>(ItemListModel::kMaxRows) + 1));
}

void TestItemListModel::reportsActionsOnMissingItems() {
    Env env;
    env.model.reload();
    QSignalSpy failedSpy(&env.model, &ItemListModel::actionFailed);

    env.model.removeItem(9999); // запису вже немає: це не помилка
    env.sync();
    QCOMPARE(failedSpy.count(), 0);

    env.model.setPinned(9999, true);
    env.sync();
    QCOMPARE(failedSpy.count(), 1);

    env.model.editText(9999, QStringLiteral("x"));
    env.sync();
    QCOMPARE(failedSpy.count(), 2);

    env.model.copyToClipboard(9999); // до буфера не доходить: запису немає
    QCOMPARE(failedSpy.count(), 3);
    QCOMPARE(env.model.rowCount(), 0);
}

QTEST_GUILESS_MAIN(TestItemListModel)
#include "test_item_list_model.moc"
