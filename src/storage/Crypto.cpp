#include "storage/Crypto.h"

#include <array>
#include <limits>
#include <memory>
#include <random>
#include <stdexcept>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <dpapi.h>
#endif

namespace notebar::crypto {

namespace {

constexpr std::array<std::uint32_t, 64> kRoundConstants = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4,
    0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe,
    0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f,
    0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
    0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc,
    0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
    0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116,
    0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
    0xc67178f2};

constexpr std::uint32_t rotr(std::uint32_t x, unsigned n) noexcept {
    return (x >> n) | (x << (32U - n));
}

void compress(std::array<std::uint32_t, 8>& state, const std::uint8_t* block) {
    std::array<std::uint32_t, 64> w{};
    for (std::size_t i = 0; i < 16; ++i) {
        w[i] = (static_cast<std::uint32_t>(block[4 * i]) << 24) |
               (static_cast<std::uint32_t>(block[4 * i + 1]) << 16) |
               (static_cast<std::uint32_t>(block[4 * i + 2]) << 8) |
               static_cast<std::uint32_t>(block[4 * i + 3]);
    }
    for (std::size_t i = 16; i < 64; ++i) {
        const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    std::uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    std::uint32_t e = state[4], f = state[5], g = state[6], h = state[7];
    for (std::size_t i = 0; i < 64; ++i) {
        const std::uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
        const std::uint32_t ch = (e & f) ^ (~e & g);
        const std::uint32_t t1 = h + s1 + ch + kRoundConstants[i] + w[i];
        const std::uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
        const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        const std::uint32_t t2 = s0 + maj;
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}

Bytes sha256Raw(const std::uint8_t* data, std::size_t size) {
    std::array<std::uint32_t, 8> state = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                          0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};

    Bytes message(data, data + size);
    message.push_back(0x80);
    while (message.size() % 64 != 56) {
        message.push_back(0);
    }
    const std::uint64_t bitLength = static_cast<std::uint64_t>(size) * 8U;
    for (int shift = 56; shift >= 0; shift -= 8) {
        message.push_back(static_cast<std::uint8_t>(bitLength >> shift));
    }

    for (std::size_t offset = 0; offset < message.size(); offset += 64) {
        compress(state, message.data() + offset);
    }

    Bytes digest;
    digest.reserve(32);
    for (const std::uint32_t word : state) {
        for (int shift = 24; shift >= 0; shift -= 8) {
            digest.push_back(static_cast<std::uint8_t>(word >> shift));
        }
    }
    return digest;
}

} // namespace

Bytes randomBytes(std::size_t count) {
    std::random_device device;
    Bytes out;
    out.reserve(count);
    while (out.size() < count) {
        std::uint32_t value = device();
        for (int i = 0; i < 4 && out.size() < count; ++i) {
            out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
            value >>= 8;
        }
    }
    return out;
}

Bytes sha256(std::string_view data) {
    return sha256Raw(reinterpret_cast<const std::uint8_t*>(data.data()), data.size());
}

Bytes hmacSha256(const Bytes& key, std::string_view message) {
    constexpr std::size_t kBlockSize = 64;

    Bytes normalizedKey = key;
    if (normalizedKey.size() > kBlockSize) {
        normalizedKey = sha256Raw(normalizedKey.data(), normalizedKey.size());
    }
    normalizedKey.resize(kBlockSize, 0);

    Bytes inner(kBlockSize);
    Bytes outer(kBlockSize);
    for (std::size_t i = 0; i < kBlockSize; ++i) {
        inner[i] = static_cast<std::uint8_t>(normalizedKey[i] ^ 0x36U);
        outer[i] = static_cast<std::uint8_t>(normalizedKey[i] ^ 0x5CU);
    }
    inner.insert(inner.end(), message.begin(), message.end());

    const Bytes innerHash = sha256Raw(inner.data(), inner.size());
    outer.insert(outer.end(), innerHash.begin(), innerHash.end());
    return sha256Raw(outer.data(), outer.size());
}

Bytes pbkdf2HmacSha256(std::string_view password, const Bytes& salt, std::uint32_t iterations) {
    if (iterations == 0) {
        throw std::invalid_argument("PBKDF2 iterations must be positive");
    }
#ifdef _WIN32
    if (password.size() > std::numeric_limits<ULONG>::max() ||
        salt.size() > std::numeric_limits<ULONG>::max()) {
        throw std::invalid_argument("PBKDF2 input is too large");
    }
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    NTSTATUS status = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr,
                                                   BCRYPT_ALG_HANDLE_HMAC_FLAG);
    if (!BCRYPT_SUCCESS(status)) {
        throw std::runtime_error("cannot open SHA-256 provider for PBKDF2");
    }
    Bytes derived(32);
    status = BCryptDeriveKeyPBKDF2(
        algorithm, reinterpret_cast<PUCHAR>(const_cast<char*>(password.data())),
        static_cast<ULONG>(password.size()), const_cast<PUCHAR>(salt.data()),
        static_cast<ULONG>(salt.size()), iterations, derived.data(),
        static_cast<ULONG>(derived.size()), 0);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (!BCRYPT_SUCCESS(status)) {
        throw std::runtime_error("PBKDF2 key derivation failed");
    }
    return derived;
#else
    const Bytes key(password.begin(), password.end());
    std::string firstBlock(salt.begin(), salt.end());
    firstBlock.append("\0\0\0\1", 4);

