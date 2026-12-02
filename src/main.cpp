#include <QDebug>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QTimer>
#include <QUrl>

#include <cstdint>
#include <exception>
#include <optional>
#include <string>

#include "app/AppPaths.h"
#include "app/SingleInstance.h"
#include "platform/win/ClipboardListener.h"
#include "services/ClipboardService.h"
#include "services/ExpiryCollector.h"
#include "services/ItemService.h"
#include "services/WriterThread.h"
#include "storage/Database.h"
#include "storage/ImageStore.h"
#include "storage/IntegrityGuard.h"
#include "storage/SqliteItemRepository.h"

using namespace notebar;

namespace {

// Відкрите рішення №6: скільки живуть незакріплені записи. nullopt означає, що не
// спливають. Поки рішення немає, нічого не видаляється автоматично.
constexpr std::optional<std::int64_t> kUnpinnedLifetimeSeconds = std::nullopt;

constexpr int kExpiryIntervalMs = 60 * 1000;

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
// Викликається з потоку запису: qInfo потокобезпечний.
void logCapture(const CaptureResult& result) {
    if (result.itemId.has_value()) {
        qInfo() << "Clipboard:" << toString(result.outcome) << "item"
                << static_cast<qlonglong>(*result.itemId);
    } else {
        qInfo() << "Clipboard:" << toString(result.outcome);
    }
}

void logExpiry(const ExpiryReport& report) {
    if (report.expiredItems == 0 && report.orphanFilesDeleted == 0) {
        return;
    }
    qInfo() << "Cleanup: expired items" << report.expiredItems << ", image files"
            << report.imageFilesDeleted << ", orphan files" << report.orphanFilesDeleted;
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
        // opened.database лишається за головним потоком (читання, службові дані).

        int exitCode = 0;
        {
            // Усі записи йдуть через один потік зі своїм з'єднанням: WAL дозволяє
            // головному потоку читати паралельно. Об'єкти нижче використовуються
            // лише із завдань WriterThread.
            Database writerDb(paths.databaseFile());
            SqliteItemRepository repository(writerDb);
            ImageStore images(paths.imagesDir());

            ClipboardPolicy clipboardPolicy;
            clipboardPolicy.unpinnedLifetimeSeconds = kUnpinnedLifetimeSeconds;
            ItemPolicy itemPolicy;
            itemPolicy.unpinnedLifetimeSeconds = kUnpinnedLifetimeSeconds;

            ClipboardService clipboardService(repository, images, clipboardPolicy);
            ItemService itemService(repository, images, itemPolicy);
            ExpiryCollector expiryCollector(repository, itemService, images);

            // Оголошений після сервісів, тож знищується раніше за них.
            WriterThread writer([](const std::string& message) {
                qWarning() << "Writer error:" << QString::fromStdString(message);
            });

            ClipboardListener listener;
            listener.setHandler([&writer, &clipboardService](const ClipboardContent& content) {
                writer.post([&clipboardService, content] {
                    logCapture(clipboardService.handle(content));
                });
            });
            listener.setErrorHandler([](const std::string& message) {
                qWarning() << "Clipboard error:" << QString::fromStdString(message);
            });
            if (!listener.start()) {
                qWarning() << "Clipboard capture is unavailable on this platform";
            }

            // Прибирання прострочених записів і файлів без записів: при старті й за таймером.
            const auto scheduleCleanup = [&writer, &expiryCollector] {
                writer.post([&expiryCollector] { logExpiry(expiryCollector.collect()); });
            };
            QTimer cleanupTimer;
            cleanupTimer.setInterval(kExpiryIntervalMs);
            QObject::connect(&cleanupTimer, &QTimer::timeout, &app, scheduleCleanup);
            cleanupTimer.start();
            scheduleCleanup();

            QQmlApplicationEngine engine;
            QObject::connect(
                &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
            engine.load(QUrl(QStringLiteral("qrc:/qml/main.qml")));

            exitCode = app.exec();

            listener.stop(); // нових завдань не буде
            writer.stop();   // дописує чергу й зупиняє потік
        } // з'єднання потоку запису закрито

        guard.markCleanShutdown(*opened.database);
        return exitCode;
    } catch (const std::exception& e) {
        qCritical() << "Fatal startup error:" << e.what();
        return 1;
    }
}