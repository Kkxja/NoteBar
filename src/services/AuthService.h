#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "storage/Database.h"

namespace notebar {

struct UserProfile {
    std::int64_t id = 0;
    std::string username;
    bool passwordSetupRequired = false;
};

class AuthService {
public:
    explicit AuthService(Database& database, std::uint32_t iterations = 210000)
        : database_(database), iterations_(iterations) {}

    std::vector<UserProfile> profiles() const;
    std::optional<std::int64_t> authenticate(const std::string& username,
                                             const std::string& password) const;
    std::optional<std::int64_t> createProfile(const std::string& username,
                                              const std::string& password);
    bool setInitialPassword(std::int64_t profileId, const std::string& password);

    bool deleteProfile(std::int64_t profileId, const std::string& password);

private:
    static bool validPassword(const std::string& password);
    Database& database_;
    std::uint32_t iterations_;
};

} // namespace notebar
