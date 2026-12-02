// Інтеграційний тест із реальним буфером обміну Windows. Він перезаписує вміст
// буфера, тому виконується лише з NOTEBAR_CLIPBOARD_TESTS=1.
#include <QtTest>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <QImage>

#include <cstring>
#include <string>
#include <vector>

#include "platform/win/ClipboardListener.h"

using namespace notebar;

namespace {

// Записує в буфер. owner == nullptr означає, що власника немає (не наш процес).
class ClipboardWriter {
public:
    explicit ClipboardWriter(HWND owner = nullptr) {
        for (int attempt = 0; attempt < 50 && !open_; ++attempt) {
            open_ = OpenClipboard(owner) != FALSE;
            if (!open_) {
                Sleep(20);
            }
        }
        if (open_) {
            EmptyClipboard();
        }
    }
    ~ClipboardWriter() {
        if (open_) {
            CloseClipboard();
        }
    }
    ClipboardWriter(const ClipboardWriter&) = delete;
    ClipboardWriter& operator=(const ClipboardWriter&) = delete;

    bool isOpen() const { return open_; }

    void put(UINT format, const void* data, std::size_t size) {
        HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size);
        void* target = GlobalLock(memory);
        std::memcpy(target, data, size);
        GlobalUnlock(memory);
        SetClipboardData(format, memory); // власність переходить системі
    }

    void putText(const QString& text) {
        const std::wstring wide = text.toStdWString();
        put(CF_UNICODETEXT, wide.c_str(), (wide.size() + 1) * sizeof(wchar_t));
    }

    void putDword(const wchar_t* formatName, DWORD value) {
        put(RegisterClipboardFormatW(formatName), &value, sizeof(value));
    }

private:
    bool open_ = false;
};

bool putTextOnClipboard(const QString& text) {
    ClipboardWriter writer;
    if (!writer.isOpen()) {
        return false;
    }
    writer.putText(text);
    return true;
}

} // namespace

class TestClipboardListener : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void readsUnicodeTextAsUtf8();
    void reportsOwnWritesWithoutReadingData();
    void excludedFormatsHideContent();
    void historyOptOutIsHonoured();
    void readsRegisteredPngAndTrimsPadding();
    void convertsDibToPng();
    void deliversChangesToHandler();
    void stopsDeliveringAfterStop();
};

void TestClipboardListener::initTestCase() {
    if (qEnvironmentVariableIsEmpty("NOTEBAR_CLIPBOARD_TESTS")) {
        QSKIP("Тест змінює буфер обміну. Задайте NOTEBAR_CLIPBOARD_TESTS=1, щоб запустити.");
    }
}

void TestClipboardListener::readsUnicodeTextAsUtf8() {
    QVERIFY(putTextOnClipboard(QStringLiteral("Привіт, світ")));

    const std::optional<ClipboardContent> content = ClipboardListener::snapshot();
    QVERIFY(content.has_value());
    QVERIFY(content->text.has_value());
    QCOMPARE(QString::fromStdString(*content->text), QStringLiteral("Привіт, світ"));
    QVERIFY(!content->ownedByThisProcess);
    QVERIFY(!content->excludedFromMonitoring);
}

void TestClipboardListener::reportsOwnWritesWithoutReadingData() {
    // Вікно нашого процесу як власник буфера, так виглядають записи самої програми.
    const HWND owner = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
                                       GetModuleHandleW(nullptr), nullptr);
    QVERIFY(owner != nullptr);
    {
        ClipboardWriter writer(owner);
        QVERIFY(writer.isOpen());
        writer.putText(QStringLiteral("written by ourselves"));
    }

    const std::optional<ClipboardContent> content = ClipboardListener::snapshot();
    DestroyWindow(owner);

    QVERIFY(content.has_value());
    QVERIFY(content->ownedByThisProcess);
    QVERIFY(!content->text.has_value());
    QVERIFY(!content->png.has_value());
}

void TestClipboardListener::excludedFormatsHideContent() {
    const char marker[] = "1";
    {
        ClipboardWriter writer;
        QVERIFY(writer.isOpen());
        writer.putText(QStringLiteral("password"));
        writer.put(RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing"), marker,
                   sizeof(marker));
    }
    std::optional<ClipboardContent> content = ClipboardListener::snapshot();
    QVERIFY(content.has_value());
    QVERIFY(content->excludedFromMonitoring);
    QVERIFY(!content->text.has_value());

    {
        ClipboardWriter writer;
        QVERIFY(writer.isOpen());
        writer.putText(QStringLiteral("password"));
        writer.put(RegisterClipboardFormatW(L"Clipboard Viewer Ignore"), marker, sizeof(marker));
    }
    content = ClipboardListener::snapshot();
    QVERIFY(content.has_value());
    QVERIFY(content->excludedFromMonitoring);
    QVERIFY(!content->text.has_value());
}

