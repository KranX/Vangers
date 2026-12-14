# 09. Справочник

Эта глава — быстрый поиск: лимиты, форматы, переменные окружения, таблицы
событий/команд/типов и индекс host API.

## 1. Идентичность рантайма

| Параметр | Значение |
| --- | --- |
| Lua | 5.4.8 (PUC-Rio) |
| Host API | `vangers.api.version == 2` |
| Информационная версия | `vangers.api.engine_version == "0.2.0"` |
| Значения скриптов | `VSS1` v1 |
| Runtime-состояние | `VTS1` v1 |
| Состояние RNG | `VRS1` v1 |
| Метаданные replay | `VRM1` v1 |
| Headless-мир | `VANGERS_HEADLESS 5` (читает 1–5) |
| Headless-набор | `VHLS1` v1 |
| Live-блок сохранения | `VLS1` v1/v2 |
| Футер live-сохранения | `VSP1` v1 |
| Type-aware заголовок | `VSH1` v1 |
| Lua-объекты | `VSO2` (принимает `VSO1`) |
| Lua multi-category | `VSM1` |
| Физическое состояние движка | `VPH1` с `VSE1` v2 (принимает v1) |

## 2. Переменные окружения и флаги

| Переменная/флаг | Значения | Значение |
| --- | --- | --- |
| `--scripting` | `off`, `shadow`, `on` | режим live-скриптинга, по умолчанию `on` |
| `VANGERS_SCRIPTING_MODE` | `off`, `shadow`, `on` | то же, по умолчанию `on` |
| `VANGERS_LIVE_SCRIPTING` | любое непустое | legacy-переключатель `on`, если режим не задан |
| `--script-domain` | список через запятую | домены команд/модулей |
| `VANGERS_SCRIPTING_DOMAINS` | список через запятую | то же |
| `VANGERS_LIVE_SCRIPT_ROOT` | path | переопределение script root; по умолчанию автоопределение |
| `VANGERS_LIVE_DATA_ROOT` | path | переопределение корня `.prm`; по умолчанию автоопределение |
| `--ext-types` | `on`, `off` | публиковать типы и загружать паки, по умолчанию `on` |
| `VANGERS_EXT_TYPES` | `on`, `off` | то же, по умолчанию `on` |
| `--ui-renderer` | `on`, `off` | layout-рендер |
| `VANGERS_UI_RENDERER` | `on`, `off` | то же |
| `VANGERS_TEST_HEADLESS` | `1` | скрытый UI-harness |
| `SDL_AUDIODRIVER` | `dummy` | без звука в тестах |

Флаги командной строки перекрывают переменные окружения.

## 3. Лимиты

### 3.1 Lua-рантайм

| Лимит | Значение |
| --- | --- |
| Память VM | 64 МиБ |
| Инструкций на protected call | 10 000 000 |
| Интервал проверки инструкций | 1 000 |
| Строка в `vangers.save` | 16 МиБ |
| Записей в таблице сохранения | 100 000 |
| Глубина вложенности сохранения | 32 |
| Имя события | строка; фиксированного лимита нет |
| Имя таймера/подписки | 1..64 байта, без NUL |
| Очередь FX | 64 запроса |
| Очередь audio | 32 запроса |
| FX за live-тик | 16 |
| Audio за live-тик | 8 |

### 3.2 Live-мост

| Лимит | Значение |
| --- | --- |
| Ожидающих команд на тик | 64 |
| Имя предмета/меха | 64 байта |
| Количество предметов | 1..100 |
| Стадия | 0..15 |
| Значение ресурса | 0..1 000 000 |
| Координаты move | -1 000 000..1 000 000 |
| Запас магазина после restock | 1 000 |
| Сумма сделки | 2 000 000 000 |
| Кредиты | 0..2 000 000 000 |
| Логов отклонённых команд | 20 на процесс |

### 3.3 Моды и контент

