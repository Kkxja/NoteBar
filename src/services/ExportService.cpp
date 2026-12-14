#include "services/ExportService.h"
#include "models/NoteTitle.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QString>

#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace notebar {
namespace {

constexpr std::array<std::uint8_t, 4> kMagic{
    'N', 'B', 'E', 'X'
};

constexpr std::uint8_t kVersion = 1;
constexpr std::size_t kSaltBytes = 16;
constexpr std::size_t kNonceBytes = 12;

constexpr std::size_t kHeaderBytes =
    4 + 1 + kSaltBytes + kNonceBytes + 8;

constexpr std::size_t kTagBytes = 16;
constexpr std::size_t kMaxFileBytes = 100 * 1024 * 1024;
constexpr std::uint32_t kKdfIterations = 210000;
constexpr std::size_t kMaxItems = 100000;

QJsonObject encodeItem(
    const ClipItem& item,
    ImageStore& images
) {
    QJsonObject object;

    object.insert(
        QStringLiteral("kind"),
        toInt(item.kind)
    );

    object.insert(
        QStringLiteral("content"),
        QString::fromUtf8(
            item.content.data(),
            static_cast<qsizetype>(item.content.size())
        )
    );

    object.insert(
        QStringLiteral("title"),
        QString::fromUtf8(
            item.title.data(),
            static_cast<qsizetype>(item.title.size())
        )
    );

    object.insert(
        QStringLiteral("createdAt"),
        static_cast<qint64>(item.createdAt)
    );

    object.insert(
        QStringLiteral("pinned"),
        item.pinned
    );

    object.insert(
        QStringLiteral("expiresAt"),
        item.expiresAt.has_value()
            ? QJsonValue(
                static_cast<qint64>(*item.expiresAt)
            )
            : QJsonValue(QJsonValue::Null)
    );

    object.insert(
        QStringLiteral("folder"),
        QString::fromUtf8(
            item.folder.data(),
            static_cast<qsizetype>(item.folder.size())
        )
    );

    if (item.kind == ItemKind::Image) {
        const auto data =
            images.load(item.imagePath);

        if (
            !data ||
            !images.verify(item.imagePath)
        ) {
            throw std::runtime_error(
                "an image is missing or failed integrity verification"
            );
        }

        object.insert(
            QStringLiteral("image"),
            QString::fromLatin1(
                QByteArray(
                    reinterpret_cast<const char*>(
                        data->data()
                    ),
                    static_cast<qsizetype>(
                        data->size()
                    )
                ).toBase64()
            )
        );
    }

    return object;
}

std::uint64_t readU64(
    const crypto::Bytes& bytes,
    std::size_t offset
) {
    std::uint64_t value = 0;

    for (unsigned i = 0; i < 8; ++i) {
        value |=
            std::uint64_t(bytes[offset + i])
            << (i * 8);
    }

    return value;
}

void appendU64(
    crypto::Bytes& bytes,
    std::uint64_t value
) {
    for (unsigned i = 0; i < 8; ++i) {
        bytes.push_back(
            static_cast<std::uint8_t>(
                value >> (i * 8)
            )
        );
    }
}

crypto::Bytes readFile(
    const std::filesystem::path& file
) {
    std::ifstream in(
        file,
        std::ios::binary | std::ios::ate
    );

    if (!in) {
        throw std::runtime_error(
            "cannot open encrypted export"
        );
    }

    const auto end = in.tellg();

    if (
        end < 0 ||
        static_cast<std::uint64_t>(end) > kMaxFileBytes
    ) {
        throw std::runtime_error(
            "encrypted export exceeds the size limit"
        );
    }

    crypto::Bytes bytes(
        static_cast<std::size_t>(end)
    );

    in.seekg(0);

    if (!bytes.empty()) {
        in.read(
            reinterpret_cast<char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size())
        );
    }

    if (!in) {
        throw std::runtime_error(
            "cannot read encrypted export"
        );
    }

    return bytes;
}