void TestClipboardListener::historyOptOutIsHonoured() {
    {
        ClipboardWriter writer;
        QVERIFY(writer.isOpen());
        writer.putText(QStringLiteral("not for history"));
        writer.putDword(L"CanIncludeInClipboardHistory", 0);
    }
    std::optional<ClipboardContent> content = ClipboardListener::snapshot();
    QVERIFY(content.has_value());
    QVERIFY(content->excludedFromMonitoring);
    QVERIFY(!content->text.has_value());

    {
        ClipboardWriter writer;
        QVERIFY(writer.isOpen());
        writer.putText(QStringLiteral("fine for history"));
        writer.putDword(L"CanIncludeInClipboardHistory", 1);
    }
    content = ClipboardListener::snapshot();
    QVERIFY(content.has_value());
    QVERIFY(!content->excludedFromMonitoring);
    QVERIFY(content->text.has_value());
}

void TestClipboardListener::readsRegisteredPngAndTrimsPadding() {
    // Сигнатура + порожній чанк IEND. Тіло не декодується, лише обрізається по IEND.
    const std::vector<std::uint8_t> png = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 0,
                                           'I',  'E', 'N', 'D', 0xAE, 0x42, 0x60, 0x82};
    std::vector<std::uint8_t> padded = png;
    padded.resize(png.size() + 24, 0); // додаткові нулі, як у GlobalSize

    {
        ClipboardWriter writer;
        QVERIFY(writer.isOpen());
        writer.put(RegisterClipboardFormatW(L"PNG"), padded.data(), padded.size());
    }
    const std::optional<ClipboardContent> content = ClipboardListener::snapshot();
    QVERIFY(content.has_value());
    QVERIFY(!content->text.has_value());
    QVERIFY(content->png.has_value());
    QVERIFY(*content->png == png);
}

void TestClipboardListener::convertsDibToPng() {
    BITMAPINFOHEADER header{};
    header.biSize = sizeof(header);
    header.biWidth = 2;
    header.biHeight = 2;
    header.biPlanes = 1;
    header.biBitCount = 24;
    header.biCompression = BI_RGB;

    // 2x2 пікселі по 3 байти, рядок вирівняно до 4 байтів: 2 рядки по 8 байтів.
    std::vector<std::uint8_t> dib(sizeof(header) + 16, 0x80);
    std::memcpy(dib.data(), &header, sizeof(header));

    {
        ClipboardWriter writer;
        QVERIFY(writer.isOpen());
        writer.put(CF_DIB, dib.data(), dib.size());
    }
    const std::optional<ClipboardContent> content = ClipboardListener::snapshot();
    QVERIFY(content.has_value());
    QVERIFY(!content->text.has_value());
    QVERIFY(content->png.has_value());

    const QByteArray bytes(reinterpret_cast<const char*>(content->png->data()),
                           static_cast<qsizetype>(content->png->size()));
    const QImage image = QImage::fromData(bytes, "PNG");
    QVERIFY(!image.isNull());
    QCOMPARE(image.width(), 2);
    QCOMPARE(image.height(), 2);
}

void TestClipboardListener::deliversChangesToHandler() {
    ClipboardListener listener;
    std::vector<ClipboardContent> received;
    listener.setHandler([&received](const ClipboardContent& content) { received.push_back(content); });

    QVERIFY(listener.start());
    QVERIFY(listener.isRunning());

    QVERIFY(putTextOnClipboard(QStringLiteral("first")));
    QTRY_VERIFY_WITH_TIMEOUT(received.size() == 1, 3000);
    QVERIFY(received[0].text.has_value());
    QCOMPARE(QString::fromStdString(*received[0].text), QStringLiteral("first"));

    QVERIFY(putTextOnClipboard(QStringLiteral("second")));
    QTRY_VERIFY_WITH_TIMEOUT(received.size() == 2, 3000);
    QCOMPARE(QString::fromStdString(*received[1].text), QStringLiteral("second"));

    listener.stop();
    QVERIFY(!listener.isRunning());
}

void TestClipboardListener::stopsDeliveringAfterStop() {
    ClipboardListener listener;
    int calls = 0;
    listener.setHandler([&calls](const ClipboardContent&) { ++calls; });

    QVERIFY(listener.start());
    listener.stop();

    QVERIFY(putTextOnClipboard(QStringLiteral("after stop")));
    QTest::qWait(300);
    QCOMPARE(calls, 0);
}

QTEST_GUILESS_MAIN(TestClipboardListener)
#include "test_clipboard_listener.moc"