| Лимит | Значение |
| --- | --- |
| Сканируемых каталогов модов | 256 |
| Размер манифеста | 256 КиБ |
| Размер файла контента | 16 МиБ |
| Определений на пак | 4 096 |
| Путей контента/зависимостей | 64 |
| Строка манифеста | 64 байта |
| Имя типа | 96 байт |
| Пространство имён/лист типа | по 64 байта |
| Версия типа | 32-бит, минимум 1 |
| Имя behavior-модуля | 96 байт |
| Реестр behavior | 64 типа |
| Lua-store на категорию | 256 объектов |
| Lua-объёмы (сенсор+движок) | 64 |
| Имя model/template | 64 байта |
| Имя предмета/меха | 64 байта |
| Строк сообщения | 8 |
| Массивов табутаска | 16 |
| Добавлений миров на пак | 16 |
| `x_power`/`y_power` мира | 1..16 |
| Координаты города/прохода | 0..1 000 000 |
| Типов реплицируемых сущностей на игру | 256 |
| Живых реплицируемых сущностей на игру | 4 096 |
| Полей состояния сущности | 64 |
| Полей схемы сущности | 64 |
| Имя типа/поля сущности | 96 байт |
| Текстовое поле сущности | 256 байт |
| Очередь create/update/delete сущностей | по 32 за тик |
| Событий сущностей за тик | 256 |
| Полей типизированной конфигурации | 64 |

## 4. Каталог событий

| Событие | Payload | Когда |
| --- | --- | --- |
| `entity_created` | `id`, `type`, `version`, `owner`, `world`, `revision` | реплицированный create или снапшот мира |
| `entity_updated` | `id`, `type`, `version`, `owner`, `world`, `revision` | реплицированный update |
| `entity_removed` | `id`, `type`, `version`, `owner`, `world`, `revision` | реплицированный delete |
| `pre_tick` | `kind`, `tick` | после сетевых entity-событий, до `entity.tick` |
| `entity.tick` | `kind`, `tick`, `entity.index`, `entity.generation` | на актёра |
| `world.tick` | `kind`, `tick` | после entity-событий |
| `post_tick` | `kind`, `tick` | до применения команд |
| `command.result` | поля команды + `applied`, `error`, опционально `id` | после применения |
| `command.rejected` | как `command.result` для отклонённой | после применения |
| `trade.bought` / `trade.sold` | `type`, `actor_id`, `item`, `count`, `applied`, `error` | принятая сделка |
| `mech.bought` / `mech.sold` | `type`, `actor_id`, `mech`, `applied`, `error` | принятая сделка меха |
| `shop.item_restocked` | `type`, `actor_id`, `item`, `count`, `applied`, `error` | принятый restock |
| `shop.mech_restocked` | `type`, `actor_id`, `mech`, `count`, `applied`, `error` | принятый restock |
| `input.key` | `scancode`, `name`, `down`, `is_repeat` | буферизованный переход клавиши перед `pre_tick` |

`core/events` проверяет эти схемы.

## 5. Домены команд

| Домен | Команды |
| --- | --- |
| `items` | `add_item`, `remove_item`, `drop_item`, `attach_device`, `detach_device`, `use_item`, `fire_weapon`, `reload_weapon`, `set_weapon_mode` |
| `trade` | `buy`, `sell`, `buy_mech`, `sell_mech`, `restock_item`, `assort_item`, `restock_mech`, `set_stage` |
| `movement` | `move`, `enter_town`, `travel`, `teleport` |
| `universe` | `universe_enter_town`, `universe_travel` |
| `resources` | `set_energy`, `set_oxygen` |
| `objects` | `spawn_object`, `despawn_object`, `spawn_lua`, `despawn_lua` |
| `effects` | `spawn_effect`, `despawn_effect` |

## 6. Категории типов

| Slug | Секция | Lua behavior | Физический драйвер |
| --- | --- | --- | --- |
| типы объектов | `mod:init` `add_object_type` | да | schema 2 `properties`/`visible_to` |
| `effect` | `[[effects]]` | да | частицы `effect_id` опционально |
| `bullet` | `[[bullets]]` | да | базовая пуля `template` опционально |
| `sensor` | `[[sensors]]` | да | объём касания |
| `engine` | `[[engines]]` | да | объём касания или rich engine/elevator |
| `device` | `[[devices]]` | да | базовое устройство `template` опционально; `model` может переопределить прокси в мире |
| `world` | `[[worlds]]` | нет | замена/добавление мира |
| `town` | `[[towns]]` | нет | замена/добавление города |
| `passage` | `[[passages]]` | нет | направленная связь |
| `bunch` | `[[bunches]]` | нет | пока только метаданные |
| `mech` | `[[mechs]]` | нет | data-only мех |
| `item` | `[[items]]` | нет | data-only предмет |
| `tabutask` | `[[tabutasks]]` | хуки | метаданные оффера |
| `music` | `[[music]]` | нет | трек `.ogg` |
| `sound` | `[[sounds]]` | нет | эффект `.wav` |
| `message` | `[[messages]]` | нет | сообщение мира/AI |
| `model` | — | нет | только базовые метаданные |

