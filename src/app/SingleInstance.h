#pragma once

namespace notebar {

// Не дає запустити другий екземпляр, який писав би в ту саму базу.
// Windows: іменований mutex у межах сесії користувача. Звільняється
// автоматично, навіть якщо процес аварійно завершився.
class SingleInstance {
public:
    SingleInstance();
    ~SingleInstance();

    SingleInstance(const SingleInstance&) = delete;
    SingleInstance& operator=(const SingleInstance&) = delete;

    bool isPrimary() const noexcept { return primary_; }

private:
    void* handle_ = nullptr; // HANDLE у Windows
    bool primary_ = false;
};

} // namespace notebar