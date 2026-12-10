#include <QtTest>

#include "storage/Crypto.h"

using namespace notebar;

class TestCrypto : public QObject {
    Q_OBJECT

private slots:
    void sha256KnownVectors();
    void hmacSha256Rfc4231Case2();
    void pbkdf2HmacSha256Rfc6070Vector();
    void randomBytesHaveRequestedSizeAndDiffer();
    void constantTimeEqualComparesContent();
    void dpapiRoundTrip();
    void aes256GcmNistEmptyMessageVector();
};

void TestCrypto::sha256KnownVectors() {
    QCOMPARE(QString::fromStdString(crypto::toHex(crypto::sha256("abc"))),
             QStringLiteral("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    QCOMPARE(QString::fromStdString(crypto::toHex(crypto::sha256(""))),
             QStringLiteral("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    // Повідомлення довжиною 56 байт: padding займає другий блок.
    QCOMPARE(QString::fromStdString(crypto::toHex(crypto::sha256(
                 "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"))),
             QStringLiteral("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
}

void TestCrypto::pbkdf2HmacSha256Rfc6070Vector() {
    const crypto::Bytes result = crypto::pbkdf2HmacSha256("password", {'s', 'a', 'l', 't'}, 1);
    QCOMPARE(QString::fromStdString(crypto::toHex(result)),
             QStringLiteral("120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b"));
}

void TestCrypto::hmacSha256Rfc4231Case2() {
    const crypto::Bytes key{'J', 'e', 'f', 'e'};
    const crypto::Bytes mac = crypto::hmacSha256(key, "what do ya want for nothing?");
    QCOMPARE(QString::fromStdString(crypto::toHex(mac)),
             QStringLiteral("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"));
}

void TestCrypto::randomBytesHaveRequestedSizeAndDiffer() {
    const crypto::Bytes first = crypto::randomBytes(32);
    const crypto::Bytes second = crypto::randomBytes(32);
    QVERIFY(first.size() == 32);
    QVERIFY(second.size() == 32);
    QVERIFY(first != second);
}

void TestCrypto::constantTimeEqualComparesContent() {
    QVERIFY(crypto::constantTimeEqual({1, 2, 3}, {1, 2, 3}));
    QVERIFY(!crypto::constantTimeEqual({1, 2, 3}, {1, 2, 4}));
    QVERIFY(!crypto::constantTimeEqual({1, 2, 3}, {1, 2}));
}

void TestCrypto::dpapiRoundTrip() {
    const crypto::Bytes plain = crypto::randomBytes(32);
    const crypto::Bytes blob = crypto::dpapiProtect(plain);
#ifdef _WIN32
    QVERIFY(blob != plain);
#endif
    QVERIFY(crypto::dpapiUnprotect(blob) == plain);
}

void TestCrypto::aes256GcmNistEmptyMessageVector() {
#ifdef _WIN32
    const crypto::Bytes key(32, 0);
    const crypto::Bytes nonce(12, 0);
    const auto encrypted = crypto::aes256GcmEncrypt(key, nonce, {}, {});
    QCOMPARE(QString::fromStdString(crypto::toHex(
                 crypto::Bytes(encrypted.tag.begin(), encrypted.tag.end()))),
             QStringLiteral("530f8afbc74536b9a963b4f1c4cb738b"));
    QVERIFY(crypto::aes256GcmDecrypt(key, nonce, encrypted.ciphertext, {}, encrypted.tag).empty());
#endif
}

QTEST_APPLESS_MAIN(TestCrypto)
#include "test_crypto.moc"
