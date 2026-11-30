#pragma once

#include "storage/Database.h"

namespace notebar {

// База створена новішою версією програми. Це не пошкодження: файл не чіпаємо.
class SchemaTooNewError : public DatabaseError {
public:
    SchemaTooNewError(int found, int supported);
};

// Версія схеми зберігається в `pragma user_version`. Кожна міграція
// виконується в окремій транзакції разом із підняттям версії.
class Migrations {
public:
    static int latestVersion() noexcept;
    static int currentVersion(Database& db);

    // Піднімає схему до останньої версії. Для нової бази — створює її з нуля.
    static void apply(Database& db);
};

} // namespace notebar