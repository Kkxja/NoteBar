#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <atomic>
#include <cstddef>
#include <functional>
#include <vector>

#include "models/ClipItem.h"
#include "services/ItemService.h"
#include "services/WriterThread.h"
#include "storage/IItemRepository.h"
#include "storage/ImageStore.h"

namespace notebar {

class ItemListModel : public QAbstractListModel {
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString kindFilter READ kindFilter WRITE setKindFilter NOTIFY filterChanged)
    Q_PROPERTY(bool pinnedOnly READ pinnedOnly WRITE setPinnedOnly NOTIFY filterChanged)
    Q_PROPERTY(bool newestFirst READ newestFirst WRITE setNewestFirst NOTIFY filterChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY filterChanged)
    Q_PROPERTY(QString folderFilter READ folderFilter WRITE setFolderFilter NOTIFY filterChanged)
    Q_PROPERTY(bool foldersOnly READ foldersOnly WRITE setFoldersOnly NOTIFY filterChanged)
    Q_PROPERTY(QStringList folderNames READ folderNames NOTIFY reloaded)

public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        KindRole,
        PreviewRole,
        ContentRole,
        ImageUrlRole,
        PinnedRole,
        CreatedAtRole,
        FolderRole,
        TitleRole
    };

    static constexpr std::size_t kMaxRows = 500;
    static constexpr int kPreviewChars = 300;

    ItemListModel(
        IItemRepository& reader,
        ItemService& service,
        ImageStore& images,
        WriterThread& writer,
        QObject* parent = nullptr
    );

    int rowCount(
        const QModelIndex& parent = QModelIndex()
    ) const override;

    QVariant data(
        const QModelIndex& index,
        int role = Qt::DisplayRole
    ) const override;

    QHash<int, QByteArray> roleNames() const override;

    int count() const {
        return rowCount();
    }

    QString kindFilter() const {
        return kindFilter_;
    }

    bool pinnedOnly() const {
        return pinnedOnly_;
    }

    bool newestFirst() const {
        return newestFirst_;
    }

    QString searchText() const {
        return searchText_;
    }

    QString folderFilter() const {
        return folderFilter_;
    }

    bool foldersOnly() const {
        return foldersOnly_;
    }

    QStringList folderNames() const;

    Q_INVOKABLE void setKindFilter(
        const QString& kind
    );

    Q_INVOKABLE void setPinnedOnly(bool pinned);

    Q_INVOKABLE void setNewestFirst(bool newest);

    Q_INVOKABLE void setSearchText(
        const QString& text
    );

    Q_INVOKABLE void setFolderFilter(
        const QString& folder
    );

    Q_INVOKABLE void setFoldersOnly(bool enabled);

    Q_INVOKABLE void setFolder(
        qlonglong id,
        const QString& folder
    );

    Q_INVOKABLE void removeFolder(
        const QString& folder,
        bool deleteNotes
    );

    Q_INVOKABLE void switchProfile(
        qlonglong profileId
    );

    Q_INVOKABLE void addNote(
        const QString& text,
        bool pinned = false,
        const QString& title = QString()
    );

    Q_INVOKABLE void removeItem(qlonglong id);

    Q_INVOKABLE void editText(
        qlonglong id,
        const QString& text
    );

    Q_INVOKABLE void editText(
        qlonglong id,
        const QString& text,
        const QString& title
    );

    Q_INVOKABLE void setPinned(
        qlonglong id,
        bool pinned
    );

    Q_INVOKABLE void copyToClipboard(
        qlonglong id
    );

    Q_INVOKABLE bool validTitle(
        const QString& title
    ) const;

    void requestRefresh();

public slots:
    void reload();

signals:
    void countChanged();
    void reloaded();
    void actionFailed(const QString& message);
    void filterChanged();

private:
    struct Row {
        ClipItem item;
        QString preview;
        QUrl imageUrl;
    };

    Row makeRow(const ClipItem& item) const;

    const Row* findRow(qlonglong id) const;

    void applyItems(
        std::vector<ClipItem> fresh
    );

    void updateRowIfChanged(
        std::size_t position,
        const ClipItem& item
    );

    void runOnWriter(
        std::function<void()> work
    );

    void reportFailure(
        const QString& message
    );

    IItemRepository& reader_;
    ItemService& service_;
    ImageStore& images_;
    WriterThread& writer_;

    std::vector<Row> rows_;

    std::atomic<bool> refreshPending_{false};

    QString kindFilter_ = QStringLiteral("all");

    bool pinnedOnly_ = false;
    bool newestFirst_ = true;

    QString searchText_;
    QString folderFilter_;

    bool foldersOnly_ = false;

    QStringList folderNames_;
};

} // namespace notebar