## 7. Контейнеры сохранений

### 7.1 `VSS1`

```text
"VSS1" + u32 version + сериализованная корневая таблица
```

Теги: `N`, `B`, `I`, `D`, `S`, `T`, `E`.

### 7.2 `VTS1`

```text
"VTS1" + u32 version + u64 base_tick
+ u32 timer_count + записи
+ u32 subscription_count + записи
```

### 7.3 `VRS1`

Сортированные имена современных/legacy потоков с 32-битными состояниями.

### 7.4 `VRM1`

```text
"VRM1" + u32 version + u32 api_version + u64 source_hash + u64 tick
```

### 7.5 `VLS1`

```text
"VLS1" + u32 version (1 или 2) + u32 size + payload
```

Payload содержит `VSS1`, `VRS1`, `VTS1`, `VRM1`, снапшот магазина, lua-
stores, опционально `VSM1`, опционально `VPH1`, опционально `VSH1`.

### 7.6 `VSP1`

```text
"VSP1" + u32 version + u64 sim_hash + u64 content_hash
+ u32 pack_count + u32 pack_hash
```

Фиксированный футер после live-блока, когда реестр типов закрыт.

### 7.7 `VSO2`

Построчный снапшот Lua-объектов:

```text
VSO2
<count>
<id> <version> "<type>" "<name>" <x> <y> <z>
```

`VSO1` не имеет поля версии и принимается при загрузке.

### 7.8 `VSE1`

Состояние движка:

```text
"VSE1" + u32 version (1 или 2) + u32 count + записи
```

Версия 2 добавляет байт драйвера (`0` engine, `1` elevator) и состояние
лифта. Версия 1 только с движком загружается.

### 7.9 `VPH1`

```text
"VPH1" + u32 size + VSE1 payload
```

### 7.10 `VSH1`

```text
"VSH1" + u32 version + u64 sim_hash + u64 content_hash
+ u32 pack_count + строковые записи
```

### 7.11 `VHLS1` (headless)

```text
"VHLS1" + u32 version + секции
```

Секции: `VANGERS_HEADLESS`, `VSS1`, `VRS1`, `VTS1`, `VRM1`.

## 8. Индекс host API

### Core

```text
vangers.api.version
vangers.api.engine_version
vangers.log(...)
vangers.diagnostics.stats()
vangers.diagnostics.eval(chunk)
vangers.api.require(name)
```

### События/таймеры

```text
vangers.events.on(name, callback[, id])
vangers.events.clear([name])
vangers.timer.after(delay, callback[, name])
vangers.timer.every(delay, callback[, name])
vangers.timer.cancel(id)
```

### RNG

```text
vangers.rng.int(name, limit)
vangers.rng.float(name)
vangers.rng.seed(name, seed)
vangers.rng.get_state(name)
vangers.rng.set_state(name, value)
vangers.rng.stream(name)
vangers.rng.legacy_int(name, limit)
vangers.rng.legacy_float(name)
vangers.rng.legacy_get_state(name)
vangers.rng.legacy_set_state(name, value)
vangers.rng.legacy(name)
```

### Сохранение

```text
vangers.save.set(key, value)
vangers.save.get(key)
vangers.save.clear()
vangers.save.schema(name, version)
vangers.save.migrate(name, from_version, fn)
vangers.save.set_versioned(key, version, value)
vangers.save.version(key)
vangers.save.get_versioned(key, target, fallback)
```

### FX/audio

```text
vangers.fx.request(kind, name, options)
vangers.fx.pending()
vangers.fx.clear()
vangers.audio.request(name[, distance])
vangers.audio.play_music(name)
vangers.audio.pending()
vangers.audio.clear()
```

### Данные/типы

