#include <QDebug>
#include <QApplication>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QAction>
#include <QIcon>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTimer>
#include <QSettings>
#include <QUrl>
#include <QWindow>

#include <cstdint>
#include <cstring>
#include <exception>
#include <optional>
#include <string>

#include "app/AppPaths.h"
#include "app/Clock.h"
#include "app/SingleInstance.h"

#include "controllers/AuthController.h"
#include "controllers/DockController.h"
#include "controllers/ExportController.h"
#include "controllers/ItemListModel.h"
#include "controllers/RetentionController.h"
#include "controllers/StartupController.h"

#include "models/RetentionMode.h"

#include "platform/win/ClipboardListener.h"

#include "services/ClipboardService.h"
#include "services/AuthService.h"
#include "services/ExpiryCollector.h"
#include "services/ExportService.h"
#include "services/ItemService.h"
#include "services/WriterThread.h"

#include "storage/Database.h"
#include "storage/Crypto.h"
#include "storage/ImageStore.h"
#include "storage/IntegrityGuard.h"
#include "storage/SqliteItemRepository.h"

using namespace notebar;

namespace {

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
        qWarning()
            << "Database failed verification and was quarantined:"
            << QString::fromStdString(report.reason);
        break;
    }

    if (report.uncleanShutdown) {
        qWarning()
            << "Previous session did not shut down cleanly";
    }

    if (report.clockRollbackSuspected) {
        qWarning()
            << "System clock is earlier than the last recorded time";
    }
}

void logCapture(const CaptureResult& result) {
    if (result.itemId.has_value()) {
        qInfo()
            << "Clipboard:"
            << toString(result.outcome)
            << "item"
            << static_cast<qlonglong>(*result.itemId);
    } else {
        qInfo()
            << "Clipboard:"
            << toString(result.outcome);
    }
}

void logExpiry(const ExpiryReport& report) {
    if (
        report.expiredItems == 0 &&
        report.orphanFilesDeleted == 0
    ) {
        return;
    }

    qInfo()
        << "Cleanup: expired items"
        << report.expiredItems
        << ", image files"
        << report.imageFilesDeleted
        << ", orphan files"
        << report.orphanFilesDeleted;
}

QByteArray protectProfileId(qlonglong profileId) {
    crypto::Bytes plain(sizeof(profileId));

    std::memcpy(
        plain.data(),
        &profileId,
        sizeof(profileId)
    );

    const crypto::Bytes protectedBytes =
        crypto::dpapiProtect(plain);

    return QByteArray(
        reinterpret_cast<const char*>(
            protectedBytes.data()
        ),
        static_cast<qsizetype>(
            protectedBytes.size()
        )
    );
}

std::optional<qlonglong> unprotectProfileId(
    const QByteArray& protectedData
) {
    try {
        const crypto::Bytes blob(
            protectedData.begin(),
            protectedData.end()
        );

        const crypto::Bytes plain =
            crypto::dpapiUnprotect(blob);

        if (plain.size() != sizeof(qlonglong)) {
            return std::nullopt;
        }

        qlonglong profileId = 0;

        std::memcpy(
            &profileId,
            plain.data(),
            sizeof(profileId)
        );

        return profileId > 0
            ? std::optional<qlonglong>(profileId)
            : std::nullopt;

    } catch (...) {
        return std::nullopt;
    }
}

} // namespace