    Bytes u = hmacSha256(key, firstBlock);
    Bytes result = u;
    for (std::uint32_t iteration = 1; iteration < iterations; ++iteration) {
        const std::string previous(u.begin(), u.end());
        u = hmacSha256(key, previous);
        for (std::size_t i = 0; i < result.size(); ++i) {
            result[i] ^= u[i];
        }
    }
    return result;
#endif
}

std::string toHex(const Bytes& bytes) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (const std::uint8_t byte : bytes) {
        out.push_back(kDigits[byte >> 4]);
        out.push_back(kDigits[byte & 0x0F]);
    }
    return out;
}

bool constantTimeEqual(const Bytes& a, const Bytes& b) noexcept {
    if (a.size() != b.size()) {
        return false;
    }
    std::uint8_t difference = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        difference = static_cast<std::uint8_t>(difference | (a[i] ^ b[i]));
    }
    return difference == 0;
}

namespace {

#ifdef _WIN32
struct BCryptHandles {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_KEY_HANDLE key = nullptr;
    std::vector<UCHAR> object;
    ~BCryptHandles() {
        if (key != nullptr) BCryptDestroyKey(key);
        if (algorithm != nullptr) BCryptCloseAlgorithmProvider(algorithm, 0);
    }
};

void makeAesGcmKey(const Bytes& key, BCryptHandles& handles) {
    if (key.size() != 32) {
        throw std::invalid_argument("AES-256 key must contain 32 bytes");
    }
    NTSTATUS status = BCryptOpenAlgorithmProvider(&handles.algorithm, BCRYPT_AES_ALGORITHM,
                                                   nullptr, 0);
    if (!BCRYPT_SUCCESS(status)) {
        throw std::runtime_error("cannot open AES provider");
    }
    status = BCryptSetProperty(handles.algorithm, BCRYPT_CHAINING_MODE,
                               reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)),
                               sizeof(BCRYPT_CHAIN_MODE_GCM), 0);
    if (!BCRYPT_SUCCESS(status)) {
        throw std::runtime_error("cannot enable AES-GCM mode");
    }
    ULONG objectSize = 0;
    ULONG resultSize = 0;
    status = BCryptGetProperty(handles.algorithm, BCRYPT_OBJECT_LENGTH,
                               reinterpret_cast<PUCHAR>(&objectSize), sizeof(objectSize),
                               &resultSize, 0);
    if (!BCRYPT_SUCCESS(status) || objectSize == 0) {
        throw std::runtime_error("cannot query AES key object size");
    }
    handles.object.resize(objectSize);
    status = BCryptGenerateSymmetricKey(handles.algorithm, &handles.key, handles.object.data(),
                                        objectSize, const_cast<PUCHAR>(key.data()),
                                        static_cast<ULONG>(key.size()), 0);
    if (!BCRYPT_SUCCESS(status)) {
        throw std::runtime_error("cannot create AES key");
    }
}
#endif

} // namespace

AesGcmResult aes256GcmEncrypt(const Bytes& key, const Bytes& nonce, const Bytes& plaintext,
                              const Bytes& associatedData) {
#ifdef _WIN32
    if (nonce.size() != 12 || plaintext.size() > std::numeric_limits<ULONG>::max() ||
        associatedData.size() > std::numeric_limits<ULONG>::max()) {
        throw std::invalid_argument("invalid AES-GCM input size");
    }
    BCryptHandles handles;
    makeAesGcmKey(key, handles);
    AesGcmResult result;
    result.ciphertext.resize(plaintext.size());
    UCHAR emptyBuffer = 0;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce = const_cast<PUCHAR>(nonce.data());
    info.cbNonce = static_cast<ULONG>(nonce.size());
    info.pbAuthData = const_cast<PUCHAR>(associatedData.data());
    info.cbAuthData = static_cast<ULONG>(associatedData.size());
    info.pbTag = result.tag.data();
    info.cbTag = static_cast<ULONG>(result.tag.size());
    ULONG written = 0;
    const NTSTATUS status = BCryptEncrypt(
        handles.key, const_cast<PUCHAR>(plaintext.data()), static_cast<ULONG>(plaintext.size()),
        &info, nullptr, 0, result.ciphertext.empty() ? &emptyBuffer : result.ciphertext.data(),
        static_cast<ULONG>(result.ciphertext.size()),
        &written, 0);
    if (!BCRYPT_SUCCESS(status) || written != result.ciphertext.size()) {
        throw std::runtime_error("AES-GCM encryption failed");
    }
    return result;
#else
    (void)key; (void)nonce; (void)plaintext; (void)associatedData;
    throw std::runtime_error("AES-GCM is available only on Windows builds");
#endif
}

