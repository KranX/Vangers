# 1. Манифест и пакет мода

## 1.1. Каталог пакета

Мод — это каталог внутри `mods/`:

```text
mods/turret/
├─ mod.toml              обязателен
├─ main.lua              опционален
├─ content/              опционален
│  ├─ items.toml
│  └─ models/
│     └─ turret.3d
├─ README.md             опционален
└─ LICENSE               опционален
```

Правила:

- имя каталога МОЖЕТ не совпадать с `name`, но загрузчик предупреждает
  об этом; рекомендуемое совпадение;
- `mod.toml` обязателен; каталог без него не считается модом;
- `main.lua` — единственный Lua-файл мода в v1; `require` нет;
- `content/` — корень content-пака; файлы `content/**/*.toml`
  загружаются по относительному пути, отсортированные по нему;
- `content/types.toml` и `content/modes.toml` в schema 2
  **запрещены**: типы объектов и режимы живут в `mod:init`;
- content TOML не может содержать секции `[[objects]]` или
  `[[game_modes]]`: это legacy-`mod_schema`, ошибка
  `manifest_legacy_mod_schema_section`;
- `README.md`, `LICENSE` и ассеты МОГУТ быть любыми файлами, но
  попадают в `package_hash`;
- символические ссылки, junction'ы и reparse points запрещены;
- пути ДОЛЖНЫ быть относительными, без `..`, без `\`, без drive
  letter и без `:`; имена — ASCII.

Content-only мод:

```text
mods/extra_items/
├─ mod.toml
└─ content/
   └─ items.toml
