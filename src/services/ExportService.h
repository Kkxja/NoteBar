#pragma once

#include <filesystem>
#include <string_view>

#include "storage/Crypto.h"
#include "storage/IItemRepository.h"
#include "storage/ImageStore.h"

namespace notebar {

class ExportService {
public:
    ExportService(IItemRepository& repository, ImageStore& images)
        : repository_(repository), images_(images) {}

    void exportEncrypted(const std::filesystem::path& file, std::string_view password) const;
    std::size_t importEncrypted(const std::filesystem::path& file, std::string_view password);

private:
    IItemRepository& repository_;
    ImageStore& images_;
};

} // namespace notebar
