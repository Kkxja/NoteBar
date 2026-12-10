#include "controllers/ExportController.h"

#include <QMetaObject>

#include "controllers/ItemListModel.h"

namespace notebar {

ExportController::ExportController(ExportService& readerService, ExportService& writerService,
                                   WriterThread& writer, ItemListModel& model, QObject* parent)
    : QObject(parent), readerService_(readerService), writerService_(writerService),
      writer_(writer), model_(model) {}

bool ExportController::exportTo(const QUrl& file, const QString& password) {
    if (!file.isLocalFile()) {
        emit operationFinished(false, tr("Choose a local file path."));
        return false;
    }
    try {
        readerService_.exportEncrypted(file.toLocalFile().toStdWString(), password.toStdString());
        emit operationFinished(true, tr("Encrypted backup saved."));
        return true;
    } catch (const std::exception& error) {
        emit operationFinished(false, QString::fromUtf8(error.what()));
        return false;
    }
}

bool ExportController::importFrom(const QUrl& file, const QString& password) {
    if (!file.isLocalFile()) {
        emit operationFinished(false, tr("Choose a local file path."));
        return false;
    }
    const auto path = file.toLocalFile().toStdWString();
    const std::string pass = password.toStdString();
    return writer_.post([this, path, pass] {
        try {
            const std::size_t count = writerService_.importEncrypted(path, pass);
            model_.requestRefresh();
            const QString message = tr("Imported %1 items.").arg(static_cast<qulonglong>(count));
            QMetaObject::invokeMethod(this, [this, message] { emit operationFinished(true, message); },
                                      Qt::QueuedConnection);
        } catch (const std::exception& error) {
            const QString message = QString::fromUtf8(error.what());
            QMetaObject::invokeMethod(this, [this, message] { emit operationFinished(false, message); },
                                      Qt::QueuedConnection);
        }
    });
}

} // namespace notebar
