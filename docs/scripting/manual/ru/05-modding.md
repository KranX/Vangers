# 05. Моддинг: пакеты, schema 2 и Lua-типы

Эта глава описывает текущий формат пакета мода schema 2, жизненный цикл
`mod:init` / `mod:start`, data-only content-паки, runtime-лимиты и инструменты
проверки. Нормативный справочник по полям — [`../../spec/mod-api/`](../../../spec/mod-api/README.md).

## 1. Что может добавить мод

Мод — каталог `<script-root>/mods/<name>/`. Он может:

- объявлять типы объектов, multiplayer-режимы, слоты, access-правила и
  настройки в `mod:init(mod_schema)`;
- регистрировать поведение, callbacks, view и lifecycle режима в
  `mod:start(ctx)`;
- реплицировать типизированные объекты через `ctx.net.objects`, если в
  `requires` объявлена capability `net.objects`;
- добавлять data-only записи в `content/**/*.toml` (`items`, `mechs`,
  `worlds`, `towns`, `passages`, `tabutasks`, `music`, `sounds`, `messages`,
  алиасы `effects` и другие content-секции);
- публиковать функции на таблице `mod` для `vangers.mods.<name>` и
  `ctx.mods.<name>`;
- добавлять headless-сценарии и тесты.

Мод не имеет доступа к файловой системе, процессам, wall-clock времени, сырым
C++-указателям и глобальной таблице `vangers`. Рендер, ввод, воспроизведение
звука, физика, IO и сетевой транспорт остаются в C++.

## 2. Структура каталога

```text
scripts/mods/example/
  mod.toml              # обязательный манифест schema 2
  main.lua              # опциональный Lua-chunk (нужен для типов/режимов)
  content/              # опциональный корень data-only контента
    items.toml
  README.md             # опционально, входит в package_hash
```

- `main.lua` — единственная Lua-точка входа; `require` внутри модов нет.
- `content/types.toml` и `content/modes.toml` — legacy-ошибка в schema 2;
  типы объектов и режимы объявляются в `main.lua`.
- Пути относительные ASCII, до 240 байт, без `..`, `\`, drive letter, `:` и
  symlink/junction/reparse point.
- `mod.toml` парсится один раз единым загрузчиком `ModPackage`.

## 3. `mod.toml`

```toml
schema = 2
name = "example"
version = "1.0.0"
api = 2
requires = ["content", "net.objects", "world.read"]
dependencies = ["shared >= 1.0.0"]
```

| Поле | Тип | Обязательно | Значение |
| --- | --- | --- | --- |
| `schema` | integer | да | должно быть `2` |
| `name` | string | да | `[a-z][a-z0-9_]*`, 1..32 байт, не ключевое слово Lua |
| `version` | string | да | semver `MAJOR.MINOR.PATCH` |
| `api` | integer | да | должно быть `2` |
| `requires` | array<string> | нет | capabilities, запрашиваемые у хоста |
| `dependencies` | array<string> | нет | `name` или `name >= 1.0.0` |

Известные capabilities: `content`, `multiplayer_mode`, `net.status`,
`net.objects`, `net.actions`, `world.read`, `world.command`, `inventory`,
`trade`, `combat`, `spawn`, `travel`, `input`, `ui`, `audio`, `fx`. Core-сервисы
(`log`, `diagnostics`, `events`, `timer`, `rng`, `save`) доступны всегда и не
перечисляются в `requires`.

Неизвестные ключи, дубликаты ключей/capabilities/зависимостей, отсутствующие или
циклические зависимости и неизвестные capabilities — structural-ошибки: набор
модов не загружается.

## 4. Lua lifecycle

`ScriptHost::LoadMods` находит все каталоги с `mod.toml`, сортирует моды по
имени, проверяет манифесты и зависимости, затем выполняет фазы:

1. top-level chunk `main.lua` (`local mod = ...`);
2. `mod:init(mod_schema)` — только данные, без `ctx`;
3. валидация, нормализация и компиляция схемы;
4. `mod:start(ctx)` — регистрация типов/режимов и callbacks;
5. runtime callbacks, события и команды;
6. `mod:on_stop(ctx)` при выгрузке, в обратном порядке загрузки.

`main.lua` должен вернуть таблицу. `mod:init` / `mod:start` валидируются в
отдельной песочнице при загрузке и ещё раз выполняются в live VM.

Правила песочницы:

- доступно: base, `table`, `string`, `math` (кроме `random`/`randomseed`),
  `utf8`, `setmetatable`; `assert`, `error`, `pcall`, `xpcall`, `tonumber`,
  `tostring`, `type`, `ipairs`, `pairs`, `next`, `select`;
- недоступно: `vangers`, `io`, `os`, `package`, `debug`, `require`, `dofile`,
  `loadfile`, `load`, `loadstring`, `rawget`, `rawset`, `collectgarbage`,
  `print`, `coroutine`;
- `mod:init` и `mod:start` имеют по 2 000 000 VM-инструкций; callbacks объекта и
  режима имеют фазовые бюджеты (B.4 в
  [`appendix-b-limits-errors.md`](../../../spec/mod-api/appendix-b-limits-errors.md));
- превышение бюджета даёт `script_budget`.

## 5. Объявление типов и режимов

`mod_schema` — data builder, передаваемый в `mod:init`:

```lua
local mod = ...