```text
vangers.content.data.item(key)
vangers.content.data.mech(key)
vangers.content.data.world(name)
vangers.content.data.town(name)
vangers.content.data.passage(from, to)
vangers.content.data.price(town, item)
vangers.content.data.item_count()
vangers.content.data.mech_count()
vangers.content.data.world_count()
vangers.content.data.town_count()
vangers.content.data.passage_count()
vangers.content.data.define_item(table)

vangers.content.types.get(category, name)
vangers.content.types.list(category)
vangers.content.types.exists(category, name)
vangers.content.types.count(category)
vangers.content.types.legacy_id(category, name)
vangers.content.types.sim_hash()
vangers.content.types.content_hash()
vangers.content.types.sealed()
vangers.content.types.categories()
vangers.content.types.register(table)
```

### Live

```text
vangers.world.get(id)
vangers.world.actors()
vangers.world.find(filter)
vangers.world.player()
vangers.world.neighbors(id, radius)
vangers.world.tick()
vangers.world.reload()
vangers.world.state_hash()
vangers.world.shop()

vangers.worlds.list()
vangers.worlds.passages([from])
vangers.worlds.route(from, to)
vangers.worlds.main_town(world)

vangers.world.command.*
vangers.world.command.results()

vangers.net.entities(filter)
vangers.net.get(id)
vangers.net.objects.create(request)
vangers.net.objects.update(request)
vangers.net.objects.delete(id)
vangers.net.station()
vangers.net.world()
vangers.net.map_size()
vangers.net.actions.chat/respawn/team/request/pending/clear

vangers.multiplayer_mode.context()
vangers.multiplayer_mode.setting(name)
vangers.multiplayer_mode.object_type(slot)
vangers.multiplayer_mode.show_message(text)
vangers.multiplayer_mode.finish(reason)
vangers.multiplayer_mode.is_host()
vangers.multiplayer_mode.set_compass(x, y, world)
vangers.multiplayer_mode.set_spawn(x, y)
```

### Табутаски

```text
vangers.tabutask.on(event, work, fn)
vangers.tabutask.condition(work, fn)
vangers.tabutask.active()
```

### Headless

```text
vangers.world.get(index, generation)
vangers.world.entities()
vangers.world.neighbors(index, generation, radius)
vangers.world.move(index, generation, x, y)
vangers.world.damage(index, generation, amount)
vangers.world.add_item(index, generation, item, count)
vangers.world.enter_town(index, generation, town)
vangers.world.travel(index, generation, world)
vangers.world.buy(index, generation, town, item, count)
vangers.world.sell(index, generation, item, count)
vangers.world.buy_mech(index, generation, town, mech)
vangers.world.sell_mech(index, generation, mech)
vangers.world.order_move(index, generation, x, y)
vangers.world.order_enter_town(index, generation, town)
vangers.world.order_travel(index, generation, world)
vangers.world.set_stage(town, stage)
vangers.world.stock(town, item)
vangers.world.mech_stock(town, mech)
```

### Контент/текст/toml

```text
vangers.content.from_toml(source)
vangers.content.validate(pack)
vangers.content.register(pack)
vangers.content.find(kind, name)
vangers.content.list(kind)
vangers.content.count(kind)
vangers.content.clear()

vangers.content.text.validate(strings)
vangers.content.text.new(language, strings, fallback)
vangers.content.text.from_toml(source, default_language)
vangers.content.text.has(catalog, key)
vangers.content.text.get(catalog, key, variables)
vangers.content.text.format(catalog, key, variables)
vangers.content.text.require(catalog, key, variables)
vangers.content.text.merge(base, overlay)
vangers.content.text.select(catalog, language, catalogs)
vangers.content.text.phrase(catalog, key, variables, allow_key)

vangers.content.toml.parse(text)
```

### UI

```text
vangers.ui.new(screen)
vangers.ui.can_transition(from, to)
vangers.ui.push/pop/replace/current
vangers.ui.apply(state, action, payload)

vangers.ui.renderer.start(name)
vangers.ui.renderer.model(name)
vangers.ui.renderer.current()
vangers.ui.renderer.set_language(code)
vangers.ui.renderer.language()
vangers.ui.renderer.text(key)
vangers.ui.renderer.activate(name, action, payload)
vangers.ui.renderer.focus_order(name)
vangers.ui.renderer.next_focus(name, current_id, delta)
vangers.ui.renderer.hit_test(name, x, y)
```

