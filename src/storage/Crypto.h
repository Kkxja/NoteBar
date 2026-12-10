#pragma once

#include <cstddef>
#include <cstdint>
#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace notebar::crypto {

using Bytes = std::vector<std::uint8_t>;

Bytes randomBytes(std::size_t count);
Bytes sha256(std::string_view data);
Bytes hmacSha256(const Bytes& key, std::string_view message);
Bytes pbkdf2HmacSha256(std::string_view password, const Bytes& salt, std::uint32_t iterations);

std::string toHex(const Bytes& bytes);
bool constantTimeEqual(const Bytes& a, const Bytes& b) noexcept;

struct AesGcmResult {
    Bytes ciphertext;
    std::array<std::uint8_t, 16> tag{};
};

AesGcmResult aes256GcmEncrypt(const Bytes& key, const Bytes& nonce, const Bytes& plaintext,
                              const Bytes& associatedData);
Bytes aes256GcmDecrypt(const Bytes& key, const Bytes& nonce, const Bytes& ciphertext,
                       const Bytes& associatedData, const std::array<std::uint8_t, 16>& tag);

// Windows: DPAPI (CryptProtectData), ключ прив'язаний до облікового запису.
// Інші системи (лише розробка): дані повертаються без змін.
Bytes dpapiProtect(const Bytes& plain);
Bytes dpapiUnprotect(const Bytes& blob);

} // namespace notebar::crypto
