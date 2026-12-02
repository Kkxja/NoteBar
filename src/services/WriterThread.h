#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace notebar {

// Єдиний потік, у якому виконуються всі записи в базу й у каталог images\, щоб
// інтерфейс не чекав на диск. Це проста черга завдань (FIFO) з одним виконавцем:
// завдання йдуть строго по черзі, тому сервісам не потрібні блокування, а
// "зберегти файл → додати запис" ніколи не перетинається з прибиранням.
//
// Завдання, яке кинуло виняток, повідомляється в ErrorHandler (з потоку запису), а
// потік працює далі. Об'єкти, на які посилаються завдання, мають жити довше за потік:
// перед їх знищенням викличте stop().
class WriterThread {
public:
    using Task = std::function<void()>;
    using ErrorHandler = std::function<void(const std::string&)>;

    explicit WriterThread(ErrorHandler onError = {});
    ~WriterThread(); // те саме, що stop()
    WriterThread(const WriterThread&) = delete;
    WriterThread& operator=(const WriterThread&) = delete;

    // Ставить завдання в чергу з будь-якого потоку. false — потік уже зупинено.
    bool post(Task task);

    // Блокує, поки не виконано всі завдання, поставлені до цього виклику.
    // Із самого потоку запису викликати не можна (кидає std::logic_error).
    void flush();

    // Дописує чергу до кінця й зупиняє потік. Повторний виклик безпечний.
    void stop();

private:
    void run();
    void execute(Task& task) noexcept;
    void report(const std::string& message) noexcept;

    ErrorHandler onError_;
    std::mutex mutex_;
    std::condition_variable wake_; // є завдання або зупинка
    std::condition_variable idle_; // черга порожня і виконавець вільний
    std::deque<Task> queue_;
    bool stopping_ = false;
    bool busy_ = false;
    std::thread::id workerId_;
    std::mutex joinMutex_;
    std::thread thread_; // останнім: запускається, коли решту членів уже створено
};

} // namespace notebar