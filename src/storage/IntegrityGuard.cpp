#include "storage/IntegrityGuard.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "storage/Crypto.h"
#include "storage/Migrations.h"

namespace fs = std::filesystem;

namespace notebar {

namespace {

class IntegrityFailure : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

constexpr std::string_view kKeyDbId = "db_id";
constexpr std::string_view kKeyCleanShutdown = "clean_shutdown";
constexpr std::string_view kKeyHighWater = "high_water";
constexpr std::string_view kKeyMac = "mac";

std::optional<std::string> getMeta(Database& db, std::string_view key) {
    Statement statement = db.prepare("select value from meta where key = ?1");
    statement.bindText(1, key);
    if (!statement.step()) {
        return std::nullopt;
    }
    return statement.columnText(0);
}

std::string requireMeta(Database& db, std::string_view key) {
    std::optional<std::string> value = getMeta(db, key);
    if (!value) {
        throw IntegrityFailure("missing meta key: " + std::string(key));
    }
    return *value;
}

void setMeta(Database& db, std::string_view key, std::string_view value) {
    Statement statement = db.prepare(
        "insert into meta (key, value) values (?1, ?2) "
        "on conflict (key) do update set value = excluded.value");
    statement.bindText(1, key);
    statement.bindText(2, value);
    statement.step();
}

std::int64_t parseInt64(const std::string& text, std::string_view what) {
    std::int64_t value = 0;
    const char* end = text.data() + text.size();
    const std::from_chars_result result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc() || result.ptr != end) {
        throw IntegrityFailure("meta value is not a number: " + std::string(what));
    }
    return value;
}

std::string computeMac(const crypto::Bytes& key, const std::string& dbId, int schemaVersion,
                       std::int64_t highWater) {
    const std::string message = "notebar.integrity.v1|" + dbId + "|" +
                                std::to_string(schemaVersion) + "|" + std::to_string(highWater);
    return crypto::toHex(crypto::hmacSha256(key, message));
}

bool equalsConstantTime(const std::string& a, const std::string& b) {
    return crypto::constantTimeEqual(crypto::Bytes(a.begin(), a.end()),
                                     crypto::Bytes(b.begin(), b.end()));
}

bool hasSqliteHeader(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    char header[16] = {};
    in.read(header, sizeof header);
    return in.gcount() == 16 && std::memcmp(header, "SQLite format 3", 16) == 0;
}

bool quickCheckPasses(Database& db) {
    Statement statement = db.prepare("pragma quick_check");
    return statement.step() && statement.columnText(0) == "ok";
}

std::string formatStamp(std::int64_t unixSeconds) {
    const std::time_t time = static_cast<std::time_t>(unixSeconds);
    std::tm parts{};
#ifdef _WIN32
    gmtime_s(&parts, &time);
#else
    gmtime_r(&time, &parts);
#endif
    std::ostringstream out;
    out << std::put_time(&parts, "%Y%m%dT%H%M%SZ");
    return out.str();
}

} // namespace

IntegrityGuard::IntegrityGuard(fs::path databaseFile, Key key, Clock clock)
    : databaseFile_(std::move(databaseFile)), key_(std::move(key)), clock_(std::move(clock)) {}

std::int64_t IntegrityGuard::systemClock() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

