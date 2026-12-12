#include <QtTest>

#include "services/AuthService.h"
#include "controllers/AuthController.h"
#include "storage/Migrations.h"

using namespace notebar;

class TestAuthService : public QObject {
    Q_OBJECT

private slots:
    void setsPasswordForLegacyProfileAndAuthenticates();
    void createsUniqueProfilesWithIndependentPasswords();
    void controllerCreatesProfileAndStartsSession();
    void resumesOnlyProfilesWithConfiguredPasswords();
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

void TestAuthService::controllerCreatesProfileAndStartsSession() {
    Database db(Database::kInMemory);
    Migrations::apply(db);
    AuthService service(db, 1000);
    AuthController controller(service);
    QSignalSpy started(&controller, &AuthController::sessionStarted);

    QVERIFY(controller.initialPasswordSetupRequired());
    QVERIFY(controller.passwordSetupRequiredFor(QStringLiteral("Default")));
    QVERIFY(!controller.passwordSetupRequiredFor(QStringLiteral("missing")));
    QVERIFY(controller.createProfile(QStringLiteral("  Second  "), QStringLiteral("secure pass")));
    QVERIFY(controller.authenticated());
    QCOMPARE(started.count(), 1);
    QCOMPARE(controller.profiles().size(), 2);
    QVERIFY(!controller.passwordSetupRequiredFor(QStringLiteral("second")));
}

void TestAuthService::resumesOnlyProfilesWithConfiguredPasswords() {
    Database db(Database::kInMemory);
    Migrations::apply(db);
    AuthService service(db, 1000);
    AuthController controller(service);
    QVERIFY(!controller.resumeSession(1));
    QVERIFY(controller.createProfile(QStringLiteral("Personal"), QStringLiteral("secure pass")));
    const qlonglong profileId = controller.currentProfileId();
    QVERIFY(profileId > 0);
    controller.logout();
    QVERIFY(!controller.authenticated());
    QVERIFY(controller.resumeSession(profileId));
    QVERIFY(controller.authenticated());
    QCOMPARE(controller.currentProfileId(), profileId);
    QCOMPARE(controller.currentUsername(), QStringLiteral("Personal"));
    QVERIFY(controller.rememberSession() == false);
    controller.setRememberSession(true);
    QVERIFY(controller.rememberSession());
}

QTEST_GUILESS_MAIN(TestAuthService)
#include "test_auth.moc"