function mod:init(mod_schema)
	local beacon_type = mod_schema:add_object_type("example:beacon", {
		visible_to = "everyone",
		properties = {
			enabled = { type = "bool" },
			label = { type = "text", max_text = 32 },
			charge = {
				type = "int",
				min = 0,
				max = 100,
				required = true,
			},
		},
	})

	mod_schema:add_multiplayer_mode("example:control_point", {
		default_access = "owner",
		object_types = {
			control_point = beacon_type,
		},
		access = {
			control_point = {
				create = "host",
				update = "host",
				delete = "host",
			},
		},
		settings = {
			hold_ms = { type = "int", min = 1000, max = 600000 },
		},
	})
end

function mod:start(ctx)
	local beacon = mod:register_object_type("example:beacon")
	beacon:set_model("BtrEng")
	beacon:set_height(0)
	beacon:set_scale(2.0)
	beacon:set_label("Beacon")

	beacon:on_create(function(callback_ctx, object)
		callback_ctx.log("created", object:id())
	end)

	beacon:on_tick(function(callback_ctx, object, dt_ms)
		callback_ctx.diagnostics.counter("ticks", 1)
		callback_ctx.log("tick", object:id(), dt_ms)
	end)

	local mode = mod:register_multiplayer_mode("example:control_point")
	mode:set_title("Control Point")
	mode:set_setting_default("hold_ms", 30000)
	mode:on_start(function(mode_ctx) end)
	mode:on_tick(function(mode_ctx, dt_ms) end)
	mode:on_finish(function(mode_ctx, reason) end)
end