crypto::Bytes decryptFile(
    const crypto::Bytes& file,
    std::string_view password
) {
    if (password.size() < 8) {
        throw std::invalid_argument(
            "export password must contain at least 8 characters"
        );
    }

    if (
        file.size() < kHeaderBytes + kTagBytes ||
        !std::equal(
            kMagic.begin(),
            kMagic.end(),
            file.begin()
        ) ||
        file[4] != kVersion
    ) {
        throw std::runtime_error(
            "unsupported or invalid encrypted export"
        );
    }

    const std::uint64_t length =
        readU64(file, kHeaderBytes - 8);

    if (
        length > kMaxFileBytes ||
        length != file.size() - kHeaderBytes - kTagBytes
    ) {
        throw std::runtime_error(
            "invalid encrypted export length"
        );
    }

    const crypto::Bytes salt(
        file.begin() + 5,
        file.begin() + 5 + kSaltBytes
    );

    const crypto::Bytes nonce(
        file.begin() + 5 + kSaltBytes,
        file.begin() + kHeaderBytes - 8
    );

    const crypto::Bytes key =
        crypto::pbkdf2HmacSha256(
            password,
            salt,
            kKdfIterations
        );

    const crypto::Bytes aad(
        file.begin(),
        file.begin() + kHeaderBytes
    );

    const crypto::Bytes ciphertext(
        file.begin() + kHeaderBytes,
        file.end() - kTagBytes
    );

    std::array<std::uint8_t, kTagBytes> tag{};

    std::copy(
        file.end() - kTagBytes,
        file.end(),
        tag.begin()
    );

    return crypto::aes256GcmDecrypt(
        key,
        nonce,
        ciphertext,
        aad,
        tag
    );
}

ClipItem decodeItem(
    const QJsonValue& value,
    ImageStore& images,
    std::vector<std::string>& savedFiles
) {
    if (!value.isObject()) {
        throw std::runtime_error(
            "invalid item in encrypted export"
        );
    }

    const QJsonObject object =
        value.toObject();

    const auto kind = itemKindFromInt(
        object.value(
            QStringLiteral("kind")
        ).toInt(-1)
    );

    if (!kind) {
        throw std::runtime_error(
            "invalid item kind in encrypted export"
        );
    }

    ClipItem item;

    item.kind = *kind;

    item.content = object.value(
        QStringLiteral("content")
    ).toString().toUtf8().toStdString();

    const QJsonValue titleValue =
        object.value(QStringLiteral("title"));

    if (
        !titleValue.isUndefined() &&
        !titleValue.isString()
    ) {
        throw std::runtime_error(
            "invalid title in encrypted export"
        );
    }

    const QString title =
        normalizeTitle(titleValue.toString());

    if (!isValidTitle(title)) {
        throw std::runtime_error(
            "invalid title in encrypted export"
        );
    }

    item.title =
        title.toUtf8().toStdString();

    item.createdAt = object.value(
        QStringLiteral("createdAt")
    ).toInteger(-1);

    item.pinned = object.value(
        QStringLiteral("pinned")
    ).toBool(false);

    item.folder = object.value(
        QStringLiteral("folder")
    ).toString().toUtf8().toStdString();

    const QJsonValue expiry =
        object.value(
            QStringLiteral("expiresAt")
        );

    if (
        !expiry.isNull() &&
        !expiry.isUndefined()
    ) {
        item.expiresAt =
            expiry.toInteger(-1);
    }

    if (*kind == ItemKind::Image) {
        const QByteArray encoded =
            object.value(
                QStringLiteral("image")
            ).toString().toLatin1();

        const QByteArray png =
            QByteArray::fromBase64(
                encoded,
                QByteArray::AbortOnBase64DecodingErrors
            );

        if (
            encoded.isEmpty() ||
            png.isEmpty() ||
            png.toBase64() != encoded
        ) {
            throw std::runtime_error(
                "invalid image data in encrypted export"
            );
        }

        const crypto::Bytes bytes(
            png.begin(),
            png.end()
        );

        const StoredImage stored =
            images.save(bytes);

        item.imagePath = stored.fileName;
        item.hash = stored.hash;

        if (!stored.alreadyExisted) {
            savedFiles.push_back(
                stored.fileName
            );
        }

    } else {
        item.hash = crypto::toHex(
            crypto::sha256(item.content)
        );
    }

    validateForStorage(item);

    return item;
}

} // namespace