```

`main.lua` не нужен, если мод не объявляет типы объектов, режимы и поведение.

## 1.2. `mod.toml`

Полная схема schema 2:

```toml
schema = 2
name = "turret"
version = "1.0.0"
api = 2
requires = ["content", "net.objects", "world.read"]
dependencies = ["shared >= 1.2.0"]
```

| Ключ | Тип | Обязателен | Значение |
| --- | --- | --- | --- |
| `schema` | integer | да | версия формата манифеста; для этой спецификации `2` |
| `name` | string | да | имя мода |
| `version` | string | да | версия мода, semver |
| `api` | integer | да | версия host API; для этой спецификации `2` |
| `requires` | array<string> | нет | возможности хоста; по умолчанию `[]` |
| `dependencies` | array<string> | нет | требования к другим модам; по умолчанию `[]` |

Других ключей нет. Неизвестный ключ — ошибка
`manifest_unknown_key` с именем ключа и строкой. Молчаливый игнор
запрещён: опечатка `requiers` не должна превращаться в пустой список.

Запрещённые ключи schema 1 перечислены в
[10-migration.md](10-migration.md): `entry`, `content`, `capabilities`,
`trusted`, `title`, `driver`, `rules`, `view`, `setting_defaults`.

## 1.3. Имя мода

Грамматика:

```text
name = [a-z][a-z0-9_]*       1..32 символа
```

Следствия:

- только нижний регистр, цифры и `_`;
- первый символ — буква;
- `-`, `.`, `/`, `:` и пробелы запрещены;
- имя не может быть ключевым словом Lua (`end`, `for`, `if`, `local`,
  `nil`, `true`, `false`, `function`, `return` и т.д.): иначе
  `vangers.mods.<name>` не разбирается как поле; ошибка
  `manifest_reserved_name`;
- имя уникально среди включённых модов;
- имя совпадает с namespace типов объектов и режимов: мод `turret` объявляет
  `turret:*`, а не `weapons:turret`.

Следствие про namespace важно: `vangers.mods.turret` всегда доступен без
скобок, а canonical type name всегда начинается с имени мода.

## 1.4. Версия мода

`version` — semver без prerelease и build-суффиксов в v1:

```text
MAJOR.MINOR.PATCH
```

Каждый компонент — неотрицательное целое без ведущих нулей, максимум
`2^31-1`. Примеры: `0.1.0`, `1.0.0`, `12.4.7`.

`version` не является gate совместимости. Совместимость определяется
хешами (раздел 8). Версия нужна для диагностики, UI и зависимостей.

## 1.5. `requires`: возможности хоста

`requires` — список namespaced-возможностей, которые мод использует.
Это не «все функции движка», а явные разрешения на host-пространства.

| Capability | Что открывает |
| --- | --- |
| `content` | `ctx.content.*`, загрузку `content/` |
| `multiplayer_mode` | `ctx.multiplayer_mode.*` |
| `net.status` | `ctx.net.status()` |
| `net.objects` | `ctx.net.objects.*` и `ctx.net.status()` |
| `net.actions` | `ctx.net.actions.*` и `ctx.net.status()` |
| `world.read` | `ctx.world.get/list/find/neighbors/local_player/list_players/list_actors`, `tick/time_ms/state_hash` |
| `world.command` | все `ctx.world.command.*` |
| `inventory` | только `ctx.world.command.inventory.*` |
| `trade` | только `ctx.world.command.trade.*` |
| `combat` | только `ctx.world.command.combat.*` |
| `spawn` | только `ctx.world.command.spawn.*` |
| `travel` | только `ctx.world.command.travel.*` |
| `input` | `ctx.input.*` |
| `ui` | `ctx.ui.*` |
| `audio` | `ctx.audio.*` |
| `fx` | `ctx.fx.*` |

Правила:

- core-пространства (`log`, `diagnostics`, `events`, `timer`, `rng`,
  `save`) всегда доступны и в `requires` не указываются;
- `events` — core; если он указан в `requires`, это ошибка
  `manifest_core_capability` с подсказкой «remove it»;
- `net.objects` и `net.actions` включают read-only `net.status`;
  отдельный `net.status` нужен только моду, который не работает ни с
  объектами, ни с actions;
- `world.command` — широкий capability: открывает все подпространства
  `world.command.*`, но не `world.read`;
- `inventory` / `trade` / `combat` / `spawn` / `travel` — узкие:
  открывают только своё подпространство;
- `content/` разрешён только при `content` в `requires`;
- дубликаты в `requires` — ошибка `manifest_duplicate_capability`;
- неизвестная capability — ошибка `manifest_unknown_capability`;
- порядок не важен; загрузчик нормализует список сортировкой.

Пример: моду нужны чтение мира, создание объектов и бой:

```toml
requires = ["combat", "net.objects", "world.read"]
```

`world.command` здесь не нужен: `combat` уже открывает
`ctx.world.command.combat`.

## 1.6. `dependencies`: другие моды

`dependencies` — список требований к другим модам. Грамматика одной
строки:

```text
name
name op version
op = ">=" | ">" | "=" | "<=" | "<"
```

Примеры:

```toml
dependencies = [
	"shared",
	"shared >= 1.2.0",
	"library = 2.0.0",
	"legacy < 3.0.0",
]
```

Правила:

- `name` — имя мода по 1.3;
- без оператора требование «любая версия»;
- `>=` — рекомендуемая форма для минимальной версии;
- `^`, `~`, `*`, диапазоны `1.0.0 - 2.0.0` в v1 не поддерживаются;
- дубликат зависимости — ошибка `manifest_duplicate_dependency`;
- зависимость на себя — ошибка `manifest_self_dependency`;
- неизвестный оператор — ошибка `manifest_bad_dependency`;
- отсутствующий мод — `manifest_dependency_missing`;
- несовпадение версии — `manifest_version_conflict`;
- цикл — `manifest_dependency_cycle` с перечислением участников.

Порядок загрузки: зависимости раньше зависимых, топологическая
сортировка, при равной глубине — по имени. `requires` на порядок не
влияет.

Зависимости не наследуют capabilities. Если моду `A` нужен
`net.objects`, он объявляет его сам, даже если `B` уже объявил.

## 1.7. Валидация манифеста

Порядок проверок:

1. TOML парсится; ошибка — `manifest_parse`.
2. Проверяются обязательные ключи и типы.
3. Проверяются неизвестные ключи.
4. Проверяются `name`, `version`, `api`, `schema`.
5. Проверяется уникальность `name` среди включённых модов;
   дубликат — `manifest_duplicate_name`.
6. Проверяются `requires` и `dependencies`.
7. Строится граф зависимостей; проверяются missing/cycle/version.
8. Проверяется наличие `main.lua` / `content/` по правилам 1.8.
9. Считается `package_hash`.

Любая ошибка манифеста — **structural**: набор модов не загружается,
пока её не исправят. Это отличается от ошибки `mod_schema`, которая
исключает только один мод.

## 1.8. `main.lua` и `content/`

Загрузчик применяет соглашения:

| Состояние | Результат |
| --- | --- |
| `main.lua` есть | загружается chunk, выполняются `mod:init` / `mod:start` |
| `main.lua` нет, `content/` есть | content-only мод |
| `main.lua` нет, `content/` нет | ошибка `manifest_empty_mod` |
| `main.lua` есть, `mod:init` и `mod:start` нет | допустимо, если мод не объявляет `mod_schema` |
| `content/` есть, `content` нет в `requires` | ошибка `manifest_content_capability` |
| `content/types.toml` или `content/modes.toml` | ошибка `manifest_legacy_mod_schema_file` |

`main.lua` ДОЛЖЕН возвращать таблицу `mod`. Если chunk вернул не
таблицу, это ошибка `manifest_bad_module`.

`main.lua` не может быть пустым файлом без `return mod`, если он есть:
пустой chunk возвращает `nil` и это ошибка. Минимальный допустимый
файл:

```lua
local mod = ...
return mod
```

## 1.9. Content-only мод

Пример:

```toml
schema = 2
name = "extra_items"
version = "1.0.0"
api = 2
requires = ["content"]
dependencies = []
```

```text
mods/extra_items/
├─ mod.toml
└─ content/
   └─ items.toml
```

Такой мод не объявляет типы объектов и режимы. Его `mod_schema` пуст, поведение
отсутствует. Он участвует в manifest и package hash, но не добавляет
записей в реестр типов объектов или game config.

Подробнее — в [examples/content-only.md](examples/content-only.md).

## 1.10. Дополнительные файлы

- `README.md` — человекочитаемое описание; входит в `package_hash`;
- `LICENSE` — лицензия; входит в `package_hash`;
- ассеты (`*.3d`, `*.png`, `*.wav`) — входят в `package_hash`;
- `.git/`, `.svn/`, `.hg/`, `.DS_Store`, `Thumbs.db`, `desktop.ini`
  игнорируются и в хеш не входят;
- `*.tmp`, `*.swp`, `*~` запрещены: это почти всегда случайный мусор,
  который меняет хеш у одного клиента.

Лимиты пакета — в
[appendix-b-limits-errors.md](appendix-b-limits-errors.md).

## 1.11. Почему манифест короткий

Манифест отвечает только на вопросы, которые нельзя вывести из файлов:

- кто ты (`name`, `version`);
- какой формат и API ты ожидаешь (`schema`, `api`);
- что тебе нужно от хоста (`requires`);
- какие другие моды тебе нужны (`dependencies`).

Всё остальное — соглашение (`main.lua`, `content/`) или код
(`mod:init`, `mod:start`). Чем меньше манифест, тем меньше
расхождений между заявленным и реальным модом.
