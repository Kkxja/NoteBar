#include <QtTest>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>

#include "TestSupport.h"
#include "storage/IntegrityGuard.h"
#include "storage/Migrations.h"

namespace fs = std::filesystem;
using namespace notebar;

namespace {

IntegrityGuard::Key makeKey(std::uint8_t fill) {
    return IntegrityGuard::Key(IntegrityGuard::kKeySize, fill);
}

void closeCleanly(const IntegrityGuard& guard, VerifiedDatabase& opened) {
    guard.markCleanShutdown(*opened.database);
    opened.database.reset();
}

} // namespace

class TestIntegrityGuard : public QObject {
    Q_OBJECT

private slots:
    void createsDatabaseOnFirstRun();
    void reopensCleanDatabaseWithoutQuarantine();
    void detectsUncleanShutdown();
    void quarantinesFileWithForeignHeader();
    void quarantinesTamperedMetadata();
    void quarantinesDatabaseSignedWithAnotherKey();
    void detectsClockRollback();
    void keyFileRoundTrips();
};

void TestIntegrityGuard::createsDatabaseOnFirstRun() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const fs::path file = test::toPath(directory.path()) / "notes.db";

    IntegrityGuard guard(file, makeKey(1));
    VerifiedDatabase opened = guard.openAndVerify();

    QVERIFY(opened.report.outcome == OpenOutcome::CreatedNew);
    QVERIFY(opened.database != nullptr);
    QVERIFY(fs::exists(file));
    QCOMPARE(Migrations::currentVersion(*opened.database), Migrations::latestVersion());
}

void TestIntegrityGuard::reopensCleanDatabaseWithoutQuarantine() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const fs::path root = test::toPath(directory.path());
    IntegrityGuard guard(root / "notes.db", makeKey(1));

    VerifiedDatabase first = guard.openAndVerify();
    first.database->execute(
        "insert into items (kind, content, hash, created_at) values (0, 'a', 'h', 1)");
    closeCleanly(guard, first);

    VerifiedDatabase second = guard.openAndVerify();
    QVERIFY(second.report.outcome == OpenOutcome::Opened);
    QVERIFY(!second.report.uncleanShutdown);
    QVERIFY(!second.report.clockRollbackSuspected);
    QVERIFY(!fs::exists(root / "quarantine"));

    Statement count = second.database->prepare("select count(*) from items");
    QVERIFY(count.step());
    QVERIFY(count.columnInt(0) == 1); // дані пережили перезапуск
}

void TestIntegrityGuard::detectsUncleanShutdown() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    IntegrityGuard guard(test::toPath(directory.path()) / "notes.db", makeKey(1));

    VerifiedDatabase first = guard.openAndVerify();
    first.database.reset(); // без markCleanShutdown

    VerifiedDatabase second = guard.openAndVerify();
    QVERIFY(second.report.outcome == OpenOutcome::Opened);
    QVERIFY(second.report.uncleanShutdown);
}

void TestIntegrityGuard::quarantinesFileWithForeignHeader() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const fs::path file = test::toPath(directory.path()) / "notes.db";
    {
        std::ofstream out(file, std::ios::binary);
        out << "це точно не SQLite, а просто текст довжиною більше шістнадцяти байтів";
    }

    IntegrityGuard guard(file, makeKey(1));
    VerifiedDatabase opened = guard.openAndVerify();

    QVERIFY(opened.report.outcome == OpenOutcome::QuarantinedAndRecreated);
    QVERIFY(!opened.report.reason.empty());
    QVERIFY(fs::exists(opened.report.quarantinedTo));
    QCOMPARE(Migrations::currentVersion(*opened.database), Migrations::latestVersion());
}

void TestIntegrityGuard::quarantinesTamperedMetadata() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const fs::path file = test::toPath(directory.path()) / "notes.db";
    IntegrityGuard guard(file, makeKey(1));

    VerifiedDatabase first = guard.openAndVerify();
    closeCleanly(guard, first);
    {
        // Ручна правка службової дати поза програмою.
        Database raw(file);
        raw.execute("update meta set value = '4102444800' where key = 'high_water'");
    }

    VerifiedDatabase second = guard.openAndVerify();
    QVERIFY(second.report.outcome == OpenOutcome::QuarantinedAndRecreated);
    QVERIFY(fs::exists(second.report.quarantinedTo));
}

void TestIntegrityGuard::quarantinesDatabaseSignedWithAnotherKey() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const fs::path file = test::toPath(directory.path()) / "notes.db";

    IntegrityGuard original(file, makeKey(1));
    VerifiedDatabase first = original.openAndVerify();
    closeCleanly(original, first);

    // Підмінений файл або перенесення на інший обліковий запис.
    IntegrityGuard foreign(file, makeKey(2));
    VerifiedDatabase second = foreign.openAndVerify();
    QVERIFY(second.report.outcome == OpenOutcome::QuarantinedAndRecreated);
}

void TestIntegrityGuard::detectsClockRollback() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    std::int64_t now = 2'000'000'000;
    IntegrityGuard guard(test::toPath(directory.path()) / "notes.db", makeKey(1),
                         [&now] { return now; });

    VerifiedDatabase first = guard.openAndVerify();
    closeCleanly(guard, first);

    now = 1'000'000'000; // системний час відкотили назад
    VerifiedDatabase second = guard.openAndVerify();
    QVERIFY(second.report.outcome == OpenOutcome::Opened);
    QVERIFY(second.report.clockRollbackSuspected);
}

void TestIntegrityGuard::keyFileRoundTrips() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const fs::path keyFile = test::toPath(directory.path()) / "integrity.key";

    const IntegrityGuard::Key first = IntegrityGuard::loadOrCreateKey(keyFile);
    const IntegrityGuard::Key second = IntegrityGuard::loadOrCreateKey(keyFile);
    QVERIFY(first.size() == IntegrityGuard::kKeySize);
    QVERIFY(first == second);

#ifdef _WIN32
    // У файлі лежить DPAPI-blob, а не відкритий ключ.
    std::ifstream in(keyFile, std::ios::binary);
    const std::string blob((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::string plain(first.begin(), first.end());
    QVERIFY(blob.find(plain) == std::string::npos);
#endif
}

QTEST_APPLESS_MAIN(TestIntegrityGuard)
#include "test_integrity_guard.moc"