#include <QtTest>

#include "services/AuthService.h"
#include "storage/Migrations.h"

using namespace notebar;

class TestAuthService : public QObject {
    Q_OBJECT

private slots:
    void setsPasswordForLegacyProfileAndAuthenticates();
    void createsUniqueProfilesWithIndependentPasswords();
};

void TestAuthService::setsPasswordForLegacyProfileAndAuthenticates() {
    Database db(Database::kInMemory);
    Migrations::apply(db);
    AuthService auth(db, 1000);

    QCOMPARE(auth.profiles().size(), std::size_t{1});
    QVERIFY(auth.profiles().front().passwordSetupRequired);
    QVERIFY(!auth.setInitialPassword(1, "short"));
    QVERIFY(auth.setInitialPassword(1, "correct horse"));
    QVERIFY(!auth.profiles().front().passwordSetupRequired);
    QCOMPARE(auth.authenticate("Default", "correct horse"), std::optional<std::int64_t>{1});
    QVERIFY(!auth.authenticate("Default", "incorrect").has_value());
    QVERIFY(!auth.setInitialPassword(1, "replace password"));
}

void TestAuthService::createsUniqueProfilesWithIndependentPasswords() {
    Database db(Database::kInMemory);
    Migrations::apply(db);
    AuthService auth(db, 1000);

    const auto profile = auth.createProfile("Second", "second password");
    QVERIFY(profile.has_value());
    QCOMPARE(auth.authenticate("second", "second password"), profile);
    QVERIFY(!auth.authenticate("Second", "wrong password").has_value());
    QVERIFY(!auth.createProfile("second", "another password").has_value());
}

QTEST_GUILESS_MAIN(TestAuthService)
#include "test_auth.moc"
