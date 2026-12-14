#include "controllers/ItemListModel.h"
#include "models/NoteTitle.h"

#include <QClipboard>
#include <QDateTime>
#include <QDebug>
#include <QGuiApplication>
#include <QImage>
#include <QMetaObject>
#include <QRegularExpression>

#include <algorithm>
#include <exception>
#include <filesystem>
#include <unordered_set>
#include <utility>

namespace notebar {

namespace {

constexpr std::size_t kPreviewBytes = 2048;

QString fromUtf8(const std::string& text) {
    return QString::fromUtf8(
        text.data(),
        static_cast<qsizetype>(text.size())
    );
}

QString kindName(ItemKind kind) {
    const std::string_view name = toString(kind);

    return QString::fromLatin1(
        name.data(),
        static_cast<qsizetype>(name.size())
    );
}

QString makePreview(const ClipItem& item) {
    if (item.kind == ItemKind::Image) {
        return {};
    }

    const std::size_t take =
        std::min(item.content.size(), kPreviewBytes);

    QString text = QString::fromUtf8(
        item.content.data(),
        static_cast<qsizetype>(take)
    );

    const bool cut =
        item.content.size() > take ||
        text.size() > ItemListModel::kPreviewChars;

    text.truncate(ItemListModel::kPreviewChars);

    if (cut) {
        text += QChar(0x2026);
    }

    return text;
}

QString describe(TextOutcome outcome) {
    switch (outcome) {
    case TextOutcome::Ok:
        return {};

    case TextOutcome::NotFound:
        return ItemListModel::tr("Запис уже не існує");

    case TextOutcome::NotEditable:
        return ItemListModel::tr("Зображення не можна редагувати");

    case TextOutcome::Empty:
        return ItemListModel::tr("Текст порожній");

    case TextOutcome::TooLarge:
        return ItemListModel::tr("Текст завеликий");

    case TextOutcome::InvalidTitle:
        return ItemListModel::tr(
            "Title must contain no more than 10 words and 80 characters"
        );
    }

    return {};
}

} // namespace

ItemListModel::ItemListModel(
    IItemRepository& reader,
    ItemService& service,
    ImageStore& images,
    WriterThread& writer,
    QObject* parent
)
    : QAbstractListModel(parent),
      reader_(reader),
      service_(service),
      images_(images),
      writer_(writer) {}

int ItemListModel::rowCount(
    const QModelIndex& parent
) const {
    return parent.isValid()
        ? 0
        : static_cast<int>(rows_.size());
}

QStringList ItemListModel::folderNames() const {
    return folderNames_;
}

QVariant ItemListModel::data(
    const QModelIndex& index,
    int role
) const {
    if (
        !index.isValid() ||
        index.row() < 0 ||
        index.row() >= rowCount()
    ) {
        return {};
    }

    const Row& row =
        rows_[static_cast<std::size_t>(index.row())];

    const ClipItem& item = row.item;

    switch (role) {
    case Qt::DisplayRole:
    case PreviewRole:
        return row.preview;

    case IdRole:
        return static_cast<qlonglong>(item.id);

    case KindRole:
        return kindName(item.kind);

    case ContentRole:
        return fromUtf8(item.content);

    case ImageUrlRole:
        return row.imageUrl;

    case PinnedRole:
        return item.pinned;

    case CreatedAtRole:
        return QDateTime::fromSecsSinceEpoch(
            item.createdAt
        );

    case FolderRole:
        return fromUtf8(item.folder);

    case TitleRole:
        return fromUtf8(item.title);

    default:
        return {};
    }
}

QHash<int, QByteArray> ItemListModel::roleNames() const {
    return {
        {IdRole, "itemId"},
        {KindRole, "kind"},
        {PreviewRole, "preview"},
        {ContentRole, "content"},
        {ImageUrlRole, "imageUrl"},
        {PinnedRole, "pinned"},
        {CreatedAtRole, "createdAt"},
        {FolderRole, "folderName"},
        {TitleRole, "noteTitle"}
    };
}

bool ItemListModel::validTitle(
    const QString& title
) const {
    return isValidTitle(title);
}

void ItemListModel::addNote(
    const QString& text,
    bool pinned,
    const QString& title
) {
    if (!validTitle(title)) {
        emit actionFailed(
            describe(TextOutcome::InvalidTitle)
        );
        return;
    }

    const std::string utf8 =
        text.toUtf8().toStdString();

    const std::string titleUtf8 =
        normalizeTitle(title).toUtf8().toStdString();

    runOnWriter(
        [this, utf8, pinned, titleUtf8] {
            const AddTextResult result =
                service_.addText(
                    utf8,
                    pinned,
                    titleUtf8
                );

            if (result.outcome != TextOutcome::Ok) {
                reportFailure(
                    describe(result.outcome)
                );
            }
        }
    );
}

void ItemListModel::setKindFilter(
    const QString& kind
) {
    if (
        kind != QStringLiteral("all") &&
        kind != QStringLiteral("text") &&
        kind != QStringLiteral("url") &&
        kind != QStringLiteral("image")
    ) {
        return;
    }

    if (kindFilter_ == kind) {
        return;
    }

    kindFilter_ = kind;

    emit filterChanged();

    reload();
}

void ItemListModel::setPinnedOnly(bool pinned) {
    if (pinnedOnly_ == pinned) {
        return;
    }

    pinnedOnly_ = pinned;

    emit filterChanged();

    reload();
}

void ItemListModel::setNewestFirst(bool newest) {
    if (newestFirst_ == newest) {
        return;
    }

    newestFirst_ = newest;

    emit filterChanged();

    reload();
}

void ItemListModel::setSearchText(
    const QString& text
) {
    if (searchText_ == text) {
        return;
    }

    searchText_ = text;

    emit filterChanged();

    reload();
}

void ItemListModel::setFolderFilter(
    const QString& folder
) {
    if (folderFilter_ == folder) {
        return;
    }

    folderFilter_ = folder;

    emit filterChanged();

    reload();
}

void ItemListModel::setFoldersOnly(bool enabled) {
    if (foldersOnly_ == enabled) {
        return;
    }

    foldersOnly_ = enabled;

    emit filterChanged();

    reload();
}

void ItemListModel::setFolder(
    qlonglong id,
    const QString& folder
) {
    const std::string utf8 =
        folder.trimmed().toUtf8().toStdString();

    runOnWriter([this, id, utf8] {
        if (!service_.setFolder(id, utf8)) {
            reportFailure(
                tr("Не вдалося перемістити запис до папки")
            );
        }
    });
}

void ItemListModel::removeFolder(
    const QString& folder,
    bool deleteNotes
) {
    if (folder.isEmpty()) {
        return;
    }

    const std::string utf8 =
        folder.toUtf8().toStdString();

    runOnWriter([this, utf8, deleteNotes] {
        if (!service_.removeFolder(utf8, deleteNotes)) {
            reportFailure(
                tr("Could not delete the group")
            );
        }
    });

    if (folderFilter_ == folder) {
        setFolderFilter(QString());
    }
}

void ItemListModel::switchProfile(
    qlonglong profileId
) {
    if (profileId <= 0) {
        return;
    }

    reader_.setUserId(profileId);

    const bool accepted =
        writer_.post([this, profileId] {
            service_.setUserId(profileId);
            requestRefresh();
        });

    if (!accepted) {
        emit actionFailed(
            tr("Не вдалося перемкнути профіль")
        );
    }
}

void ItemListModel::removeItem(qlonglong id) {
    runOnWriter([this, id] {
        service_.remove(id);
    });
}

void ItemListModel::editText(
    qlonglong id,
    const QString& text
) {
    const std::string utf8 =
        text.toUtf8().toStdString();

    runOnWriter([this, id, utf8] {
        const TextOutcome outcome =
            service_.editText(id, utf8);

        if (outcome != TextOutcome::Ok) {
            reportFailure(describe(outcome));
        }
    });
}

void ItemListModel::editText(
    qlonglong id,
    const QString& text,
    const QString& title
) {
    if (!validTitle(title)) {
        emit actionFailed(
            describe(TextOutcome::InvalidTitle)
        );
        return;
    }

    const std::string utf8 =
        text.toUtf8().toStdString();

    const std::string titleUtf8 =
        normalizeTitle(title).toUtf8().toStdString();

    runOnWriter([this, id, utf8, titleUtf8] {
        const TextOutcome outcome =
            service_.editText(
                id,
                utf8,
                titleUtf8
            );

        if (outcome != TextOutcome::Ok) {
            reportFailure(describe(outcome));
        }
    });
}

void ItemListModel::setPinned(
    qlonglong id,
    bool pinned
) {
    runOnWriter([this, id, pinned] {
        const bool found =
            pinned
                ? service_.pin(id)
                : service_.unpin(id);

        if (!found) {
            reportFailure(
                describe(TextOutcome::NotFound)
            );
        }
    });
}

void ItemListModel::copyToClipboard(
    qlonglong id
) {
    const Row* row = findRow(id);

    if (row == nullptr) {
        emit actionFailed(
            describe(TextOutcome::NotFound)
        );
        return;
    }

    QClipboard* clipboard =
        QGuiApplication::clipboard();

    if (clipboard == nullptr) {
        emit actionFailed(
            tr("Буфер обміну недоступний")
        );
        return;
    }

    const ClipItem& item = row->item;

    if (item.kind != ItemKind::Image) {
        clipboard->setText(
            fromUtf8(item.content)
        );
        return;
    }

    try {
        const std::optional<crypto::Bytes> bytes =
            images_.load(item.imagePath);

        QImage image;

        if (bytes.has_value()) {
            const QByteArray raw(
                reinterpret_cast<const char*>(
                    bytes->data()
                ),
                static_cast<qsizetype>(
                    bytes->size()
                )
            );

            image.loadFromData(raw, "PNG");
        }

        if (image.isNull()) {
            emit actionFailed(
                tr("Не вдалося прочитати зображення")
            );
            return;
        }

        clipboard->setImage(image);

    } catch (const ImageStoreError&) {
        emit actionFailed(
            tr("Не вдалося прочитати зображення")
        );
    }
}

void ItemListModel::requestRefresh() {
    if (!refreshPending_.exchange(true)) {
        QMetaObject::invokeMethod(
            this,
            &ItemListModel::reload,
            Qt::QueuedConnection
        );
    }
}

void ItemListModel::reload() {
    refreshPending_.store(false);

    try {
        ItemQuery foldersQuery;

        const std::vector<ClipItem> allItems =
            reader_.list(foldersQuery);

        folderNames_.clear();

        for (const ClipItem& item : allItems) {
            if (item.folder.empty()) {
                continue;
            }

            const QString name =
                fromUtf8(item.folder);

            if (!folderNames_.contains(name)) {
                folderNames_.push_back(name);
            }
        }

        folderNames_.sort(Qt::CaseInsensitive);

        ItemQuery query;

        if (!folderFilter_.isEmpty()) {
            query.folder =
                folderFilter_.toUtf8().toStdString();
        }

        query.foldersOnly = foldersOnly_;

        const QStringList terms =
            searchText_.toCaseFolded().split(
                QRegularExpression(
                    QStringLiteral("[^\\p{L}\\p{N}_]+")
                ),
                Qt::SkipEmptyParts
            );

        for (const QString& term : terms) {
            query.searchText +=
                term.toUtf8().toStdString() + "* ";
        }

        if (kindFilter_ == QStringLiteral("text")) {
            query.filter.kind = ItemKind::Text;

        } else if (
            kindFilter_ == QStringLiteral("url")
        ) {
            query.filter.kind = ItemKind::Url;

        } else if (
            kindFilter_ == QStringLiteral("image")
        ) {
            query.filter.kind = ItemKind::Image;
        }

        if (pinnedOnly_) {
            query.filter.pinned = true;
        }

        query.pinnedFirst =
            newestFirst_ && !pinnedOnly_;

        query.order =
            newestFirst_
                ? SortOrder::NewestFirst
                : SortOrder::OldestFirst;

        query.limit = kMaxRows;

        applyItems(reader_.list(query));

    } catch (const std::exception& e) {
        qWarning()
            << "Cannot refresh the item list:"
            << e.what();

        emit actionFailed(
            tr("Не вдалося оновити список")
        );
    }

    emit reloaded();
}

ItemListModel::Row ItemListModel::makeRow(
    const ClipItem& item
) const {
    Row row;

    row.item = item;
    row.preview = makePreview(item);

    if (item.kind == ItemKind::Image) {
        try {
            const std::filesystem::path path =
                images_.pathFor(item.imagePath);

            row.imageUrl = QUrl::fromLocalFile(
                QString::fromStdWString(
                    path.wstring()
                )
            );

        } catch (const ImageStoreError&) {
            // Запис залишається, навіть якщо файл недоступний.
        }
    }

    return row;
}

const ItemListModel::Row* ItemListModel::findRow(
    qlonglong id
) const {
    for (const Row& row : rows_) {
        if (row.item.id == id) {
            return &row;
        }
    }

    return nullptr;
}

void ItemListModel::updateRowIfChanged(
    std::size_t position,
    const ClipItem& item
) {
    if (rows_[position].item == item) {
        return;
    }

    rows_[position] = makeRow(item);

    const QModelIndex changed =
        index(static_cast<int>(position));

    emit dataChanged(changed, changed);
}

void ItemListModel::applyItems(
    std::vector<ClipItem> fresh
) {
    const int countBefore = rowCount();

    std::unordered_set<std::int64_t> freshIds;

    freshIds.reserve(fresh.size());

    for (const ClipItem& item : fresh) {
        freshIds.insert(item.id);
    }

    for (int row = rowCount() - 1; row >= 0; --row) {
        const auto position =
            static_cast<std::ptrdiff_t>(row);

        if (
            freshIds.count(
                rows_[static_cast<std::size_t>(row)].item.id
            ) == 0
        ) {
            beginRemoveRows(
                QModelIndex(),
                row,
                row
            );

            rows_.erase(
                rows_.begin() + position
            );

            endRemoveRows();
        }
    }

    for (
        std::size_t target = 0;
        target < fresh.size();
        ++target
    ) {
        if (
            target < rows_.size() &&
            rows_[target].item.id == fresh[target].id
        ) {
            updateRowIfChanged(
                target,
                fresh[target]
            );
            continue;
        }

        std::size_t from = target + 1;

        while (
            from < rows_.size() &&
            rows_[from].item.id != fresh[target].id
        ) {
            ++from;
        }

        if (from < rows_.size()) {
            if (from == target) {
                updateRowIfChanged(
                    target,
                    fresh[target]
                );
                continue;
            }

            beginMoveRows(
                QModelIndex(),
                static_cast<int>(from),
                static_cast<int>(from),
                QModelIndex(),
                static_cast<int>(target)
            );

            std::rotate(
                rows_.begin() +
                    static_cast<std::ptrdiff_t>(target),

                rows_.begin() +
                    static_cast<std::ptrdiff_t>(from),

                rows_.begin() +
                    static_cast<std::ptrdiff_t>(from) + 1
            );

            endMoveRows();

            updateRowIfChanged(
                target,
                fresh[target]
            );

        } else {
            beginInsertRows(
                QModelIndex(),
                static_cast<int>(target),
                static_cast<int>(target)
            );

            rows_.insert(
                rows_.begin() +
                    static_cast<std::ptrdiff_t>(target),
                makeRow(fresh[target])
            );

            endInsertRows();
        }
    }

    if (rowCount() != countBefore) {
        emit countChanged();
    }
}

void ItemListModel::runOnWriter(
    std::function<void()> work
) {
    const bool accepted = writer_.post(
        [this, work = std::move(work)] {
            try {
                work();
            } catch (...) {
                requestRefresh();
                throw;
            }

            requestRefresh();
        }
    );

    if (!accepted) {
        emit actionFailed(
            tr("Збереження зупинено, дію не виконано")
        );
    }
}

void ItemListModel::reportFailure(
    const QString& message
) {
    QMetaObject::invokeMethod(
        this,
        [this, message] {
            emit actionFailed(message);
        },
        Qt::QueuedConnection
    );
}

}