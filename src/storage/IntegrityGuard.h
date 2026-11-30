#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "storage/Database.h"

namespace notebar {

enum class OpenOutcome {
    Opened,                  // існуюча база пройшла перевірку
    CreatedNew,              // файлу не було, створено нову
    QuarantinedAndRecreated, // перевірка не пройдена: стару в карантин, створено нову
};

struct IntegrityReport {
    OpenOutcome outcome = OpenOutcome::Opened;
    bool uncleanShutdown = false;        // минулий сеанс завершився аварійно
    bool clockRollbackSuspected = false; // системний час менший за high-water mark
    std::filesystem::path quarantinedTo; // куди переміщено стару базу
    std::string reason;                  // технічна причина невдалої перевірки
};

struct VerifiedDatabase {
    std::unique_ptr<Database> database;
    IntegrityReport report;
};

// Легка перевірка бази при старті (без повного сканування):
//  1. заголовок файлу "SQLite format 3";
//  2. версія схеми;
//  3. HMAC службових даних (db_id, версія схеми, high-water mark);
//  4. `pragma quick_check` лише після аварійного завершення;
//  5. час не менший за останній відомий (high-water mark).
// HMAC не охоплює самі записи items: мета — зробити підміну помітною, а не неможливою.
class IntegrityGuard {
public:
    using Key = std::vector<std::uint8_t>;
    using Clock = std::function<std::int64_t()>; // Unix-час, секунди

    static constexpr std::size_t kKeySize = 32;
    static constexpr std::int64_t kClockToleranceSeconds = 600;

    IntegrityGuard(std::filesystem::path databaseFile, Key key, Clock clock = &systemClock);

    static std::int64_t systemClock();

    // Читає ключ, захищений DPAPI, або створює новий. Якщо файл ключа
    // непридатний (інший обліковий запис, пошкоджений), створюється новий ключ,
    // а стара база не пройде перевірку й піде в карантин.
    static Key loadOrCreateKey(const std::filesystem::path& keyFile);

    // Кидає SchemaTooNewError, якщо база новіша за програму (файл не чіпається).
    VerifiedDatabase openAndVerify();

    // Виставляє прапорець чистого завершення, оновлює підпис, зливає WAL.
    void markCleanShutdown(Database& db) const;

    // Оновлює high-water mark і підпис (можна викликати періодично).
    void refreshHighWaterMark(Database& db) const;

private:
    void verify(Database& db, IntegrityReport& report) const;
    void writeState(Database& db, std::optional<bool> cleanShutdown) const;
    VerifiedDatabase createNew(IntegrityReport report) const;
    std::filesystem::path quarantine() const;

    std::filesystem::path databaseFile_;
    Key key_;
    Clock clock_;
};

} // namespace notebar