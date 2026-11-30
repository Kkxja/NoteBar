#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

struct sqlite3;
struct sqlite3_stmt;

namespace notebar {

class DatabaseError : public std::runtime_error {
public:
    DatabaseError(int code, const std::string& message);
    int code() const noexcept { return code_; }

private:
    int code_;
};

// RAII-обгортка над sqlite3_stmt. Індекси параметрів — з 1, колонок — з 0.
class Statement {
public:
    Statement(Statement&&) noexcept = default;
    Statement& operator=(Statement&&) noexcept = default;
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
    ~Statement() = default;

    void bindInt(int index, std::int64_t value);
    void bindText(int index, std::string_view value);
    void bindNull(int index);

    // true — є рядок результату, false — виконання завершено.
    bool step();
    // Готує запит до повторного виконання і скидає прив'язані значення.
    void reset();

    std::int64_t columnInt(int column) const;
    std::string columnText(int column) const;
    bool isNull(int column) const;

private:
    friend class Database;
    struct Deleter {
        void operator()(sqlite3_stmt* statement) const noexcept;
    };
    explicit Statement(sqlite3_stmt* statement) noexcept;

    std::unique_ptr<sqlite3_stmt, Deleter> statement_;
};

// З'єднання з SQLite. Відкриває (або створює) файл, вмикає WAL.
// Об'єкт не копіюється; використання з кількох потоків — через окремий
// потік запису (етап 4).
class Database {
public:
    static constexpr const char* kInMemory = ":memory:";

    explicit Database(const std::filesystem::path& file);
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    ~Database() = default;

    void execute(std::string_view sql);
    Statement prepare(std::string_view sql);

    std::int64_t lastInsertRowId() const;
    int changes() const;

    int userVersion();
    void setUserVersion(int version);

    // Зливає WAL в основний файл і обрізає його.
    void checkpoint();

    sqlite3* handle() noexcept { return db_.get(); }

private:
    struct Closer {
        void operator()(sqlite3* db) const noexcept;
    };
    std::unique_ptr<sqlite3, Closer> db_;
};

// Транзакція: без commit() у деструкторі робить rollback.
class Transaction {
public:
    explicit Transaction(Database& db);
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;
    ~Transaction();

    void commit();

private:
    Database& db_;
    bool finished_ = false;
};

} // namespace notebar