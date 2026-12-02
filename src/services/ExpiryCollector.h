#pragma once

#include <cstddef>

#include "app/Clock.h"
#include "services/ItemService.h"
#include "storage/IItemRepository.h"
#include "storage/ImageStore.h"

namespace notebar {

struct ExpiryReport {
    std::size_t expiredItems = 0;        // видалено прострочених записів
    std::size_t imageFilesDeleted = 0;   // файлів зображень, що стали зайвими разом із ними
    std::size_t orphanFilesDeleted = 0;  // файлів без жодного запису
};

// Прибирає:
//  1. незакріплені записи, термін яких настав (закріплені не мають терміну і не чіпаються);
//  2. файли в images\ з коректним іменем, на які не посилається жоден запис.
// Сторонні файли в images\ не чіпаються.
//
// Другий крок безпечний лише тоді, коли збереження файлу й додавання запису ніколи не
// виконуються паралельно з ним: усі записуючі сервіси працюють в одному потоці
// (WriterThread), тож черга гарантує, що файл без запису тут означає саме осиротілий.
class ExpiryCollector {
public:
    static constexpr std::size_t kBatchSize = 100;

    ExpiryCollector(IItemRepository& repository, ItemService& items, ImageStore& images,
                    Clock clock = &systemClockSeconds);
    ExpiryCollector(const ExpiryCollector&) = delete;
    ExpiryCollector& operator=(const ExpiryCollector&) = delete;

    ExpiryReport collect();

private:
    void removeExpiredItems(ExpiryReport& report);
    void removeOrphanImages(ExpiryReport& report);

    IItemRepository& repository_;
    ItemService& items_;
    ImageStore& images_;
    Clock clock_;
};

} // namespace notebar