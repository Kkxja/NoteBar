#include "services/ExpiryCollector.h"

#include <filesystem>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace notebar {

ExpiryCollector::ExpiryCollector(IItemRepository& repository, ItemService& items,
                                 ImageStore& images, Clock clock)
    : repository_(repository), items_(items), images_(images), clock_(std::move(clock)) {}

ExpiryReport ExpiryCollector::collect() {
    ExpiryReport report;
    removeExpiredItems(report);
    removeOrphanImages(report); // після записів, щоб підібрати і щойно звільнені файли
    return report;
}

void ExpiryCollector::removeExpiredItems(ExpiryReport& report) {
    const std::int64_t now = clock_();
    while (true) {
        const std::vector<ClipItem> batch = repository_.listExpired(now, kBatchSize);
        if (batch.empty()) {
            return;
        }
        std::size_t removedInBatch = 0;
        for (const ClipItem& item : batch) {
            const RemoveResult result = items_.remove(item.id);
            if (result.removed) {
                ++report.expiredItems;
                ++removedInBatch;
            }
            if (result.imageFileDeleted) {
                ++report.imageFilesDeleted;
            }
        }
        if (removedInBatch == 0) {
            return; // нічого не вдалося видалити: не крутимося вічно
        }
    }
}

void ExpiryCollector::removeOrphanImages(ExpiryReport& report) {
    std::vector<std::string> orphans;

    std::error_code error;
    fs::directory_iterator end;
    for (fs::directory_iterator it(images_.directory(), error); !error && it != end;
         it.increment(error)) {
        if (!it->is_regular_file(error)) {
            error.clear();
            continue;
        }
        const std::string name = it->path().filename().string();
        if (ImageStore::isValidFileName(name) && repository_.countByImagePath(name) == 0) {
            orphans.push_back(name);
        }
    }
    // Каталогу ще може не бути (жодного зображення не зберігали): це не помилка.

    // Видаляємо після обходу, щоб не змінювати каталог під час ітерації.
    for (const std::string& name : orphans) {
        try {
            if (images_.remove(name)) {
                ++report.orphanFilesDeleted;
            }
        } catch (const ImageStoreError&) {
            // Файл заблоковано чи недоступний: спробуємо при наступному проході.
        }
    }
}

} // namespace notebar