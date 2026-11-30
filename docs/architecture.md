# Архітектура NoteBar

## Шари

| Шар | Каталог | Залежності |
|---|---|---|
| Модель | `src/models` | лише стандартна бібліотека |
| Сховище | `src/storage` | SQLite (C API), стандартна бібліотека |
| Застосунок | `src/app` | Qt Core, Win32 (шляхи, один екземпляр) |
| Інтерфейс | `qml`, `src/main.cpp` | Qt Quick |

Логіка не залежить від QML. Бібліотека `notebar_core` збирається без GUI і
тестується окремо. Сервіси працюватимуть з `IItemRepository`, тому їх можна
тестувати на `FakeItemRepository` без бази.

## Стан на етапах 0–2

- `AppPaths`: розташування файлів у `%APPDATA%\NoteBar`.
- `SingleInstance`: другий екземпляр не запускається.
- `Database`, `Statement`, `Transaction`: RAII над SQLite C API.
- `Migrations`: схема за `pragma user_version`.
- `Crypto`: SHA-256, HMAC-SHA256, DPAPI.
- `IntegrityGuard`: перевірка при старті, карантин, high-water mark.
- `IItemRepository`: інтерфейс сховища записів. Реалізації:
  `SqliteItemRepository` (справжня) і `FakeItemRepository` (тести).
- `ImageStore`: PNG-файли за SHA-256 вмісту, без дублікатів.

## Контрактні тести репозиторію

`tests/ItemRepositoryContract.h` містить набір перевірок, які однаково
виконуються на фейку і на SQLite (`tests/test_item_repository.cpp`). Фейк має
поведінку справжнього репозиторію, тож тести сервісів на ньому коректні.

## Зв'язок репозиторію і ImageStore

Репозиторій не знає про файли, а `ImageStore` про записи. Узгоджує їх сервіс
(етап 4):

- додавання зображення: `ImageStore::save` → `ClipItem{imagePath, hash}` → `add`;
- видалення запису: `remove`, потім `ImageStore::remove`, лише якщо
  `countByImagePath(imagePath) == 0` (один файл може бути в кількох записах).

## Потік запуску

1. `SingleInstance`: якщо вже запущено, вихід.
2. `AppPaths::ensureDirectories()`: створити й сховати каталог даних.
3. `IntegrityGuard::loadOrCreateKey()`: ключ HMAC із DPAPI-файлу.
4. `IntegrityGuard::openAndVerify()`: відкрити, перевірити, за потреби
   карантин і нова база.
5. Завантаження QML. При виході: `markCleanShutdown()`.