### Сессия/игрок/сеть/команды

```text
vangers.session.plan/apply/new/run
vangers.input.new_input/request/pending/clear
vangers.net.new/request/pending/clear
vangers.net.validate.command/event/batch
vangers.commands.new/validate/names
queue:push/add_item/.../flush/results/clear/clear_results/set_backend/size
```

## 9. Правила имён типов

- Каноническое: `namespace:category/name`.
- Пространство/лист: `A-Z a-z 0-9 _ - .`, 1..64 байта.
- Лист может содержать точки; пространство — нет.
- Полное имя — до 96 байт.
- Пространства `base`, `vangers`, `system` зарезервированы.
- Базовые записи используют `legacy_id`; моды — не должны.
- Новые runtime id начинаются с `0x10000`, сортируются по каноническому имени.
- `version` минимум 1 и хранится в строках `VSO2`.
- Имена model/template: 1..64 байта, без `/`, `\`, `:`, `..`, NUL.
- Behavior-модуль: 1..96 байт, безопасный относительный путь.

## 10. Индекс манифеста мода

Schema 2 `mod.toml`:

```toml
schema = 2
name = "example"
version = "1.0.0"
api = 2
requires = ["content", "multiplayer_mode", "net.objects", "world.read"]
dependencies = ["shared >= 1.0.0"]
```

Дополнительные ключи (`entry`, `enabled`, `trusted`, `depends`, `capabilities`,
`content`) отклоняются с `manifest_unknown_key`. Типы объектов и
multiplayer-режимы объявляются в `main.lua` (`mod:init(mod_schema)`);
data-only content-файлы лежат в `content/**/*.toml`.

Корень content-пака может содержать `api_version = 2`. Секции:

```text
[[effects]] [[bullets]] [[sensors]] [[engines]]
[[worlds]] [[towns]] [[passages]] [[bunches]] [[mechs]] [[items]]
[[devices]] [[tabutasks]] [[music]] [[sounds]] [[messages]]
```

Секции `[[objects]]` и `[[game_modes]]` отклоняются. Хеши
манифеста/типов/конфигурации и правила access описаны в
[главе 10](10-multiplayer.md) и
[справочнике по сетевым модам](../../network-mods.md).

## 11. Поля результата команды

```lua
{
	type, actor_id, item, mech, count,
	x, y, slot, category, target,
	applied, error,
}
```

Событие `command.result` дополнительно несёт `z` и, для успешного lua-
спавна, `id`; `vangers.world.command.results()` их не содержит.

## 12. Глоссарий

| Термин | Значение |
| --- | --- |
| **актёр** | живой `uvsVanger`; игрок или NPC |
| **live id** | локальный для процесса числовой id актёра |
| **headless handle** | пара `(index, generation)` |
| **снапшот** | скопированная Lua-таблица текущего состояния |
| **команда** | проверенная мутация, поставленная после фазы скриптов |
| **тип** | каноническая запись закрытого реестра |
| **content-пак** | стартовые TOML-определения в `mods/<name>/content` |
| **behavior** | Lua-модуль, возвращающий хуки жизненного цикла Lua-типа |
| **Lua-драйвер** | физический C++-объект, управляемый behavior |
| **лифт** | режим движка, привязанный к `EnterCenter` города |
| **устройство** | прикрепляемый предмет/device с energy/cooldown/ammo |
| **табутаск** | legacy-запись квеста/задачи и хуки |
| **мост решений** | скалярный fallback C++ ↔ Lua правил |
| **shadow-режим** | скрипты работают, команды проверяются, но не применяются |
| **ext types** | включённый по умолчанию режим реестра типов, публикующий типы и загружающий паки; `--ext-types=off` отключает его |

## 13. Политика версий

- `vangers.api.version` меняется при ломающих изменениях API.
- Новые функции/поля/события не повышают версию.
- Удаления, переименования, изменение смысла аргументов или sync/async
  повышают версию.
- `vangers.api.engine_version` информационна.
- Тексты ошибок — диагностика, не контракт.
- Опциональные модули отсутствуют, а не заменяются заглушками.
- Сохранения несут хеши каталога/паков; смена набора паков меняет контракт
  сохранения.
- Версии Lua-типов сохраняются в `VSO2`; изменённая версия принимается в
  recovery-режиме с предупреждением.
