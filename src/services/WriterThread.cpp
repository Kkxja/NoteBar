#include "services/WriterThread.h"

#include <exception>
#include <stdexcept>
#include <utility>

namespace notebar {

WriterThread::WriterThread(ErrorHandler onError)
    : onError_(std::move(onError)), thread_(&WriterThread::run, this) {}

WriterThread::~WriterThread() {
    stop();
}

bool WriterThread::post(Task task) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stopping_) {
            return false;
        }
        queue_.push_back(std::move(task));
    }
    wake_.notify_one();
    return true;
}

void WriterThread::flush() {
    std::unique_lock<std::mutex> lock(mutex_);
    if (workerId_ == std::this_thread::get_id()) {
        throw std::logic_error("WriterThread::flush() called from the writer thread");
    }
    idle_.wait(lock, [this] { return queue_.empty() && !busy_; });
}

void WriterThread::stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (workerId_ == std::this_thread::get_id()) {
            throw std::logic_error("WriterThread::stop() called from the writer thread");
        }
        stopping_ = true;
    }
    wake_.notify_all();

    std::lock_guard<std::mutex> joinGuard(joinMutex_);
    if (thread_.joinable()) {
        thread_.join();
    }
}

void WriterThread::run() {
    std::unique_lock<std::mutex> lock(mutex_);
    workerId_ = std::this_thread::get_id();
    while (true) {
        wake_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
        if (queue_.empty()) {
            return; // зупинка і чергу дописано
        }
        Task task = std::move(queue_.front());
        queue_.pop_front();
        busy_ = true;

        lock.unlock();
        execute(task);
        task = nullptr; // знищити захоплені дані не під м'ютексом
        lock.lock();

        busy_ = false;
        if (queue_.empty()) {
            idle_.notify_all();
        }
    }
}

void WriterThread::execute(Task& task) noexcept {
    try {
        task();
    } catch (const std::exception& e) {
        report(e.what());
    } catch (...) {
        report("unknown error in a writer task");
    }
}

void WriterThread::report(const std::string& message) noexcept {
    if (!onError_) {
        return;
    }
    try {
        onError_(message);
    } catch (...) {
    }
}

} // namespace notebar