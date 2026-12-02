#include <QDebug>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QUrl>

#include <exception>
#include <string>

#include "app/AppPaths.h"
#include "app/SingleInstance.h"
#include "platform/win/ClipboardListener.h"
#include "services/ClipboardService.h"
#include "storage/ImageStore.h"
#include "storage/IntegrityGuard.h"
#include "storage/SqliteItemRepository.h"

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

// У журнал потрапляє лише результат, а вміст буфера не логуємо ніколи.
void logCapture(const CaptureResult& result) {
    if (result.itemId.has_value()) {
        qInfo() << "Clipboard:" << toString(result.outcome) << "item"
                << static_cast<qlonglong>(*result.itemId);
    } else {
        qInfo() << "Clipboard:" << toString(result.outcome);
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

        // Поки що вся робота з базою йде з головного потоку; окремий потік запису
        // з'явиться за тим самим інтерфейсом IItemRepository.
        SqliteItemRepository repository(*opened.database);
        ImageStore images(paths.imagesDir());
        ClipboardService clipboardService(repository, images);

        ClipboardListener listener;
        listener.setHandler([&clipboardService](const ClipboardContent& content) {
            logCapture(clipboardService.handle(content));
        });
        listener.setErrorHandler([](const std::string& message) {
            qWarning() << "Clipboard error:" << QString::fromStdString(message);
        });
        if (!listener.start()) {
            qWarning() << "Clipboard capture is unavailable on this platform";
        }

        QQmlApplicationEngine engine;
        QObject::connect(
            &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
            [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
        engine.load(QUrl(QStringLiteral("qrc:/qml/main.qml")));

        const int exitCode = app.exec();
        listener.stop(); // після цього нових записів у базу не буде
        guard.markCleanShutdown(*opened.database);
        return exitCode;
    } catch (const std::exception& e) {
        qCritical() << "Fatal startup error:" << e.what();
        return 1;
    }
}