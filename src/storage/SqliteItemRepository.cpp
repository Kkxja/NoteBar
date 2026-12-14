#include "storage/SqliteItemRepository.h"

#include <string>
#include <vector>

#include "sqlite3.h"

namespace notebar {

namespace {

constexpr const char* kSelectItems =
    "select id, kind, content, image_path, hash, "
    "created_at, pinned, expires_at, folder, title from items";

struct WhereClause {
    std::string sql;
    std::vector<std::int64_t> params;
};

WhereClause buildWhere(
    const ItemFilter& filter,
    std::int64_t userId
) {
    WhereClause clause;

    std::vector<std::string> parts{"user_id = ?"};
    clause.params.push_back(userId);

    if (filter.kind.has_value()) {
        parts.emplace_back("kind = ?");
        clause.params.push_back(toInt(*filter.kind));
    }

    if (filter.createdFrom.has_value()) {
        parts.emplace_back("created_at >= ?");
        clause.params.push_back(*filter.createdFrom);
    }

    if (filter.createdTo.has_value()) {
        parts.emplace_back("created_at <= ?");
        clause.params.push_back(*filter.createdTo);
    }

    if (filter.pinned.has_value()) {
        parts.emplace_back("pinned = ?");
        clause.params.push_back(*filter.pinned ? 1 : 0);
    }

    for (std::size_t i = 0; i < parts.size(); ++i) {
        clause.sql += (i == 0) ? " where " : " and ";
        clause.sql += parts[i];
    }

    return clause;
}

void bindParams(
    Statement& statement,
    const std::vector<std::int64_t>& params
) {
    int index = 1;

    for (const std::int64_t value : params) {
        statement.bindInt(index++, value);
    }
}

void bindTextOrNull(
    Statement& statement,
    int index,
    const std::string& value
) {
    if (value.empty()) {
        statement.bindNull(index);
    } else {
        statement.bindText(index, value);
    }
}

void bindOptionalInt(
    Statement& statement,
    int index,
    const std::optional<std::int64_t>& value
) {
    if (value.has_value()) {
        statement.bindInt(index, *value);
    } else {
        statement.bindNull(index);
    }
}

void bindItemFields(
    Statement& statement,
    const ClipItem& item
) {
    statement.bindInt(1, toInt(item.kind));
    bindTextOrNull(statement, 2, item.content);
    bindTextOrNull(statement, 3, item.imagePath);
    statement.bindText(4, item.hash);
    statement.bindInt(5, item.createdAt);
    statement.bindInt(6, item.pinned ? 1 : 0);
    bindOptionalInt(statement, 7, item.expiresAt);
    statement.bindText(8, item.folder);
    statement.bindText(9, item.title);
}

ClipItem readRow(const Statement& statement) {
    ClipItem item;

    item.id = statement.columnInt(0);

    const std::optional<ItemKind> kind =
        itemKindFromInt(
            static_cast<int>(statement.columnInt(1))
        );

    if (!kind.has_value()) {
        throw DatabaseError(
            SQLITE_CORRUPT,
            "items row has unknown kind"
        );
    }

    item.kind = *kind;
    item.content = statement.columnText(2);
    item.imagePath = statement.columnText(3);
    item.hash = statement.columnText(4);
    item.createdAt = statement.columnInt(5);
    item.pinned = statement.columnInt(6) != 0;

    if (!statement.isNull(7)) {
        item.expiresAt = statement.columnInt(7);
    }

    item.folder = statement.columnText(8);
    item.title = statement.columnText(9);

    return item;
}

} // namespace

std::int64_t SqliteItemRepository::add(
    const ClipItem& item
) {
    validateForStorage(item);

    Statement statement = db_.prepare(
        "insert into items ("
        "kind, content, image_path, hash, "
        "created_at, pinned, expires_at, folder, title, user_id"
        ") values ("
        "?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10"
        ")"
    );

    bindItemFields(statement, item);
    statement.bindInt(10, userId_.load());
    statement.step();

    return db_.lastInsertRowId();
}

std::optional<ClipItem> SqliteItemRepository::get(
    std::int64_t id
) const {
    Statement statement = db_.prepare(
        std::string(kSelectItems) +
        " where id = ?1 and user_id = ?2"
    );

    statement.bindInt(1, id);
    statement.bindInt(2, userId_.load());

    if (!statement.step()) {
        return std::nullopt;
    }

    return readRow(statement);
}

std::vector<ClipItem> SqliteItemRepository::list(
    const ItemQuery& query
) const {
    const WhereClause where =
        buildWhere(query.filter, userId_.load());

    std::string sql =
        std::string(kSelectItems) + where.sql;

    bool hasPredicate = !where.sql.empty();

    const auto addPredicate =
        [&sql, &hasPredicate](const std::string& predicate) {
            sql += hasPredicate ? " and " : " where ";
            sql += predicate;
            hasPredicate = true;
        };

    if (query.foldersOnly) {
        addPredicate("folder <> ''");
    }

    if (query.folder.has_value()) {
        addPredicate("folder = ?");
    }

    if (!query.searchText.empty()) {
        addPredicate(
            "id in (select rowid from items_fts "
            "where items_fts match ?)"
        );
    }

    sql += " order by ";

    if (query.pinnedFirst) {
        sql += "pinned desc, ";
    }

    sql += (query.order == SortOrder::NewestFirst)
        ? "created_at desc, id desc"
        : "created_at asc, id asc";

    const bool paged =
        query.limit != 0 || query.offset != 0;

    if (paged) {
        sql += " limit ? offset ?";
    }

    Statement statement = db_.prepare(sql);

    bindParams(statement, where.params);

    int nextParameter =
        static_cast<int>(where.params.size()) + 1;

    if (query.folder.has_value()) {
        statement.bindText(
            nextParameter++,
            *query.folder
        );
    }

    const int searchIndex = nextParameter;

    if (!query.searchText.empty()) {
        statement.bindText(
            searchIndex,
            query.searchText
        );
    }

    if (paged) {
        const int next =
            searchIndex + (query.searchText.empty() ? 0 : 1);

        statement.bindInt(
            next,
            query.limit == 0
                ? -1
                : static_cast<std::int64_t>(query.limit)
        );

        statement.bindInt(
            next + 1,
            static_cast<std::int64_t>(query.offset)
        );
    }

    std::vector<ClipItem> items;

    while (statement.step()) {
        items.push_back(readRow(statement));
    }

    return items;
}

std::size_t SqliteItemRepository::count(
    const ItemFilter& filter
) const {
    const WhereClause where =
        buildWhere(filter, userId_.load());

    Statement statement = db_.prepare(
        "select count(*) from items" + where.sql
    );

    bindParams(statement, where.params);
    statement.step();

    return static_cast<std::size_t>(
        statement.columnInt(0)
    );
}

bool SqliteItemRepository::update(
    const ClipItem& item
) {
    validateForStorage(item);

    Statement statement = db_.prepare(
        "update items set "
        "kind = ?1, "
        "content = ?2, "
        "image_path = ?3, "
        "hash = ?4, "
        "created_at = ?5, "
        "pinned = ?6, "
        "expires_at = ?7, "
        "folder = ?8, "
        "title = ?9 "
        "where id = ?10 and user_id = ?11"
    );

    bindItemFields(statement, item);

    statement.bindInt(10, item.id);
    statement.bindInt(11, userId_.load());
    statement.step();

    return db_.changes() > 0;
}

bool SqliteItemRepository::pin(std::int64_t id) {
    Statement statement = db_.prepare(
        "update items set pinned = 1, expires_at = null "
        "where id = ?1 and user_id = ?2"
    );

    statement.bindInt(1, id);
    statement.bindInt(2, userId_.load());
    statement.step();

    return db_.changes() > 0;
}

bool SqliteItemRepository::unpin(
    std::int64_t id,
    std::optional<std::int64_t> expiresAt
) {
    Statement statement = db_.prepare(
        "update items set pinned = 0, expires_at = ?2 "
        "where id = ?1 and user_id = ?3"
    );

    statement.bindInt(1, id);
    bindOptionalInt(statement, 2, expiresAt);
    statement.bindInt(3, userId_.load());
    statement.step();

    return db_.changes() > 0;
}

bool SqliteItemRepository::remove(std::int64_t id) {
    Statement statement = db_.prepare(
        "delete from items where id = ?1 and user_id = ?2"
    );

    statement.bindInt(1, id);
    statement.bindInt(2, userId_.load());
    statement.step();

    return db_.changes() > 0;
}

std::optional<ClipItem> SqliteItemRepository::findByHash(
    std::string_view hash
) const {
    Statement statement = db_.prepare(
        std::string(kSelectItems) +
        " where user_id = ?1 and hash = ?2 "
        "order by created_at desc, id desc limit 1"
    );

    statement.bindInt(1, userId_.load());
    statement.bindText(2, hash);

    if (!statement.step()) {
        return std::nullopt;
    }

    return readRow(statement);
}

std::size_t SqliteItemRepository::countByImagePath(
    std::string_view imagePath
) const {
    Statement statement = db_.prepare(
        "select count(*) from items where image_path = ?1"
    );

    statement.bindText(1, imagePath);
    statement.step();

    return static_cast<std::size_t>(
        statement.columnInt(0)
    );
}

std::vector<ClipItem> SqliteItemRepository::listExpired(
    std::int64_t now,
    std::size_t limit
) const {
    std::string sql =
        std::string(kSelectItems) +
        " where user_id = ?1 "
        "and pinned = 0 "
        "and expires_at is not null "
        "and expires_at <= ?2 "
        "order by expires_at asc, id asc";

    if (limit != 0) {
        sql += " limit ?3";
    }

    Statement statement = db_.prepare(sql);

    statement.bindInt(1, userId_.load());
    statement.bindInt(2, now);

    if (limit != 0) {
        statement.bindInt(
            3,
            static_cast<std::int64_t>(limit)
        );
    }

    std::vector<ClipItem> items;

    while (statement.step()) {
        items.push_back(readRow(statement));
    }

    return items;
}

// Налаштування терміну зберігання профілю.

RetentionMode SqliteItemRepository::retentionMode(
    std::int64_t userId
) const {
    Statement statement = db_.prepare(
        "select retention_mode from users where id = ?1"
    );

    statement.bindInt(1, userId);

    if (!statement.step()) {
        throw DatabaseError(
            SQLITE_NOTFOUND,
            "Profile not found"
        );
    }

    return retentionModeFromInt(
        static_cast<int>(statement.columnInt(0))
    );
}

void SqliteItemRepository::updateRetention(
    std::int64_t userId,
    RetentionMode mode
) {
    Transaction transaction(db_);

    Statement profile = db_.prepare(
        "update users set retention_mode = ?1 "
        "where id = ?2"
    );

    profile.bindInt(1, static_cast<int>(mode));
    profile.bindInt(2, userId);
    profile.step();

    if (db_.changes() != 1) {
        throw DatabaseError(
            SQLITE_NOTFOUND,
            "Profile not found"
        );
    }

    const auto lifetime = retentionLifetime(mode);

    if (lifetime.has_value()) {
        Statement items = db_.prepare(
            "update items "
            "set expires_at = created_at + ?1 "
            "where user_id = ?2 and pinned = 0"
        );

        items.bindInt(1, *lifetime);
        items.bindInt(2, userId);
        items.step();

    } else {
        Statement items = db_.prepare(
            "update items set expires_at = null "
            "where user_id = ?1 and pinned = 0"
        );

        items.bindInt(1, userId);
        items.step();
    }

    transaction.commit();
}

// Очищення прострочених нотаток усіх профілів.

std::size_t SqliteItemRepository::removeAllExpired(
    std::int64_t now
) {
    Statement statement = db_.prepare(
        "delete from items "
        "where pinned = 0 "
        "and expires_at is not null "
        "and expires_at <= ?1 "
        "and user_id in ("
        "select id from users "
        "where retention_mode in (1, 2)"
        ")"
    );

    statement.bindInt(1, now);
    statement.step();

    return static_cast<std::size_t>(db_.changes());
}

// Викликається лише при запуску застосунку.

std::size_t SqliteItemRepository::removeRestartItems() {
    db_.execute(
        "delete from items "
        "where pinned = 0 "
        "and user_id in ("
        "select id from users where retention_mode = 0"
        ")"
    );

    return static_cast<std::size_t>(db_.changes());
}

}