#include <QDebug>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QUrl>

#include <exception>

#include "app/AppPaths.h"
#include "app/SingleInstance.h"
#include "storage/IntegrityGuard.h"

using namespace notebar;

namespace {

void logReport(const IntegrityReport& report) {
    switch (report.outcome) {
    case OpenOutcome::Opened:
        qInfo() << "Database opened";
        break;
    case OpenOutcome::CreatedNew:
        qInfo() << "Database created";
        break;
    case OpenOutcome::QuarantinedAndRecreated:
        // Тут пізніше з'явиться коротке повідомлення для користувача.
        qWarning() << "Database failed verification and was quarantined:"
                   << QString::fromStdString(report.reason);
        break;
    }
    if (report.uncleanShutdown) {
        qWarning() << "Previous session did not shut down cleanly";
    }
    if (report.clockRollbackSuspected) {
        qWarning() << "System clock is earlier than the last recorded time";
    }
}

} // namespace

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    // Організацію не задаємо навмисно: шляхи даних будує AppPaths.
    QGuiApplication::setApplicationName(QStringLiteral("NoteBar"));

    SingleInstance instance;
    if (!instance.isPrimary()) {
        qWarning() << "NoteBar is already running";
        return 0;
    }

    try {
        const AppPaths paths = AppPaths::forCurrentUser();
        paths.ensureDirectories();

        IntegrityGuard guard(paths.databaseFile(),
                             IntegrityGuard::loadOrCreateKey(paths.integrityKeyFile()));
        VerifiedDatabase opened = guard.openAndVerify();
        logReport(opened.report);

        QQmlApplicationEngine engine;
        QObject::connect(
            &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
            [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
        engine.load(QUrl(QStringLiteral("qrc:/qml/main.qml")));

        const int exitCode = app.exec();
        guard.markCleanShutdown(*opened.database);
        return exitCode;
    } catch (const std::exception& e) {
        qCritical() << "Fatal startup error:" << e.what();
        return 1;
    }
}