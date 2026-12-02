#include <QtTest>

#include "services/UrlDetector.h"

using namespace notebar;

class TestUrlDetector : public QObject {
    Q_OBJECT

private slots:
    void acceptsCommonUrls_data();
    void acceptsCommonUrls();
    void rejectsNonUrls_data();
    void rejectsNonUrls();
};

void TestUrlDetector::acceptsCommonUrls_data() {
    QTest::addColumn<QString>("text");

    QTest::newRow("https") << QStringLiteral("https://example.com");
    QTest::newRow("http with path") << QStringLiteral("http://example.com/a/b.html");
    QTest::newRow("upper case") << QStringLiteral("HTTP://EXAMPLE.COM/Path?x=1#frag");
    QTest::newRow("surrounding whitespace") << QStringLiteral("  https://example.com/\n");
    QTest::newRow("localhost with port") << QStringLiteral("http://localhost:3000");
    QTest::newRow("ipv4 with port") << QStringLiteral("http://127.0.0.1:8080/a");
    QTest::newRow("ipv6") << QStringLiteral("http://[::1]:8080/");
    QTest::newRow("userinfo") << QStringLiteral("https://user:pass@host.example/path");
    QTest::newRow("ftp") << QStringLiteral("ftp://files.example.org/pub");
    QTest::newRow("query only") << QStringLiteral("https://example.com?x=1");
    QTest::newRow("www without scheme") << QStringLiteral("www.example.com");
    QTest::newRow("www with path") << QStringLiteral("www.example.com/page?q=1");
    QTest::newRow("non-ascii path") << QStringLiteral("https://uk.wikipedia.org/wiki/Київ");
}

void TestUrlDetector::acceptsCommonUrls() {
    QFETCH(QString, text);
    QVERIFY(UrlDetector::isUrl(text.toStdString()));
}

void TestUrlDetector::rejectsNonUrls_data() {
    QTest::addColumn<QString>("text");

    QTest::newRow("empty") << QString();
    QTest::newRow("blank") << QStringLiteral("   \n");
    QTest::newRow("plain text") << QStringLiteral("hello world");
    QTest::newRow("domain without scheme") << QStringLiteral("example.com");
    QTest::newRow("scheme only") << QStringLiteral("https://");
    QTest::newRow("space in host") << QStringLiteral("https://exa mple.com");
    QTest::newRow("url inside sentence") << QStringLiteral("see https://example.com");
    QTest::newRow("trailing words") << QStringLiteral("http://example.com and more");
    QTest::newRow("two lines") << QStringLiteral("https://a.example\nhttps://b.example");
    QTest::newRow("mailto") << QStringLiteral("mailto:a@b.c");
    QTest::newRow("file scheme") << QStringLiteral("file:///C:/Windows");
    QTest::newRow("javascript") << QStringLiteral("javascript:alert(1)");
    QTest::newRow("unknown scheme") << QStringLiteral("hello://example.com");
    QTest::newRow("label starts with hyphen") << QStringLiteral("http://-bad.com");
    QTest::newRow("label ends with hyphen") << QStringLiteral("http://bad-.com");
    QTest::newRow("empty label") << QStringLiteral("http://a..b");
    QTest::newRow("trailing dot in host") << QStringLiteral("http://example.com.");
    QTest::newRow("port too large") << QStringLiteral("http://host:99999");
    QTest::newRow("empty port") << QStringLiteral("http://host:");
    QTest::newRow("www only") << QStringLiteral("www");
    QTest::newRow("www dot only") << QStringLiteral("www.");
    QTest::newRow("too long") << (QStringLiteral("https://example.com/") + QString(3000, QLatin1Char('a')));
}

void TestUrlDetector::rejectsNonUrls() {
    QFETCH(QString, text);
    QVERIFY(!UrlDetector::isUrl(text.toStdString()));
}

QTEST_APPLESS_MAIN(TestUrlDetector)
#include "test_url_detector.moc"