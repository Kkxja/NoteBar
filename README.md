# NoteBar

Менеджер буфера обміну для Windows (C++17, Qt 6/QML, вбудований SQLite). Курсова робота.

## Залежності

- CMake ≥ 3.21, компілятор C++17 (MSVC 2019+/GCC/Clang)
- Qt 6.5+ (Core, Gui, Quick, QuickControls2, Test); розробка йде на Qt 6.12.1
- SQLite amalgamation: завантажте `sqlite-amalgamation-*.zip` з https://www.sqlite.org/download.html
  і скопіюйте `sqlite3.c`, `sqlite3.h` у `third_party/sqlite/`

## Збірка і тести

```
cmake -S . -B build -DCMAKE_PREFIX_PATH=<шлях до Qt>
cmake --build build
ctest --test-dir build --output-on-failure
```

У Windows для `ctest` каталог `bin` з Qt має бути в `PATH`.
Збірка у Linux/WSL призначена лише для розробки: захист ключа DPAPI там не діє,
а захоплення буфера обміну недоступне (його логіку перевіряють тести сервісу).

### Тест реального буфера обміну (лише Windows)

`test_clipboard_listener` перезаписує вміст буфера, тому за замовчуванням пропускається.
Щоб запустити:

```
set NOTEBAR_CLIPBOARD_TESTS=1
ctest --test-dir build -C Debug -R clipboard --output-on-failure
```

## Використання

Під час першого запуску задайте пароль для профілю `Default`. У ньому лишаються
записи, збережені до оновлення. Після входу можна створити інші профілі; історія
буфера, пошук і папки в кожному профілі відокремлені.

NoteBar живе тонкою смужкою біля правого краю екрана (за потреби лівого, див. `docs/decisions.md`).

- Підведіть курсор до смужки: панель висувається. Клік по смужці відкриває її одразу.
- Панель ховається, коли курсор піде з неї, а вікно не активне.
- «Утримувати» не дає панелі ховатися сама. Клавіша Esc згортає панель і знімає утримання.
- «Вийти» закриває програму (значка в треї поки немає).

## Документація

`docs/architecture.md`, `docs/data_format.md`, `docs/decisions.md`

## Window controls

The panel opens from a 10 px edge strip. Click **Hold** to keep it open; click **Release** to
resume auto-hide. Drag the title area to move the unpinned panel along the screen edge. Drag the
bottom grip to resize its height from one quarter to three quarters of the available screen area.
The panel's height and edge position are saved in `settings.ini`.

Use **Backup** after signing in to export or merge-import the active profile through a password-
protected `.nbex` file. The format and size limits are described in `docs/backup_format.md`.