return mod
```

Правила:

- каждый объявленный тип объекта и режим должен быть зарегистрирован в
  `mod:start`;
- `visible_to` — `same_world`, `owner`, `team` или `everyone`; `team`
  (`0..31`) допустим только при `visible_to = "team"`;
- типы свойств и настроек — `int`, `bool`, `text`; для `text` обязателен
  `max_text` в `1..256`;
- имена свойств/слотов/настроек — `[a-z][a-z0-9_]*` до 32 байт; имена объектов и
  режимов начинаются с имени мода и имеют длину до 96 байт;
- лимиты B.2: 64 типа объектов, 32 свойства на тип, 16 режимов, 32
  слота/access-правила/настройки на режим;
- `mode:use_checkpoint_race()` / `mode:use_timed_race()` выбирают встроенные
  драйверы и требуют соответствующие слоты/сеттеры; см.
  [`04-behavior.md`](../../../spec/mod-api/04-behavior.md) и
  [`07-multiplayer-modes.md`](../../../spec/mod-api/07-multiplayer-modes.md).

### Runtime-контекст

В текущей live VM `ctx` в `mod:start` и callbacks объекта предоставляет:

- `ctx.name`, `ctx.version`, `ctx.api`;
- `ctx.log(...)` — обрезается до 1024 байт, стандартный префикс лога
  `[mod:<name>]`;
- `ctx.diagnostics.counter/metric/report/snapshot/reset`;
- `ctx.mods` — read-only таблицы объявленных зависимостей;
- `ctx.events` — core-шина событий; callback получает таблицу события;
- `ctx.world` — только если `requires` содержит capability `world.*`;
  общий read/command API с field-style snapshot-ами акторов;
- `ctx.net` — только если `requires` содержит capability `net.*`;
- контекст режима дополнительно содержит `ctx.settings` и
  `ctx.multiplayer_mode` (`setting`, `show_message`, `finish`,
  `object_type`, `context`, `is_host`, `set_compass`, `set_spawn`);
  `show_message` выводится в HUD мира.

Object-callbacks (`on_create`, `on_tick`, `on_destroy`) выполняются для
schema 2 replicated-объектов в локальном сетевом view. Validation также
содержит нефункциональные заглушки для остальных целевых пространств
(`timer`, `rng`, `save`, `content`, `input`, `ui`, `audio`, `fx`), чтобы
проверять скрипты до запуска. Целевой контракт всех пространств — в
[`05-context.md`](../../../spec/mod-api/05-context.md).

Встроенные schema 2 тестовые моды — отдельные пакеты:
`scripts/mods/control_point` (`control_point:control_point`, Control Point /
Hot Zone), `scripts/mods/snake` (`snake:snake`), `scripts/mods/timed_race`
(`timed_race:timed_race`), `scripts/mods/snake_campaign`
(`snake_campaign:snake_campaign`) и `scripts/mods/turret`
(турель с развёртыванием и стрельбой).

## 6. Data-only content-паки

Файлы `content/**/*.toml` читаются в отсортированном порядке относительных
путей. Они предназначены для данных, а не для типов объектов или режимов.
Поддерживаются секции `[[items]]`, `[[mechs]]`, `[[worlds]]`, `[[towns]]`,
`[[passages]]`, `[[tabutasks]]`, `[[music]]`, `[[sounds]]`, `[[messages]]`,
алиасы `[[effects]]`, `[[bunches]]` и content-секции типов не-object категорий.
Секции `[[objects]]` и `[[game_modes]]` отклоняются с
`manifest_legacy_mod_schema_section`.

Лимиты пакета: 1024 файла на мод, 16 MiB на файл, 64 MiB суммарно,
относительный путь 240 байт, до 128 включённых модов.

## 7. Совместимость сохранений

- Type-aware live-сохранения дописывают метаданные каталога/паков `VSH1` и
  футер `VSP1`; неизвестные Lua-объекты отбрасываются в recovery-режиме с
  предупреждениями.
- Изменённая версия типа принимается в recovery-режиме; строгая загрузка
  отклоняет неизвестные типы.
- Физическое состояние движков хранится в `VPH1`/`VSE1` версии 2; движковые
  сохранения версии 1 остаются загружаемыми.
- Долговечное состояние мода храните в реплицируемых объектах
  (`ctx.net.objects`) и небольших значениях `ctx.save`/`vangers.save`;
  анонимные таймеры и локальные переменные модуля не сохраняются.
- Удаление мода или изменение его package hash отклоняет join на сервере и
  может не дать загрузить старые сохранения.

## 8. Лимиты и безопасность

| Лимит | Значение |
| --- | --- |
| Включённых модов | 128 |
| Файлов на мод | 1024 |
| Размер файла | 16 MiB |
| Суммарный размер мода | 64 MiB |
| Относительный путь | 240 байт |
| Имя мода | 32 байта |
| Имя объекта/режима | 96 байт |
| Имя свойства/слота/настройки | 32 байта |
| Типов объектов / свойств / режимов | 64 / 32 / 16 |
| Слотов / access / настроек на режим | 32 / 32 / 32 |
| VM-инструкций `mod:init` / `mod:start` | по 2 000 000 |
| VM-инструкций callback объекта | 200 000 |
| VM-инструкций mode `on_tick` / lifecycle | 1 000 000 / 500 000 |
| Строка `ctx.log` | 1024 байта |
| Активных объектов на мод | 1024 |

Правила безопасности: все пути относительные и без symlink; размеры и
количество файлов ограничены; Lua не имеет доступа к IO и часам; `ctx` и
`vangers` read-only; ошибка callback отключает только этот callback и пишется в
лог.

## 9. Инструменты и тесты

```sh
vangers mod validate mods/example
vangers mod validate mods/example --no-behavior --format json
vangers mod schema mods/example --format toml
vangers mod hash mods/example
vangers mod list mods/
```

- `validate` запускает schema- и behavior-песочницы и печатает диагностику
  `path:line: code: message`.
- `schema` печатает детерминированный TOML/JSON dump.
- `hash` печатает хеши мода и пакета.
- `list` сканирует каталог модов.

Чек-лист проверки:

1. `vangers mod validate` проходит для схемы и поведения.
2. Вывод `vangers mod schema` стабилен и проверен.
3. Запуск с `--ext-types=off` подтверждает `mod_schema_ext_objects_disabled`
   для мода со схемой.
4. Мод загружается со своими зависимостями, `vangers.mods` доступен.
5. Проверены callbacks, реплицированные обновления, переходы режима и
   `ctx.log`.
6. Сохранение/загрузка с тем же набором модов; объекты и инвентарь сохранены.
7. `ctx.diagnostics.report()` не показывает отключённые callbacks или
   потерянные события.
