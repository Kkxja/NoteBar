#pragma once

#include <QObject>
#include <QUrl>

#include "services/ExportService.h"
#include "services/WriterThread.h"

namespace notebar {

class ItemListModel;

class ExportController : public QObject {
    Q_OBJECT
public:
    ExportController(ExportService& readerService, ExportService& writerService,
                     WriterThread& writer, ItemListModel& model, QObject* parent = nullptr);

    Q_INVOKABLE bool exportTo(const QUrl& file, const QString& password);
    Q_INVOKABLE bool importFrom(const QUrl& file, const QString& password);

signals:
    void operationFinished(bool success, const QString& message);

private:
    ExportService& readerService_;
    ExportService& writerService_;
    WriterThread& writer_;
    ItemListModel& model_;
};

} // namespace notebar
