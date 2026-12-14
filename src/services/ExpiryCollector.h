#pragma once

#include <cstddef>

#include "app/Clock.h"
#include "services/ItemService.h"
#include "storage/IItemRepository.h"
#include "storage/ImageStore.h"

namespace notebar {

struct ExpiryReport {
    std::size_t expiredItems = 0;
    std::size_t imageFilesDeleted = 0;
    std::size_t orphanFilesDeleted = 0;
};

class ExpiryCollector {
public:
    static constexpr std::size_t kBatchSize = 100;

    ExpiryCollector(
        IItemRepository& repository,
        ItemService& items,
        ImageStore& images,
        Clock clock = &systemClockSeconds
    );

    ExpiryCollector(const ExpiryCollector&) = delete;

    ExpiryCollector& operator=(
        const ExpiryCollector&
    ) = delete;

    ExpiryReport collect();

    ExpiryReport collectOrphans() {
        ExpiryReport report;
        removeOrphanImages(report);
        return report;
    }

private:
    void removeExpiredItems(ExpiryReport& report);

    void removeOrphanImages(ExpiryReport& report);

    IItemRepository& repository_;
    ItemService& items_;
    ImageStore& images_;
    Clock clock_;
};

}