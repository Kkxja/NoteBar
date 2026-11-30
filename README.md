# NoteBar

Менеджер буфера обміну для Windows (C++17, Qt 6/QML, вбудований SQLite).

## Залежності

- CMake ≥ 3.21, компілятор C++17 (MSVC 2019+/GCC/Clang)
- Qt 6.5+ (Core, Gui, Quick, QuickControls2, Test)
- SQLite amalgamation: завантажте `sqlite-amalgamation-*.zip` з https://www.sqlite.org/download.html
  і скопіюйте `sqlite3.c`, `sqlite3.h` у `third_party/sqlite/`

## Збірка і тести

```
cmake -S . -B build -DCMAKE_PREFIX_PATH=<шлях до Qt>
cmake --build build
ctest --test-dir build --output-on-failure
```

У Windows для `ctest` каталог `bin` з Qt має бути в `PATH`.
Збірка у Linux/WSL призначена лише для розробки: захист ключа DPAPI там не діє.

## Документація

`docs/architecture.md`, `docs/data_format.md`, `docs/decisions.md`