void ExportService::exportEncrypted(
    const std::filesystem::path& file,
    std::string_view password
) const {
    if (password.size() < 8) {
        throw std::invalid_argument(
            "export password must contain at least 8 characters"
        );
    }

    ItemQuery query;

    const std::vector<ClipItem> items =
        repository_.list(query);

    if (items.size() > kMaxItems) {
        throw std::runtime_error(
            "too many items to export"
        );
    }

    QJsonArray array;

    for (const ClipItem& item : items) {
        array.append(
            encodeItem(item, images_)
        );
    }

    const QByteArray payload =
        QJsonDocument(array).toJson(
            QJsonDocument::Compact
        );

    if (
        static_cast<std::size_t>(payload.size()) >
        kMaxFileBytes - kHeaderBytes - kTagBytes
    ) {
        throw std::runtime_error(
            "export exceeds the size limit"
        );
    }

    const crypto::Bytes salt =
        crypto::randomBytes(kSaltBytes);

    const crypto::Bytes nonce =
        crypto::randomBytes(kNonceBytes);

    crypto::Bytes header(
        kMagic.begin(),
        kMagic.end()
    );

    header.push_back(kVersion);

    header.insert(
        header.end(),
        salt.begin(),
        salt.end()
    );

    header.insert(
        header.end(),
        nonce.begin(),
        nonce.end()
    );

    appendU64(
        header,
        static_cast<std::uint64_t>(
            payload.size()
        )
    );

    const crypto::Bytes key =
        crypto::pbkdf2HmacSha256(
            password,
            salt,
            kKdfIterations
        );

    const crypto::Bytes plain(
        payload.begin(),
        payload.end()
    );

    const auto encrypted =
        crypto::aes256GcmEncrypt(
            key,
            nonce,
            plain,
            header
        );

    crypto::Bytes output =
        std::move(header);

    output.insert(
        output.end(),
        encrypted.ciphertext.begin(),
        encrypted.ciphertext.end()
    );

    output.insert(
        output.end(),
        encrypted.tag.begin(),
        encrypted.tag.end()
    );

    QSaveFile out(
        QString::fromStdWString(
            file.wstring()
        )
    );

    if (
        !out.open(QIODevice::WriteOnly) ||
        out.write(
            reinterpret_cast<const char*>(
                output.data()
            ),
            static_cast<qint64>(
                output.size()
            )
        ) != static_cast<qint64>(output.size()) ||
        !out.commit()
    ) {
        out.cancelWriting();

        throw std::runtime_error(
            "cannot write encrypted export"
        );
    }
}

std::size_t ExportService::importEncrypted(
    const std::filesystem::path& file,
    std::string_view password
) {
    const crypto::Bytes plain =
        decryptFile(
            readFile(file),
            password
        );

    QJsonParseError parseError{};

    const QJsonDocument document =
        QJsonDocument::fromJson(
            QByteArray(
                reinterpret_cast<const char*>(
                    plain.data()
                ),
                static_cast<qsizetype>(
                    plain.size()
                )
            ),
            &parseError
        );

    if (
        parseError.error != QJsonParseError::NoError ||
        !document.isArray() ||
        document.array().size() >
            static_cast<qsizetype>(kMaxItems)
    ) {
        throw std::runtime_error(
            "invalid encrypted export payload"
        );
    }

    std::vector<std::string> savedFiles;

    std::vector<ClipItem> items;

    items.reserve(
        static_cast<std::size_t>(
            document.array().size()
        )
    );

    try {
        for (
            const QJsonValue& value :
            document.array()
        ) {
            items.push_back(
                decodeItem(
                    value,
                    images_,
                    savedFiles
                )
            );
        }

    } catch (...) {
        for (const auto& name : savedFiles) {
            try {
                images_.remove(name);
            } catch (...) {}
        }

        throw;
    }

    std::vector<std::int64_t> added;

    try {
        for (const ClipItem& item : items) {
            if (
                repository_.findByHash(item.hash)
            ) {
                continue;
            }

            ClipItem insert = item;

            added.push_back(
                repository_.add(insert)
            );
        }

    } catch (...) {
        for (const auto id : added) {
            try {
                repository_.remove(id);
            } catch (...) {}
        }

        for (const auto& name : savedFiles) {
            try {
                if (
                    repository_.countByImagePath(name) == 0
                ) {
                    images_.remove(name);
                }
            } catch (...) {}
        }

        throw;
    }

    return added.size();
}

}