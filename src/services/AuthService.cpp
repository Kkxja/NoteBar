#include "services/AuthService.h"

#include <chrono>
#include <cctype>

#include "storage/Crypto.h"

namespace notebar {

namespace {

std::int64_t nowSeconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

bool validUsername(const std::string& name) {
    if (name.empty() || name.size() > 64) {
        return false;
    }
    for (const unsigned char ch : name) {
        if (std::iscntrl(ch) != 0) {
            return false;
        }
    }
    return true;
}

} // namespace

std::vector<UserProfile> AuthService::profiles() const {
    Statement statement = database_.prepare(
        "select id, username, password_hash from users order by username collate nocase");
    std::vector<UserProfile> result;
    while (statement.step()) {
        UserProfile profile;
        profile.id = statement.columnInt(0);
        profile.username = statement.columnText(1);
        profile.passwordSetupRequired = statement.columnText(2).empty();
        result.push_back(std::move(profile));
    }
    return result;
}

std::optional<std::int64_t> AuthService::authenticate(const std::string& username,
                                                     const std::string& password) const {
    Statement statement = database_.prepare(
        "select id, password_salt, password_hash from users where username = ?1 collate nocase");
    statement.bindText(1, username);
    if (!statement.step()) {
        const auto dummySalt = crypto::Bytes(16, 0x5a);
        (void)crypto::pbkdf2HmacSha256(password, dummySalt, iterations_);
        return std::nullopt;
    }
    const std::int64_t id = statement.columnInt(0);
    const std::string saltHex = statement.columnText(1);
    const std::string expectedHex = statement.columnText(2);
    if (saltHex.empty() || expectedHex.empty()) {
        return std::nullopt;
    }
    const std::string saltBytes = [&] {
        crypto::Bytes bytes;
        bytes.reserve(saltHex.size() / 2);
        for (std::size_t i = 0; i + 1 < saltHex.size(); i += 2) {
            const unsigned value = static_cast<unsigned>(std::stoul(saltHex.substr(i, 2), nullptr, 16));
            bytes.push_back(static_cast<std::uint8_t>(value));
        }
        return std::string(bytes.begin(), bytes.end());
    }();
    const crypto::Bytes salt(saltBytes.begin(), saltBytes.end());
    const std::string actualHex = crypto::toHex(crypto::pbkdf2HmacSha256(password, salt,
                                                                          iterations_));
    const crypto::Bytes actual(actualHex.begin(), actualHex.end());
    const crypto::Bytes expected(expectedHex.begin(), expectedHex.end());
    return crypto::constantTimeEqual(actual, expected) ? std::optional<std::int64_t>(id)
                                                       : std::nullopt;
}

std::optional<std::int64_t> AuthService::createProfile(const std::string& username,
                                                       const std::string& password) {
    if (!validUsername(username) || !validPassword(password)) {
        return std::nullopt;
    }
    const crypto::Bytes salt = crypto::randomBytes(16);
    const std::string saltHex = crypto::toHex(salt);
    const std::string hashHex = crypto::toHex(
        crypto::pbkdf2HmacSha256(password, salt, iterations_));
    try {
        Statement insert = database_.prepare(
            "insert into users(username, password_salt, password_hash, created_at) "
            "values (?1, ?2, ?3, ?4)");
        insert.bindText(1, username);
        insert.bindText(2, saltHex);
        insert.bindText(3, hashHex);
        insert.bindInt(4, nowSeconds());
        insert.step();
        return database_.lastInsertRowId();
    } catch (const DatabaseError&) {
        return std::nullopt;
    }
}

bool AuthService::setInitialPassword(std::int64_t profileId, const std::string& password) {
    if (!validPassword(password)) {
        return false;
    }
    const crypto::Bytes salt = crypto::randomBytes(16);
    const std::string saltHex = crypto::toHex(salt);
    const std::string hashHex = crypto::toHex(
        crypto::pbkdf2HmacSha256(password, salt, iterations_));
    Statement update = database_.prepare(
        "update users set password_salt = ?1, password_hash = ?2 "
        "where id = ?3 and password_hash = ''");
    update.bindText(1, saltHex);
    update.bindText(2, hashHex);
    update.bindInt(3, profileId);
    update.step();
    return database_.changes() == 1;
}

bool AuthService::deleteProfile(
    std::int64_t profileId,
    const std::string& password
) {
    if (profileId <= 0 || !validPassword(password)) {
        return false;
    }

    std::string username;

    {
        Statement query = database_.prepare(
            "select username from users where id = ?1"
        );

        query.bindInt(1, profileId);

        if (!query.step()) {
            return false;
        }

        username = query.columnText(0);
    }

    const auto verifiedId = authenticate(username, password);

    if (!verifiedId || *verifiedId != profileId) {
        return false;
    }

    Transaction transaction(database_);

    Statement removeItems = database_.prepare(
        "delete from items where user_id = ?1"
    );

    removeItems.bindInt(1, profileId);
    removeItems.step();

    Statement removeProfile = database_.prepare(
        "delete from users where id = ?1"
    );

    removeProfile.bindInt(1, profileId);
    removeProfile.step();

    if (database_.changes() != 1) {
        return false;
    }

    transaction.commit();

    return true;
}

bool AuthService::validPassword(const std::string& password) {
    return password.size() >= 8 && password.size() <= 1024;
}

} // namespace notebar
