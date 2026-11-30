# Архітектура NoteBar

## Шари

| Шар | Каталог | Залежності |
|---|---|---|
| Модель | `src/models` | лише стандартна бібліотека |
| Сховище | `src/storage` | SQLite (C API), стандартна бібліотека |
| Застосунок | `src/app` | Qt Core, Win32 (шляхи, один екземпляр) |
| Інтерфейс | `qml`, `src/main.cpp` | Qt Quick |

Логіка не залежить від QML. Бібліотека `notebar_core` збирається без GUI і
тестується окремо. Репозиторій `IItemRepository` (етап 2) буде інтерфейсом,
щоб сервіси тестувалися на фейковій реалізації.

## Стан на етапах 0–1

- `AppPaths`: розташування файлів у `%APPDATA%\NoteBar`.
- `SingleInstance`: другий екземпляр не запускається.
- `Database`, `Statement`, `Transaction`: RAII над SQLite C API.
- `Migrations`: схема за `pragma user_version`.
- `Crypto`: SHA-256, HMAC-SHA256, DPAPI.
- `IntegrityGuard`: перевірка при старті, карантин, high-water mark.

## Потік запуску

1. `SingleInstance`: якщо вже запущено, вихід.
2. `AppPaths::ensureDirectories()`: створити й сховати каталог даних.
3. `IntegrityGuard::loadOrCreateKey()`: ключ HMAC із DPAPI-файлу.
4. `IntegrityGuard::openAndVerify()`: відкрити, перевірити, за потреби
   карантин і нова база.
5. Завантаження QML. При виході: `markCleanShutdown()`.