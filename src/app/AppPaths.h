#pragma once

#include <filesystem>

namespace notebar {

// Усі шляхи до даних користувача. Корінь передається ззовні, тому тести
// працюють у тимчасовому каталозі.
class AppPaths {
public:
    explicit AppPaths(std::filesystem::path root);

    // %APPDATA%\NoteBar (у Linux/WSL — ~/.config/NoteBar, лише для розробки).
    static AppPaths forCurrentUser();

    const std::filesystem::path& root() const noexcept { return root_; }
    std::filesystem::path databaseFile() const { return root_ / "notes.db"; }
    std::filesystem::path imagesDir() const { return root_ / "images"; }
    std::filesystem::path settingsFile() const { return root_ / "settings.ini"; }
    std::filesystem::path integrityKeyFile() const { return root_ / "integrity.key"; }

    // Створює кореневий каталог і images\, ховає корінь.
    void ensureDirectories() const;

    // Ставить атрибут "прихований" (Windows); в інших системах нічого не робить.
    static void hide(const std::filesystem::path& path);

private:
    std::filesystem::path root_;
};

} // namespace notebar