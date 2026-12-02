#include <QtTest>

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "services/WriterThread.h"

using namespace notebar;
using namespace std::chrono_literals;

class TestWriterThread : public QObject {
    Q_OBJECT

private slots:
    void runsTasksInOrderOnAnotherThread();
    void flushWaitsForQueuedTasks();
    void stopDrainsQueueAndRejectsNewTasks();
    void destructorDrainsQueue();
    void reportsExceptionsAndKeepsRunning();
    void flushFromWriterThreadIsRejected();
    void acceptsTasksFromSeveralThreads();
};

void TestWriterThread::runsTasksInOrderOnAnotherThread() {
    WriterThread writer;
    std::vector<int> order; // змінює лише потік запису, читаємо після flush
    std::thread::id workerId;

    for (int i = 0; i < 100; ++i) {
        writer.post([&order, &workerId, i] {
            if (i == 0) {
                workerId = std::this_thread::get_id();
            }
            order.push_back(i);
        });
    }
    writer.flush();

    QVERIFY(order.size() == 100);
    for (int i = 0; i < 100; ++i) {
        QVERIFY(order[static_cast<std::size_t>(i)] == i);
    }
    QVERIFY(workerId != std::this_thread::get_id());
}

void TestWriterThread::flushWaitsForQueuedTasks() {
    WriterThread writer;
    std::atomic<bool> done{false};

    writer.post([&done] {
        std::this_thread::sleep_for(50ms);
        done = true;
    });
    writer.flush();

    QVERIFY(done.load());
}

void TestWriterThread::stopDrainsQueueAndRejectsNewTasks() {
    WriterThread writer;
    int count = 0; // змінює лише потік запису, читаємо після stop

    for (int i = 0; i < 20; ++i) {
        writer.post([&count] {
            std::this_thread::sleep_for(1ms);
            ++count;
        });
    }
    writer.stop();

    QCOMPARE(count, 20);
    QVERIFY(!writer.post([] {}));
    writer.stop(); // повторний виклик безпечний
    writer.flush(); // після зупинки не блокує
}

void TestWriterThread::destructorDrainsQueue() {
    int count = 0;
    {
        WriterThread writer;
        for (int i = 0; i < 10; ++i) {
            writer.post([&count] {
                std::this_thread::sleep_for(1ms);
                ++count;
            });
        }
    }
    QCOMPARE(count, 10);
}

void TestWriterThread::reportsExceptionsAndKeepsRunning() {
    std::mutex errorsMutex;
    std::vector<std::string> errors;
    WriterThread writer([&](const std::string& message) {
        std::lock_guard<std::mutex> lock(errorsMutex);
        errors.push_back(message);
    });
    int counter = 0;

    writer.post([] { throw std::runtime_error("boom"); });
    writer.post([&counter] { ++counter; });
    writer.post([] { throw 42; }); // не std::exception
    writer.post([&counter] { ++counter; });
    writer.flush();

    std::lock_guard<std::mutex> lock(errorsMutex);
    QVERIFY(errors.size() == 2);
    QCOMPARE(QString::fromStdString(errors[0]), QStringLiteral("boom"));
    QVERIFY(!errors[1].empty());
    QCOMPARE(counter, 2); // потік пережив обидва збої
}

void TestWriterThread::flushFromWriterThreadIsRejected() {
    std::mutex errorsMutex;
    std::vector<std::string> errors;
    WriterThread writer([&](const std::string& message) {
        std::lock_guard<std::mutex> lock(errorsMutex);
        errors.push_back(message);
    });

    writer.post([&writer] { writer.flush(); }); // самоблокування замінено винятком
    writer.flush();

    std::lock_guard<std::mutex> lock(errorsMutex);
    QVERIFY(errors.size() == 1);
    QVERIFY(errors[0].find("flush") != std::string::npos);
}

void TestWriterThread::acceptsTasksFromSeveralThreads() {
    WriterThread writer;
    int counter = 0; // змінює лише потік запису

    std::vector<std::thread> producers;
    for (int t = 0; t < 4; ++t) {
        producers.emplace_back([&writer, &counter] {
            for (int i = 0; i < 250; ++i) {
                writer.post([&counter] { ++counter; });
            }
        });
    }
    for (std::thread& producer : producers) {
        producer.join();
    }
    writer.flush();

    QCOMPARE(counter, 1000);
}

QTEST_APPLESS_MAIN(TestWriterThread)
#include "test_writer_thread.moc"