int main(int argc, char* argv[]) {
    qputenv(
        "QT_QUICK_CONTROLS_STYLE",
        "Basic"
    );

    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    app.setWindowIcon(QIcon(QStringLiteral(":/notebar.png")));

    QGuiApplication::setApplicationName(
        QStringLiteral("NoteBar")
    );

    SingleInstance instance;

    if (!instance.isPrimary()) {
        qWarning() << "NoteBar is already running";
        return 0;
    }

    try {
        const AppPaths paths =
            AppPaths::forCurrentUser();

        paths.ensureDirectories();

        IntegrityGuard guard(
            paths.databaseFile(),
            IntegrityGuard::loadOrCreateKey(
                paths.integrityKeyFile()
            )
        );

        VerifiedDatabase opened =
            guard.openAndVerify();

        logReport(opened.report);

        int exitCode = 0;

        {
            Database writerDb(
                paths.databaseFile()
            );

            SqliteItemRepository repository(
                writerDb
            );

            AuthService authService(
                *opened.database
            );

            ImageStore images(
                paths.imagesDir()
            );

            ClipboardPolicy clipboardPolicy;

            clipboardPolicy.unpinnedLifetimeSeconds =
                retentionLifetime(
                    kDefaultRetentionMode
                );

            ItemPolicy itemPolicy;

            itemPolicy.unpinnedLifetimeSeconds =
                retentionLifetime(
                    kDefaultRetentionMode
                );

            ClipboardService clipboardService(
                repository,
                images,
                clipboardPolicy
            );

            ItemService itemService(
                repository,
                images,
                itemPolicy
            );

            ExpiryCollector expiryCollector(
                repository,
                itemService,
                images
            );

            // Очищення при запуску NoteBar.

            const auto restartRemoved =
                repository.removeRestartItems();

            const auto expiredRemoved =
                repository.removeAllExpired(
                    systemClockSeconds()
                );

            ExpiryReport startupReport =
                expiryCollector.collectOrphans();

            startupReport.expiredItems =
                restartRemoved + expiredRemoved;

            logExpiry(startupReport);

            // Потік запису.

            WriterThread writer(
                [](const std::string& message) {
                    qWarning()
                        << "Writer error:"
                        << QString::fromStdString(
                            message
                        );
                }
            );

            SqliteItemRepository readRepository(
                *opened.database
            );

            ItemListModel model(
                readRepository,
                itemService,
                images,
                writer
            );

            AuthController authController(
                authService
            );

            RetentionController retention;
            
            StartupController startup;

            ExportService readerExport(
                readRepository,
                images
            );

            ExportService writerExport(
                repository,
                images
            );

            ExportController exportController(
                readerExport,
                writerExport,
                writer,
                model
            );

            // Налаштування панелі.

            QSettings dockPreferences(
                QString::fromStdWString(
                    paths.settingsFile().wstring()
                ),
                QSettings::IniFormat
            );

            authController.setRememberSession(
                dockPreferences.value(
                    QStringLiteral(
                        "auth/rememberSession"
                    ),
                    false
                ).toBool()
            );

            DockSettings dockSettings;

            const QString savedEdge =
                dockPreferences.value(
                    QStringLiteral("dock/edge"),
                    QStringLiteral("right")
                ).toString();

            if (savedEdge == QStringLiteral("left")) {
                dockSettings.edge = DockEdge::Left;
            } else if (
                savedEdge == QStringLiteral("top")
            ) {
                dockSettings.edge = DockEdge::Top;
            } else if (
                savedEdge == QStringLiteral("bottom")
            ) {
                dockSettings.edge = DockEdge::Bottom;
            }

            dockSettings.depthRatio =
                dockPreferences.value(
                    QStringLiteral("dock/depthRatio"),
                    dockSettings.depthRatio
                ).toDouble();

            dockSettings.lengthRatio =
                dockPreferences.value(
                    QStringLiteral("dock/lengthRatio"),
                    dockSettings.lengthRatio
                ).toDouble();

            dockSettings.positionRatio =
                dockPreferences.value(
                    QStringLiteral("dock/positionRatio"),
                    dockSettings.positionRatio
                ).toDouble();

            DockController dock(dockSettings);

            QTimer dockSettingsSyncTimer;

            dockSettingsSyncTimer.setSingleShot(true);
            dockSettingsSyncTimer.setInterval(250);

            QObject::connect(
                &dockSettingsSyncTimer,
                &QTimer::timeout,
                &app,
                [&dockPreferences] {
                    dockPreferences.sync();
                }
            );

            QObject::connect(
                &dock,
                &DockController::settingsChanged,
                &app,
                [
                    &dock,
                    &dockPreferences,
                    &dockSettingsSyncTimer
                ] {
                    dockPreferences.setValue(
                        QStringLiteral("dock/edge"),
                        dock.dockEdge()
                    );

                    dockPreferences.setValue(
                        QStringLiteral("dock/depthRatio"),
                        dock.depthRatio()
                    );

                    dockPreferences.setValue(
                        QStringLiteral("dock/lengthRatio"),
                        dock.lengthRatio()
                    );

                    dockPreferences.setValue(
                        QStringLiteral("dock/positionRatio"),
                        dock.positionRatio()
                    );

                    dockSettingsSyncTimer.start();
                }
            );

            QObject::connect(
                &app,
                &QCoreApplication::aboutToQuit,
                &app,
                [
                    &dockPreferences,
                    &dockSettingsSyncTimer
                ] {
                    dockSettingsSyncTimer.stop();
                    dockPreferences.sync();
                }
            );

            // Прослуховування буфера обміну.

            ClipboardListener listener;

            listener.setHandler(
                [
                    &writer,
                    &clipboardService,
                    &model
                ](const ClipboardContent& content) {
                    writer.post(
                        [
                            &clipboardService,
                            &model,
                            content
                        ] {
                            logCapture(
                                clipboardService.handle(
                                    content
                                )
                            );

                            model.requestRefresh();
                        }
                    );
                }
            );

            listener.setErrorHandler(
                [](const std::string& message) {
                    qWarning()
                        << "Clipboard error:"
                        << QString::fromStdString(
                            message
                        );
                }
            );

            // Періодичне очищення всіх профілів.

            const auto scheduleCleanup = [
                &writer,
                &repository,
                &expiryCollector,
                &model
            ] {
                writer.post(
                    [
                        &repository,
                        &expiryCollector,
                        &model
                    ] {
                        const auto removed =
                            repository.removeAllExpired(
                                systemClockSeconds()
                            );

                        ExpiryReport report =
                            expiryCollector.collectOrphans();

                        report.expiredItems = removed;

                        logExpiry(report);

                        model.requestRefresh();
                    }
                );
            };

            QTimer cleanupTimer;

            cleanupTimer.setInterval(
                kExpiryIntervalMs
            );

            QObject::connect(
                &cleanupTimer,
                &QTimer::timeout,
                &app,
                scheduleCleanup
            );

            // Зміна терміну зберігання профілю.

            QObject::connect(
                &retention,
                &RetentionController::retentionRequested,
                &app,
                [
                    &writer,
                    &repository,
                    &clipboardService,
                    &itemService,
                    &expiryCollector,
                    &model
                ](qlonglong profileId, int value) {
                    const auto mode =
                        retentionModeFromInt(value);

                    writer.post(
                        [
                            profileId,
                            mode,
                            &repository,
                            &clipboardService,
                            &itemService,
                            &expiryCollector,
                            &model
                        ] {
                            repository.updateRetention(
                                profileId,
                                mode
                            );

                            const auto lifetime =
                                retentionLifetime(mode);

                            clipboardService.setUnpinnedLifetime(
                                lifetime
                            );

                            itemService.setUnpinnedLifetime(
                                lifetime
                            );

                            const auto removed =
                                repository.removeAllExpired(
                                    systemClockSeconds()
                                );

                            ExpiryReport report =
                                expiryCollector.collectOrphans();

                            report.expiredItems =
                                removed;

                            logExpiry(report);

                            model.requestRefresh();
                        }
                    );
                }
            );

            // Передавання контролерів у QML.

            QQmlApplicationEngine engine;

            engine.rootContext()->setContextProperty(QStringLiteral("startup"), &startup);

            engine.rootContext()->setContextProperty(
                QStringLiteral("itemModel"),
                &model
            );

            engine.rootContext()->setContextProperty(
                QStringLiteral("dock"),
                &dock
            );

            engine.rootContext()->setContextProperty(
                QStringLiteral("auth"),
                &authController
            );

            engine.rootContext()->setContextProperty(
                QStringLiteral("backup"),
                &exportController
            );

            engine.rootContext()->setContextProperty(
                QStringLiteral("retention"),
                &retention
            );

            // Початок сесії профілю.

            QObject::connect(
                &authController,
                &AuthController::sessionStarted,
                &app,
                [
                    &authController,
                    &dockPreferences,
                    &model,
                    &readRepository,
                    &listener,
                    &scheduleCleanup,
                    &retention,
                    &writer,
                    &clipboardService,
                    &itemService
                ](qlonglong id) {
                    if (
                        authController.rememberSession()
                    ) {
                        dockPreferences.setValue(
                            QStringLiteral(
                                "auth/rememberedProfile"
                            ),
                            protectProfileId(id)
                        );
                    } else {
                        dockPreferences.remove(
                            QStringLiteral(
                                "auth/rememberedProfile"
                            )
                        );
                    }

                    dockPreferences.sync();

                    const auto mode =
                        readRepository.retentionMode(id);

                    retention.loadProfile(id, mode);

                    model.switchProfile(id);

                    const auto lifetime =
                        retentionLifetime(mode);

                    writer.post(
                        [
                            lifetime,
                            &clipboardService,
                            &itemService
                        ] {
                            clipboardService.setUnpinnedLifetime(
                                lifetime
                            );

                            itemService.setUnpinnedLifetime(
                                lifetime
                            );
                        }
                    );

                    if (!listener.start()) {
                        qWarning()
                            << "Clipboard capture is unavailable "
                               "on this platform";
                    }

                    scheduleCleanup();
                }
            );

            // Завершення сесії профілю.

            QObject::connect(
                &authController,
                &AuthController::accountDeletionStarted,
                &app,
                [&listener, &writer] {
                    listener.stop();
                    writer.flush();
                }
            );

            QObject::connect(
                &authController,
                &AuthController::accountDeletionFinished,
                &app,
                [
                    &listener,
                    &writer,
                    &expiryCollector,
                    &model
                ](bool success) {
                    if (!success) {
                        listener.start();
                        return;
                    }

                    writer.post([&expiryCollector, &model] {
                        logExpiry(expiryCollector.collectOrphans());
                        model.requestRefresh();
                    });
                }
            );

            QObject::connect(
                &authController,
                &AuthController::sessionEnded,
                &app,
                [
                    &dockPreferences,
                    &listener,
                    &retention
                ] {
                    dockPreferences.remove(
                        QStringLiteral(
                            "auth/rememberedProfile"
                        )
                    );

                    dockPreferences.sync();

                    listener.stop();

                    retention.clearProfile();
                }
            );

            QObject::connect(
                &authController,
                &AuthController::rememberSessionChanged,
                &app,
                [
                    &authController,
                    &dockPreferences
                ] {
                    dockPreferences.setValue(
                        QStringLiteral(
                            "auth/rememberSession"
                        ),
                        authController.rememberSession()
                    );

                    if (
                        !authController.rememberSession()
                    ) {
                        dockPreferences.remove(
                            QStringLiteral(
                                "auth/rememberedProfile"
                            )
                        );
                    }

                    dockPreferences.sync();
                }
            );

            QObject::connect(
                &engine,
                &QQmlApplicationEngine::objectCreationFailed,
                &app,
                [] {
                    QCoreApplication::exit(-1);
                },
                Qt::QueuedConnection
            );

            engine.load(
                QUrl(
                    QStringLiteral("qrc:/qml/main.qml")
                )
            );

            QWindow* window = nullptr;

            if (!engine.rootObjects().isEmpty()) {
                window = qobject_cast<QWindow*>(
                    engine.rootObjects().first()
                );
            }

            if (window != nullptr) {
                dock.attachWindow(window);

                if (
                    authController.rememberSession()
                ) {
                    const auto profileId =
                        unprotectProfileId(
                            dockPreferences.value(
                                QStringLiteral(
                                    "auth/rememberedProfile"
                                )
                            ).toByteArray()
                        );

                    if (
                        !profileId ||
                        !authController.resumeSession(
                            *profileId
                        )
                    ) {
                        dockPreferences.remove(
                            QStringLiteral(
                                "auth/rememberedProfile"
                            )
                        );

                        dockPreferences.sync();
                    }
                }

            } else {
                qCritical()
                    << "The main window was not created";

                QMetaObject::invokeMethod(
                    &app,
                    [] {
                        QCoreApplication::exit(-1);
                    },
                    Qt::QueuedConnection
                );
            }

            QMenu trayMenu;
            QSystemTrayIcon trayIcon;

            trayIcon.setIcon(QIcon(QStringLiteral(":/notebar.png")));
            trayIcon.setToolTip(QStringLiteral("NoteBar"));

            QAction* exitAction = trayMenu.addAction(QStringLiteral("Exit"));

            QObject::connect(exitAction, &QAction::triggered, &app, &QApplication::quit);

            trayIcon.setContextMenu(&trayMenu);

            if (QSystemTrayIcon::isSystemTrayAvailable()) {
                trayIcon.show();
            }

            cleanupTimer.start();

            exitCode = app.exec();

            trayIcon.hide();

            cleanupTimer.stop();
            listener.stop();
            writer.stop();
        }

        guard.markCleanShutdown(
            *opened.database
        );

        return exitCode;

    } catch (const std::exception& e) {
        qCritical()
            << "Fatal startup error:"
            << e.what();

        return 1;
    }
}