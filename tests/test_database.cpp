#include <QtTest>

#include <string>

#include "TestSupport.h"
#include "storage/Database.h"
#include "storage/Migrations.h"

using namespace notebar;

namespace {

std::int64_t countRows(Database& db, const char* table) {
    Statement statement = db.prepare(std::string("select count(*) from ") + table);
    statement.step();
    return statement.columnInt(0);
}

} // namespace

class TestDatabase : public QObject {
    Q_OBJECT

private slots:
    void roundTripsIntegersAndText();
    void distinguishesNullFromEmptyText();
    void invalidSqlThrowsDatabaseError();
    void transactionRollsBackWithoutCommit();
    void transactionCommitPersists();
    void fileDatabaseUsesWal();
    void migrationsCreateSchemaFromScratch();
    void migrationsAreIdempotent();
    void newerSchemaIsRejected();
    void constraintsRejectInvalidRows();
};

void TestDatabase::roundTripsIntegersAndText() {
    Database db(Database::kInMemory);
    db.execute("create table t (a integer, b text)");
    {
        Statement insert = db.prepare("insert into t (a, b) values (?1, ?2)");
        insert.bindInt(1, 42);
        insert.bindText(2, "привіт");
        insert.step();
    }
    QCOMPARE(db.changes(), 1);

    Statement select = db.prepare("select a, b from t");
    QVERIFY(select.step());
    QVERIFY(select.columnInt(0) == 42);
    QCOMPARE(QString::fromUtf8(select.columnText(1).c_str()), QStringLiteral("привіт"));
    QVERIFY(!select.step());
}

void TestDatabase::distinguishesNullFromEmptyText() {
    Database db(Database::kInMemory);
    db.execute("create table t (a text)");
    {
        Statement insert = db.prepare("insert into t (a) values (?1)");
        insert.bindNull(1);
        insert.step();
        insert.reset();
        insert.bindText(1, "");
        insert.step();
    }
    Statement select = db.prepare("select a from t order by rowid");
    QVERIFY(select.step());
    QVERIFY(select.isNull(0));
    QVERIFY(select.step());
    QVERIFY(!select.isNull(0));
    QVERIFY(select.columnText(0).empty());
}

void TestDatabase::invalidSqlThrowsDatabaseError() {
    Database db(Database::kInMemory);
    QVERIFY_THROWS_EXCEPTION(DatabaseError, db.execute("selec 1"));
    QVERIFY_THROWS_EXCEPTION(DatabaseError, db.prepare("select * from missing_table"));
}

void TestDatabase::transactionRollsBackWithoutCommit() {
    Database db(Database::kInMemory);
    db.execute("create table t (a integer)");
    {
        Transaction transaction(db);
        db.execute("insert into t values (1)");
    }
    QCOMPARE(countRows(db, "t"), std::int64_t{0});
}

void TestDatabase::transactionCommitPersists() {
    Database db(Database::kInMemory);
    db.execute("create table t (a integer)");
    {
        Transaction transaction(db);
        db.execute("insert into t values (1)");
        transaction.commit();
    }
    QCOMPARE(countRows(db, "t"), std::int64_t{1});
}

void TestDatabase::fileDatabaseUsesWal() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database db(test::toPath(directory.path()) / "wal.db");

    Statement mode = db.prepare("pragma journal_mode");
    QVERIFY(mode.step());
    QCOMPARE(QString::fromStdString(mode.columnText(0)), QStringLiteral("wal"));

    Statement foreignKeys = db.prepare("pragma foreign_keys");
    QVERIFY(foreignKeys.step());
    QVERIFY(foreignKeys.columnInt(0) == 1);
}

void TestDatabase::migrationsCreateSchemaFromScratch() {
    Database db(Database::kInMemory);
    QCOMPARE(Migrations::currentVersion(db), 0);

    Migrations::apply(db);
    QCOMPARE(Migrations::currentVersion(db), Migrations::latestVersion());

    Statement tables = db.prepare(
        "select count(*) from sqlite_master where type = 'table' and name in ('items', 'meta')");
    QVERIFY(tables.step());
    QVERIFY(tables.columnInt(0) == 2);
}

void TestDatabase::migrationsAreIdempotent() {
    Database db(Database::kInMemory);
    Migrations::apply(db);
    db.execute("insert into items (kind, content, hash, created_at) values (0, 'a', 'h', 1)");

    Migrations::apply(db);
    QCOMPARE(Migrations::currentVersion(db), Migrations::latestVersion());
    QCOMPARE(countRows(db, "items"), std::int64_t{1});
}

void TestDatabase::newerSchemaIsRejected() {
    Database db(Database::kInMemory);
    db.setUserVersion(Migrations::latestVersion() + 1);
    QVERIFY_THROWS_EXCEPTION(SchemaTooNewError, Migrations::apply(db));
}

void TestDatabase::constraintsRejectInvalidRows() {
    Database db(Database::kInMemory);
    Migrations::apply(db);

    const auto insert = [&db](const char* values) {
        db.execute(
            std::string("insert into items (kind, content, image_path, hash, created_at, "
                        "pinned, expires_at) values (") +
            values + ")");
    };

    insert("0, 'text', null, 'h1', 100, 0, 200");
    insert("1, 'https://example.com', null, 'h2', 100, 1, null");
    insert("2, null, 'a.png', 'h3', 100, 0, null");
    QCOMPARE(countRows(db, "items"), std::int64_t{3});

    QVERIFY_THROWS_EXCEPTION(DatabaseError, insert("7, 'x', null, 'h', 1, 0, null"));
    QVERIFY_THROWS_EXCEPTION(DatabaseError, insert("0, null, null, 'h', 1, 0, null"));
    QVERIFY_THROWS_EXCEPTION(DatabaseError, insert("2, null, null, 'h', 1, 0, null"));
    QVERIFY_THROWS_EXCEPTION(DatabaseError, insert("0, 'x', null, 'h', 1, 1, 500"));
    QVERIFY_THROWS_EXCEPTION(DatabaseError, insert("0, 'x', null, 'h', 1, 2, null"));
    QCOMPARE(countRows(db, "items"), std::int64_t{3});
}

QTEST_APPLESS_MAIN(TestDatabase)
#include "test_database.moc"