IntegrityGuard::Key IntegrityGuard::loadOrCreateKey(const fs::path& keyFile) {
    std::error_code error;
    if (fs::exists(keyFile, error)) {
        std::ifstream in(keyFile, std::ios::binary);
        const Key blob((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        try {
            Key key = crypto::dpapiUnprotect(blob);
            if (key.size() == kKeySize) {
                return key;
            }
        } catch (const std::runtime_error&) {
            // Ключ втрачено (інший акаунт або пошкоджений файл): створимо новий.
        }
    }

    Key key = crypto::randomBytes(kKeySize);
    const Key blob = crypto::dpapiProtect(key);
    std::ofstream out(keyFile, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(blob.data()),
              static_cast<std::streamsize>(blob.size()));
    out.flush();
    if (!out) {
        throw std::runtime_error("cannot write integrity key file");
    }
    return key;
}

VerifiedDatabase IntegrityGuard::openAndVerify() {
    std::error_code error;
    const bool existing = fs::exists(databaseFile_, error) && fs::file_size(databaseFile_, error) > 0;
    if (!existing) {
        IntegrityReport report;
        report.outcome = OpenOutcome::CreatedNew;
        return createNew(std::move(report));
    }

    std::string reason;
    if (!hasSqliteHeader(databaseFile_)) {
        reason = "file is not a SQLite database";
    } else {
        try {
            auto db = std::make_unique<Database>(databaseFile_);
            IntegrityReport report;
            verify(*db, report);
            Migrations::apply(*db);
            writeState(*db, false);
            return {std::move(db), std::move(report)};
        } catch (const SchemaTooNewError&) {
            throw; // не пошкодження: не переносимо файл у карантин
        } catch (const IntegrityFailure& e) {
            reason = e.what();
        } catch (const DatabaseError& e) {
            reason = e.what();
        }
    }

    // З'єднання вже закрите (db знищено при виході з try).
    IntegrityReport report;
    report.outcome = OpenOutcome::QuarantinedAndRecreated;
    report.reason = reason;
    report.quarantinedTo = quarantine();
    return createNew(std::move(report));
}

void IntegrityGuard::markCleanShutdown(Database& db) const {
    writeState(db, true);
    db.checkpoint();
}

void IntegrityGuard::refreshHighWaterMark(Database& db) const {
    writeState(db, std::nullopt);
}

void IntegrityGuard::verify(Database& db, IntegrityReport& report) const {
    const int version = Migrations::currentVersion(db);
    if (version == 0) {
        throw IntegrityFailure("schema version is missing");
    }
    if (version > Migrations::latestVersion()) {
        throw SchemaTooNewError(version, Migrations::latestVersion());
    }

    const std::string dbId = requireMeta(db, kKeyDbId);
    const std::int64_t highWater =
        parseInt64(requireMeta(db, kKeyHighWater), kKeyHighWater);
    const std::string mac = requireMeta(db, kKeyMac);
    if (!equalsConstantTime(mac, computeMac(key_, dbId, version, highWater))) {
        throw IntegrityFailure("signature mismatch");
    }

    if (requireMeta(db, kKeyCleanShutdown) != "1") {
        report.uncleanShutdown = true;
        if (!quickCheckPasses(db)) {
            throw IntegrityFailure("quick_check failed after unclean shutdown");
        }
    }

    report.clockRollbackSuspected = clock_() + kClockToleranceSeconds < highWater;
}

void IntegrityGuard::writeState(Database& db, std::optional<bool> cleanShutdown) const {
    Transaction transaction(db);
    const std::string dbId = requireMeta(db, kKeyDbId);
    const std::int64_t stored = parseInt64(requireMeta(db, kKeyHighWater), kKeyHighWater);
    // high-water mark ніколи не зменшується.
    const std::int64_t highWater = std::max(stored, clock_());

    setMeta(db, kKeyHighWater, std::to_string(highWater));
    if (cleanShutdown.has_value()) {
        setMeta(db, kKeyCleanShutdown, *cleanShutdown ? "1" : "0");
    }
    setMeta(db, kKeyMac,
            computeMac(key_, dbId, Migrations::currentVersion(db), highWater));
    transaction.commit();
}

VerifiedDatabase IntegrityGuard::createNew(IntegrityReport report) const {
    if (databaseFile_.has_parent_path()) {
        fs::create_directories(databaseFile_.parent_path());
    }
    // Залишки WAL від видаленої бази не повинні потрапити в нову.
    std::error_code error;
    for (const char* extension : {"-wal", "-shm"}) {
        fs::path stale = databaseFile_;
        stale += extension;
        fs::remove(stale, error);
    }

    auto db = std::make_unique<Database>(databaseFile_);
    Migrations::apply(*db);
    writeState(*db, false);
    return {std::move(db), std::move(report)};
}

fs::path IntegrityGuard::quarantine() const {
    const fs::path directory = databaseFile_.parent_path() / "quarantine";
    fs::create_directories(directory);

    const std::string stamp = formatStamp(clock_());
    const auto targetFor = [&](const char* extension, const std::string& tag) {
        fs::path name = databaseFile_.filename();
        name += extension;
        name += "." + tag;
        return directory / name;
    };

    std::string tag = stamp;
    for (int n = 1; fs::exists(targetFor("", tag)); ++n) {
        tag = stamp + "-" + std::to_string(n);
    }

    for (const char* extension : {"", "-wal", "-shm"}) {
        fs::path source = databaseFile_;
        source += extension;
        std::error_code error;
        if (!fs::exists(source, error)) {
            continue;
        }
        fs::rename(source, targetFor(extension, tag), error);
        if (error) {
            throw std::runtime_error("cannot quarantine database file: " + error.message());
        }
    }
    return targetFor("", tag);
}

} // namespace notebar