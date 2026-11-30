# Формат даних

## Розташування (Windows)

```
%LOCALAPPDATA%\Programs\NoteBar\   програма
%APPDATA%\NoteBar\                 приховане
├── notes.db  (+ notes.db-wal, notes.db-shm)
├── integrity.key                  ключ HMAC, захищений DPAPI
├── images\                        PNG для записів типу image
├── quarantine\                    бази, що не пройшли перевірку
└── settings.ini
```

## Схема (версія 1)

```sql
create table meta (
    key   text primary key,
    value text not null
) without rowid;

create table items (
    id         integer primary key autoincrement,
    kind       integer not null check (kind in (0, 1, 2)),  -- 0 text, 1 url, 2 image
    content    text,                                         -- текст або URL
    image_path text,                                         -- ім'я файлу в images\
    hash       text not null,                                -- SHA-256, hex
    created_at integer not null,                             -- Unix, секунди UTC
    pinned     integer not null default 0 check (pinned in (0, 1)),
    expires_at integer,                                      -- null для закріплених
    check ((kind = 2 and image_path is not null) or (kind <> 2 and content is not null)),
    check (pinned = 0 or expires_at is null)
);
```

Версія схеми: `pragma user_version`.

## Інваріанти запису (ClipItem)

Перевіряються в `validateForStorage` (`InvalidItemError`), а `check`-обмеження в
базі лишаються другим рубежем (`DatabaseError`).

| Тип | content | imagePath |
|---|---|---|
| text, url | не порожній | порожній (у базі `null`) |
| image | порожній (у базі `null`) | не порожній |

Для всіх: `hash` не порожній, `createdAt >= 0`, закріплений запис не має `expiresAt`.

## Вибірка

`ItemQuery` задає фільтр (тип, діапазон `created_at` включно, закріплені),
порядок і сторінку. Порядок детермінований: за датою, а при рівності за `id`.
`pinnedFirst` ставить закріплені попереду. `limit = 0` означає без обмеження.

## Зображення

```
images\<sha256>.png
```

- Ім'я файлу: SHA-256 вмісту (hex, малі літери) + `.png`.
- Запис `items`: `kind = 2`, `image_path = "<sha256>.png"`, `hash = "<sha256>"`, `content = null`.
- Однакові зображення зберігаються одним файлом. Скільки записів на нього
  посилається, показує `countByImagePath`.
- Запис файлу атомарний: `<sha256>.png.tmp`, потім перейменування.
- Значення `image_path` з бази не довіряється: приймається лише 64 малі hex-символи + `.png`.
- Ліміт розміру за замовчуванням: 10 МБ.

## Службові рядки `meta`

| key | значення |
|---|---|
| `db_id` | випадковий ідентифікатор бази (16 байт, hex) |
| `clean_shutdown` | `1` після чистого виходу, `0` під час роботи |
| `high_water` | найбільший відомий системний час, Unix-секунди |
| `mac` | HMAC-SHA256, hex |

Підпис:

```
mac = hex( hmac_sha256( key, "notebar.integrity.v1|" + db_id + "|" + user_version + "|" + high_water ) )
```

`clean_shutdown` у підпис не входить. Його значення лише вирішує, чи запускати `quick_check`.

## Що перевіряється при старті

1. Перші 16 байт файлу: `SQLite format 3\0`.
2. `user_version` > 0 і не новіша за підтримувану.
3. `mac` збігається з перерахованим.
4. Якщо `clean_shutdown = 0`: `pragma quick_check` повертає `ok`.
5. Якщо поточний час + 10 хв < `high_water`: прапорець «підозра на відкат часу».

Якщо пункти 1–4 не пройдено, файл (разом з `-wal`, `-shm`) переноситься в
`quarantine\notes.db.<UTC-мітка>` і створюється нова база.