Bytes aes256GcmDecrypt(const Bytes& key, const Bytes& nonce, const Bytes& ciphertext,
                       const Bytes& associatedData, const std::array<std::uint8_t, 16>& tag) {
#ifdef _WIN32
    if (nonce.size() != 12 || ciphertext.size() > std::numeric_limits<ULONG>::max() ||
        associatedData.size() > std::numeric_limits<ULONG>::max()) {
        throw std::invalid_argument("invalid AES-GCM input size");
    }
    BCryptHandles handles;
    makeAesGcmKey(key, handles);
    Bytes plaintext(ciphertext.size());
    UCHAR emptyBuffer = 0;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce = const_cast<PUCHAR>(nonce.data());
    info.cbNonce = static_cast<ULONG>(nonce.size());
    info.pbAuthData = const_cast<PUCHAR>(associatedData.data());
    info.cbAuthData = static_cast<ULONG>(associatedData.size());
    info.pbTag = const_cast<PUCHAR>(tag.data());
    info.cbTag = static_cast<ULONG>(tag.size());
    ULONG written = 0;
    const NTSTATUS status = BCryptDecrypt(
        handles.key, const_cast<PUCHAR>(ciphertext.data()), static_cast<ULONG>(ciphertext.size()),
        &info, nullptr, 0, plaintext.empty() ? &emptyBuffer : plaintext.data(),
        static_cast<ULONG>(plaintext.size()), &written, 0);
    if (!BCRYPT_SUCCESS(status) || written != plaintext.size()) {
        throw std::runtime_error("encrypted file authentication failed");
    }
    return plaintext;
#else
    (void)key; (void)nonce; (void)ciphertext; (void)associatedData; (void)tag;
    throw std::runtime_error("AES-GCM is available only on Windows builds");
#endif
}

#ifdef _WIN32

namespace {

// Додаткова "ентропія" не є секретом; вона лише прив'язує blob до цього застосунку.
const char kEntropyText[] = "NoteBar.integrity.v1";

DATA_BLOB entropyBlob() {
    DATA_BLOB blob{};
    blob.cbData = static_cast<DWORD>(sizeof(kEntropyText) - 1);
    blob.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(kEntropyText));
    return blob;
}

struct LocalFreeDeleter {
    void operator()(BYTE* pointer) const noexcept { LocalFree(pointer); }
};

} // namespace

Bytes dpapiProtect(const Bytes& plain) {
    DATA_BLOB input{};
    input.cbData = static_cast<DWORD>(plain.size());
    input.pbData = const_cast<BYTE*>(plain.data());
    DATA_BLOB entropy = entropyBlob();
    DATA_BLOB output{};

    if (!CryptProtectData(&input, L"NoteBar", &entropy, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        throw std::runtime_error("CryptProtectData failed, error " +
                                 std::to_string(GetLastError()));
    }
    const std::unique_ptr<BYTE, LocalFreeDeleter> owner(output.pbData);
    return Bytes(output.pbData, output.pbData + output.cbData);
}

Bytes dpapiUnprotect(const Bytes& blob) {
    DATA_BLOB input{};
    input.cbData = static_cast<DWORD>(blob.size());
    input.pbData = const_cast<BYTE*>(blob.data());
    DATA_BLOB entropy = entropyBlob();
    DATA_BLOB output{};

    if (!CryptUnprotectData(&input, nullptr, &entropy, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        throw std::runtime_error("CryptUnprotectData failed, error " +
                                 std::to_string(GetLastError()));
    }
    const std::unique_ptr<BYTE, LocalFreeDeleter> owner(output.pbData);
    return Bytes(output.pbData, output.pbData + output.cbData);
}

#else

// Лише для розробки (WSL/Linux): захисту ключа немає.
Bytes dpapiProtect(const Bytes& plain) {
    return plain;
}

Bytes dpapiUnprotect(const Bytes& blob) {
    return blob;
}

#endif

} // namespace notebar::crypto
