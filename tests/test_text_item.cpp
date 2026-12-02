#include <QtTest>

#include "services/TextItem.h"
#include "storage/Crypto.h"

using namespace notebar;

class TestTextItem : public QObject {
    Q_OBJECT

private slots:
    void blankTextIsRecognised();
    void blankTextProducesNoItem();
    void plainTextIsKeptAsIs();
    void urlIsTrimmedAndClassified();
};

void TestTextItem::blankTextIsRecognised() {
    QVERIFY(isBlankText(""));
    QVERIFY(isBlankText(" \t\r\n\v\f"));
    QVERIFY(!isBlankText(" a "));
}

void TestTextItem::blankTextProducesNoItem() {
    QVERIFY(!makeTextItem("").has_value());
    QVERIFY(!makeTextItem("  \n\t ").has_value());
}

void TestTextItem::plainTextIsKeptAsIs() {
    const std::string text = "  line one\nline two  ";
    const std::optional<ClipItem> item = makeTextItem(text);

    QVERIFY(item.has_value());
    QVERIFY(item->kind == ItemKind::Text);
    QCOMPARE(QString::fromStdString(item->content), QString::fromStdString(text));
    QCOMPARE(QString::fromStdString(item->hash),
             QString::fromStdString(crypto::toHex(crypto::sha256(text))));
    QVERIFY(item->id == 0);
    QVERIFY(item->createdAt == 0);
    QVERIFY(!item->pinned);
    QVERIFY(!item->expiresAt.has_value());
}

void TestTextItem::urlIsTrimmedAndClassified() {
    const std::optional<ClipItem> item = makeTextItem("  https://example.com/a \n");

    QVERIFY(item.has_value());
    QVERIFY(item->kind == ItemKind::Url);
    QCOMPARE(QString::fromStdString(item->content), QStringLiteral("https://example.com/a"));
    QCOMPARE(QString::fromStdString(item->hash),
             QString::fromStdString(crypto::toHex(crypto::sha256("https://example.com/a"))));
}

QTEST_APPLESS_MAIN(TestTextItem)
#include "test_text_item.moc"