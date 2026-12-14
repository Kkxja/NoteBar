#include "storage/Migrations.h"

#include <array>
#include <string>
#include <string_view>

#include "sqlite3.h"

namespace notebar {

namespace {

struct Migration {
    int version;
    std::string_view sql;
};

constexpr std::string_view kMigration1 = R"sql(
create table meta (
    key   text primary key,
    value text not null
) without rowid;

insert into meta (key, value) values
    ('db_id', lower(hex(randomblob(16)))),
    ('clean_shutdown', '0'),
    ('high_water', '0');

create table items (
    id         integer primary key autoincrement,
    kind       integer not null check (kind in (0, 1, 2)),
    content    text,
    image_path text,
    hash       text not null,
    created_at integer not null,
    pinned     integer not null default 0 check (pinned in (0, 1)),
    expires_at integer,
    check (
        (kind = 2 and image_path is not null) or
        (kind <> 2 and content is not null)
    ),
    check (pinned = 0 or expires_at is null)
);

create index idx_items_created_at on items (created_at desc);
create index idx_items_kind_created on items (kind, created_at desc);
create index idx_items_hash on items (hash);
create index idx_items_expires_at on items (expires_at)
    where expires_at is not null;
)sql";

constexpr std::string_view kMigration2 = R"sql(
create virtual table items_fts using fts5(
    content,
    content='items',
    content_rowid='id'
);

insert into items_fts(rowid, content)
    select id, content from items where content is not null;

create trigger items_fts_insert after insert on items
    when new.content is not null begin
    insert into items_fts(rowid, content)
        values (new.id, new.content);
end;

create trigger items_fts_delete after delete on items
    when old.content is not null begin
    insert into items_fts(items_fts, rowid, content)
        values ('delete', old.id, old.content);
end;

create trigger items_fts_update after update of content on items
    when old.content is not new.content begin
    insert into items_fts(items_fts, rowid, content)
        values ('delete', old.id, old.content);
    insert into items_fts(rowid, content)
        values (new.id, new.content);
end;
)sql";

constexpr std::string_view kMigration3 = R"sql(
alter table items add column folder text not null default '';

create index idx_items_folder_created
    on items (folder, created_at desc);
)sql";

constexpr std::string_view kMigration4 = R"sql(
create table users (
    id integer primary key autoincrement,
    username text not null unique collate nocase,
    password_salt text not null,
    password_hash text not null,
    created_at integer not null
);

insert into users(
    id,
    username,
    password_salt,
    password_hash,
    created_at
)
values (1, 'Default', '', '', unixepoch());

alter table items add column user_id
    integer not null default 1 references users(id);

create index idx_items_user_created
    on items (user_id, created_at desc, id desc);

create index idx_items_user_hash
    on items (user_id, hash);
)sql";

constexpr std::string_view kMigration5 = R"sql(
alter table items add column title text not null default '';
)sql";

constexpr std::string_view kMigration6 = R"sql(
alter table users add column retention_mode
    integer not null default 1
    check (retention_mode in (0, 1, 2, 3));

update items
set expires_at = created_at + 2592000
where pinned = 0 and expires_at is null;
)sql";

constexpr std::array<Migration, 6> kMigrations{{
    {1, kMigration1},
    {2, kMigration2},
    {3, kMigration3},
    {4, kMigration4},
    {5, kMigration5},
    {6, kMigration6}
}};

} // namespace

SchemaTooNewError::SchemaTooNewError(int found, int supported)
    : DatabaseError(
        SQLITE_ERROR,
        "database schema version " + std::to_string(found) +
        " is newer than supported " + std::to_string(supported)
    ) {}

int Migrations::latestVersion() noexcept {
    return kMigrations.back().version;
}

int Migrations::currentVersion(Database& db) {
    return db.userVersion();
}

void Migrations::apply(Database& db) {
    const int current = currentVersion(db);

    if (current > latestVersion()) {
        throw SchemaTooNewError(current, latestVersion());
    }

    for (const Migration& migration : kMigrations) {
        if (migration.version <= current) {
            continue;
        }

        Transaction transaction(db);

        db.execute(migration.sql);
        db.setUserVersion(migration.version);

        transaction.commit();
    }
}

}