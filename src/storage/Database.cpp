#include "storage/Database.h"

#include "sqlite3.h"

namespace notebar {

namespace {

std::string describe(sqlite3* db, int code) {
    if (db != nullptr) {
        return sqlite3_errmsg(db);
    }
    return sqlite3_errstr(code);
}

[[noreturn]] void raise(sqlite3* db, int code) {
    throw DatabaseError(code, describe(db, code));
}

void checkOk(sqlite3_stmt* statement, int code) {
    if (code != SQLITE_OK) {
        raise(sqlite3_db_handle(statement), code);
    }
}

} // namespace

DatabaseError::DatabaseError(int code, const std::string& message)
    : std::runtime_error(message), code_(code) {}

// ---------------------------------------------------------------- Statement

void Statement::Deleter::operator()(sqlite3_stmt* statement) const noexcept {
    sqlite3_finalize(statement);
}

Statement::Statement(sqlite3_stmt* statement) noexcept : statement_(statement) {}

void Statement::bindInt(int index, std::int64_t value) {
    checkOk(statement_.get(), sqlite3_bind_int64(statement_.get(), index, value));
}

void Statement::bindText(int index, std::string_view value) {
    // Порожній string_view може мати data() == nullptr, а це було б NULL.
    const char* text = value.empty() ? "" : value.data();
    checkOk(statement_.get(), sqlite3_bind_text(statement_.get(), index, text,
                                                static_cast<int>(value.size()),
                                                SQLITE_TRANSIENT));
}

void Statement::bindNull(int index) {
    checkOk(statement_.get(), sqlite3_bind_null(statement_.get(), index));
}

bool Statement::step() {
    const int code = sqlite3_step(statement_.get());
    if (code == SQLITE_ROW) {
        return true;
    }
    if (code == SQLITE_DONE) {
        return false;
    }
    raise(sqlite3_db_handle(statement_.get()), code);
}

void Statement::reset() {
    sqlite3_reset(statement_.get());
    sqlite3_clear_bindings(statement_.get());
}

std::int64_t Statement::columnInt(int column) const {
    return sqlite3_column_int64(statement_.get(), column);
}

std::string Statement::columnText(int column) const {
    const unsigned char* text = sqlite3_column_text(statement_.get(), column);
    if (text == nullptr) {
        return {};
    }
    const int size = sqlite3_column_bytes(statement_.get(), column);
    return std::string(reinterpret_cast<const char*>(text), static_cast<std::size_t>(size));
}

bool Statement::isNull(int column) const {
    return sqlite3_column_type(statement_.get(), column) == SQLITE_NULL;
}

// ----------------------------------------------------------------- Database

void Database::Closer::operator()(sqlite3* db) const noexcept {
    sqlite3_close_v2(db);
}

Database::Database(const std::filesystem::path& file) {
    sqlite3* raw = nullptr;
    const std::string location = file.u8string();
    const int code = sqlite3_open_v2(location.c_str(), &raw,
                                     SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE |
                                         SQLITE_OPEN_FULLMUTEX,
                                     nullptr);
    db_.reset(raw);
    if (code != SQLITE_OK) {
        raise(db_.get(), code);
    }

    sqlite3_busy_timeout(db_.get(), 5000);
    execute("pragma journal_mode = wal");
    execute("pragma synchronous = normal");
    execute("pragma foreign_keys = on");
}

void Database::execute(std::string_view sql) {
    const std::string text(sql);
    char* error = nullptr;
    const int code = sqlite3_exec(db_.get(), text.c_str(), nullptr, nullptr, &error);
    if (code != SQLITE_OK) {
        std::string message = (error != nullptr) ? error : sqlite3_errstr(code);
        sqlite3_free(error);
        throw DatabaseError(code, message);
    }
}

Statement Database::prepare(std::string_view sql) {
    sqlite3_stmt* raw = nullptr;
    const int code =
        sqlite3_prepare_v2(db_.get(), sql.data(), static_cast<int>(sql.size()), &raw, nullptr);
    if (code != SQLITE_OK) {
        sqlite3_finalize(raw);
        raise(db_.get(), code);
    }
    return Statement(raw);
}

std::int64_t Database::lastInsertRowId() const {
    return sqlite3_last_insert_rowid(db_.get());
}

int Database::changes() const {
    return sqlite3_changes(db_.get());
}

int Database::userVersion() {
    Statement statement = prepare("pragma user_version");
    statement.step();
    return static_cast<int>(statement.columnInt(0));
}

void Database::setUserVersion(int version) {
    execute("pragma user_version = " + std::to_string(version));
}

void Database::checkpoint() {
    execute("pragma wal_checkpoint(truncate)");
}

// -------------------------------------------------------------- Transaction

Transaction::Transaction(Database& db) : db_(db) {
    db_.execute("begin immediate");
}

Transaction::~Transaction() {
    if (!finished_) {
        try {
            db_.execute("rollback");
        } catch (...) {
            // Деструктор не кидає винятків.
        }
    }
}

void Transaction::commit() {
    db_.execute("commit");
    finished_ = true;
}

} // namespace notebar