# Архітектура NoteBar

## Шари

| Шар | Каталог | Залежності |
|---|---|---|
| Модель | `src/models` | лише стандартна бібліотека |
| Сховище | `src/storage` | SQLite (C API), стандартна бібліотека |
| Сервіси | `src/services` | модель, сховище |
| Платформа | `src/platform/win` | Win32, Qt Gui (лише QImage) |
| Застосунок | `src/app` | Qt Core, Win32 (шляхи, один екземпляр) |
| Інтерфейс | `qml`, `src/main.cpp` | Qt Quick |

Логіка не залежить від QML. Бібліотека `notebar_core` збирається без QML і
тестується окремо. Сервіси працюють з `IItemRepository`, тому їх можна
тестувати на `FakeItemRepository` без бази. Win32-код ізольований у
`src/platform/win` і віддає в сервіси платформо-нейтральні дані.

## Стан на етапах 0–3

- `AppPaths`: розташування файлів у `%APPDATA%\NoteBar`.
- `SingleInstance`: другий екземпляр не запускається.
- `Database`, `Statement`, `Transaction`: RAII над SQLite C API.
- `Migrations`: схема за `pragma user_version`.
- `Crypto`: SHA-256, HMAC-SHA256, DPAPI.
- `IntegrityGuard`: перевірка при старті, карантин, high-water mark.
- `IItemRepository`: інтерфейс сховища записів. Реалізації:
  `SqliteItemRepository` (справжня) і `FakeItemRepository` (тести).
- `ImageStore`: PNG-файли за SHA-256 вмісту, без дублікатів.
- `ClipboardContent`: знімок буфера, не прив'язаний до платформи.
- `ClipboardListener` (Windows): message-only вікно, `AddClipboardFormatListener`, читання буфера.
- `ClipboardService`: рішення, що зберігати і як обробити дублікат.
- `UrlDetector`: відрізняє посилання від тексту.

## Контрактні тести репозиторію

`tests/ItemRepositoryContract.h` містить набір перевірок, які однаково
виконуються на фейку і на SQLite (`tests/test_item_repository.cpp`). Фейк має
поведінку справжнього репозиторію, тож тести сервісів на ньому коректні.

## Захоплення буфера

```
Windows ──WM_CLIPBOARDUPDATE──► ClipboardListener ──ClipboardContent──► ClipboardService
                                 (читає буфер,                          (політика,
                                  фільтрує власне                        дублікати,
                                  і "чутливе")                           зберігання)
                                                                              │
                                                       ImageStore ◄───────────┤
                                                       IItemRepository ◄──────┘
```

1. Сповіщення про дублікат тієї самої зміни відкидається за `GetClipboardSequenceNumber`.
2. Перед читанням визначається, чи власник буфера належить нашому процесу, і чи
   джерело просить не обробляти вміст. Якщо так, дані не читаються взагалі.
3. Інакше читається текст (UTF-8) або, якщо тексту нема, зображення (PNG).
4. `ClipboardService::handle` повертає `CaptureResult`. У журнал потрапляє лише результат.
5. Помилки не виходять за віконну процедуру: їх ловить `ClipboardListener` і віддає в `ErrorHandler`.

Запис у базу йде з головного потоку. Окремий потік запису з'явиться за тим самим
інтерфейсом `IItemRepository`.

## Зв'язок репозиторію і ImageStore

Репозиторій не знає про файли, а `ImageStore` про записи. Узгоджує їх сервіс:

- додавання зображення: `ImageStore::save` → `ClipItem{imagePath, hash}` → `add`;
- видалення запису: `remove`, потім `ImageStore::remove`, лише якщо
  `countByImagePath(imagePath) == 0` (один файл може бути в кількох записах).

## Потік запуску

1. `SingleInstance`: якщо вже запущено, вихід.
2. `AppPaths::ensureDirectories()`: створити й сховати каталог даних.
3. `IntegrityGuard::loadOrCreateKey()`: ключ HMAC із DPAPI-файлу.
4. `IntegrityGuard::openAndVerify()`: відкрити, перевірити, за потреби
   карантин і нова база.
5. Створення репозиторію, `ImageStore`, `ClipboardService`, запуск `ClipboardListener`.
6. Завантаження QML. При виході: `listener.stop()`, потім `markCleanShutdown()`.