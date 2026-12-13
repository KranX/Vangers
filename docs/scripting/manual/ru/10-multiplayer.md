# 10. Моды для мультиплеера

Эта глава — практическое руководство по запуску Lua-геймплея в сетевой игре.
Она описывает scripted-режимы и side-моды, построенные на реплицируемых
сущностях.

Подробный справочник по хешам, форматам пакетов, authority и реализации
ретранслятора находится в [`../../network-mods.md`](../../network-mods.md).
Серверная сторона описана в репозитории `vangers-srv` в каталоге `docs/`.

## 1. Что умеет мод для мультиплеера

Мод для мультиплеера — это обычный мод: каталог
`<script-root>/mods/<name>/` с `mod.toml`, entry-модулем и необязательными
content-паками. Меняется только место хранения долговечного состояния.

| Задача | Где хранится |
| --- | --- |
| Правила, подсчёт очков, таймеры, решения о показе | Lua-модуль |
| Общие объекты мира (зона, чекпоинт, таймер) | реплицируемая сущность |
| Прогресс/очки игрока | реплицируемая сущность, принадлежащая игроку |
| Итог и победитель | реплицируемая сущность |
| Локальная анимация, HUD, цель компаса | Lua-переменные и вызовы `vangers.mode` |

Сервер хранит, проверяет и ретранслирует сущности. Он не выполняет Lua и не
решает, кто победил.

Есть две формы:

- **scripted-режим** — content-режим с `kind = "scripted"` и Lua-модулем,
  зарегистрированным через `vangers.mode.register`;
- **side-мод** — мод, который не регистрирует режим и работает рядом с любым
  активным режимом.

Обе формы используют один и тот же канал сущностей `vangers.net`.

## 2. Что должно совпадать

- Сервер должен поддерживать `VANGERS-MODS/1`, `VANGERS-GAMECONFIG/3` и
  `VANGERS-ENTITIES/3`.
- На каждом клиенте должны стоять **одни и те же файлы модов**. Манифест
  хеширует весь каталог мода, включая Lua-файлы, TOML-паки и README.
- Типы мода должны быть объявлены в content-паке со схемой состояния.
- Scripted-режим должен быть выбран при конфигурации игры.
- Side-моду нужна сетевая игра; в одиночной игре он должен ничего не делать.

Если манифест, реестр типов сущностей или типизированная конфигурация игры
отличаются, клиент отказывается подключаться с понятной ошибкой.

## 3. Объявление реплицируемых типов

Добавьте схему состояния объектному типу:

```toml
[[objects]]
name = "example:beacon"
version = 1
model = "Teleport"

[[objects.state]]
name = "role"
type = "text"
max_length = 16
required = true
opaque = true

[[objects.state]]
name = "visibility"
type = "text"
max_length = 16
opaque = true

[[objects.state]]
name = "counter"
type = "int"
min = 0
max = 1000000
```

Правила:

- каждому реплицируемому типу нужна схема; пустая схема сохраняет общие
  лимиты, но не проверяет объявленные поля;
- поля с `required` обязательны и в create, и в update;
- `opaque` проверяет тип значения, но не диапазон;
- схема входит в `content_hash` типа, поэтому менять её нужно на всех
  клиентах одинаково;
- храните `role` в состоянии, если режим использует authority-правила.

Два имени полей имеют специальное значение:

- `visibility` — `world` (по умолчанию), `owner`, `team` или `global`;
- `team` — `0..31`; по умолчанию берётся цвет корпуса владельца.

## 4. Scripted-режим

### 4.1 Объявление контента

```toml
[[game_modes]]
name = "example:hot_zone"
title = "Hot Zone"
version = 1
kind = "scripted"
win_condition = "scripted"
role_field = "role"
authority = "self"

[game_modes.presentation]
start_message = "Hot Zone: hold the center to score"

[game_modes.presentation.finish]
message = "Hot Zone secured"
action = "network_end"

[[game_modes.authority_rules]]
role = "zone"
create = "host"
update = "host"
delete = "host"

[[game_modes.authority_rules]]
role = "score"
create = "self"
update = "self"
delete = "self"

[[game_modes.authority_rules]]
role = "result"
create = "host"
update = "shared"
delete = "host"

[[game_modes.fields]]
name = "target_ms"
type = "int"
default = 30000
```

`kind = "checkpoint_race"` и `kind = "timed_race"` — встроенные C++-драйверы.
Новые виды правил используют `kind = "scripted"`; новый C++-драйвер не нужен.

### 4.2 Регистрация в Lua

```lua
local handlers = {}

function handlers.on_start(ctx)
  -- этот клиент активировал режим
end

function handlers.on_host_start(ctx)
  -- этот клиент является или стал хостом
end

function handlers.on_tick(ctx)
  -- каждый тик, после событий сущностей, до pre_tick
end

function handlers.on_finish(ctx)
  vangers.log("finished", ctx.reason)
end

vangers.mode.register("example:hot_zone", handlers)
```

Контекст содержит `active`, `host`, `name`, `kind`, `world`, `world_name`,
`map_size_x`, `map_size_y`, `station`, `tick`, `now_ms`, `role_field`,
`finished`, `reason` и `config`.

`config` содержит типизированные поля режима. Зарезервированные поля authority
и схемы в него не попадают.

### 4.3 Хост и игроки

Хост — это клиент, который сконфигурировал игру. Он создаёт общие объекты
мира:

```lua
if ctx.host and not find_first({ type = ZONE_TYPE, limit = 1 }) then
  vangers.net.create({
    type = ZONE_TYPE,
    world = ctx.world,
    x = 1500,
    y = ctx.map_size_y - 1000,
    radius = 500,
    state = {
      mode = ctx.name,
      role = "zone",
      visibility = "global",
      z = 128,
      model = "Teleport",
      label = "Hot Zone",
    },
  })
end
```

Каждый игрок создаёт свою запись прогресса:

```lua
vangers.net.create({
  type = SCORE_TYPE,
  world = ctx.world,
  state = {
    mode = ctx.name,
    role = "score",
    visibility = "global",
    station = ctx.station,
    hold_ms = 0,
    target_ms = 30000,
  },
})
```

При видимости `global` хост может читать записи всех игроков; запись `owner`
остаётся приватной. Обновлять чужую self-запись хост не может. Это намеренное
разделение.

### 4.4 Завершение

`vangers.mode.finish(reason)` — локальный запрос на показ завершения. Он не
завершает игру на сервере. Сначала реплицируйте результат:

```lua
vangers.net.update({
  id = result.id,
  state = { finished = 1, winner = best_station },
})
```

Затем каждый клиент читает результат, показывает победителя и через короткую
задержку завершает режим локально. Храните победителя как id станции, а не
как имя игрока.

## 5. Side-мод

Side-мод не регистрирует режим. Он использует события и канал сущностей:

```lua
local TURRET_TYPE = "turret:turret"

local function net_ready()
  return type(vangers.net) == "table"
    and type(vangers.net.station) == "function"
    and vangers.net.station() > 0
end

vangers.events.on("input.key", function(ev)
  if not ev.down or ev.is_repeat then return end
  if ev.scancode ~= 28 and ev.name ~= "Y" and ev.name ~= "y" then return end
  if not net_ready() then return end
  local player = vangers.game.player()
  if not player or not player.has_unit then return end
  vangers.net.create({
    type = TURRET_TYPE,
    world = vangers.net.world(),
    x = player.x + 160,
    y = player.y,
    radius = 48,
    state = {
      role = "turret",
      visibility = "global",
      z = 0,
      model = "BtrEng",
      scale_percent = 220,
    },
  })
end)
```

Правила для side-модов:

1. Проверяйте `vangers.net.station() > 0`; в одиночной игре ничего не делайте.
2. Используйте свои типы и роли с namespace мода.
3. Не вызывайте `vangers.mode.register`.
4. Используйте `world.tick`/`input.key`; не рассчитывайте на контекст режима.
5. Владелец обновляет свои объекты; остальные клиенты только читают и
   симулируют.
6. Убирайте объекты при смене мира, смерти или повторном спавне.
7. Ограничивайте количество активных записей.

Роли side-мода используют authority по умолчанию из активного режима. При
`authority = "self"` игрок может создать и владеть своей турелью. Режим с
host-only значением по умолчанию отклонит её, если не объявит правило для ролей
турели.

## 6. Authority и видимость

| Authority | Create | Update | Delete |
| --- | --- | --- | --- |
| `self` | любой игрок; создатель становится владельцем | только владелец | только владелец |
| `host` | только хост, сконфигурировавший игру | только хост | только хост |
| `shared` | любой игрок | любой игрок | любой игрок |

Режим объявляет значение по умолчанию и правила для ролей. Сервер проверяет
их; клиент проверяет их до отправки.

| Видимость | Кто получает | Между мирами |
| --- | --- | --- |
| `world` | игроки в мире сущности | нет |
| `owner` | станция-владелец | да |
| `team` | игроки той же команды | да |
| `global` | все игроки | да |

`global` — не указание для рендера. Рендер рисует только записи, у которых
`world` совпадает с текущим миром. Проверяйте `entity.world` перед отрисовкой
и локальными эффектами.

## 7. Смена хоста

Если TCP-соединение хоста обрывается, сервер держит игрока 60 секунд для
восстановления. Переподключение возвращает ту же станцию и роль хоста. Когда
окно истекает, сервер повышает первого оставшегося игрока в мире и отправляет
`HOST_CHANGED`.

Новый хост получает `ctx.host == true`, и вызывается `on_host_start`. Он
должен продолжить игру по реплицированным сущностям:

- зона/маршрут;
- прогресс каждого игрока;
- таймер;
- результат.

Не восстанавливайте историю из Lua-переменных. У нового хоста может не быть
локального состояния старого.

Полезный приём — запись результата с `update = "shared"`: любой выживший
клиент сможет зафиксировать итог, если хост перестал тикать. Запись результата
создаёт хост, а shared-политика разрешает выжившему записать победителя.

## 8. Краткий справочник API сущностей

```lua
vangers.net.entities(filter)  -- массив таблиц сущностей
vangers.net.get(id)           -- таблица сущности или nil
vangers.net.create(request)   -- true, error?  (в очередь)
vangers.net.update(request)   -- true, error?  (в очередь)
vangers.net.delete(id)        -- true, error?  (в очередь)
vangers.net.station()         -- локальная станция или -1
vangers.net.world()           -- текущий мир или -1
vangers.net.map_size()        -- ширина, высота
```

Поля сущности: `id`, `type`, `version`, `owner`, `world`, `x`, `y`, `radius`,
`revision`, `state`.

Фильтры: `id`, `type`, `owner`, `world`, `role`, `state`, `limit`. Фильтр типа
принимает и `mod:leaf`, и `mod:category/leaf`.

Create по умолчанию берёт версию типа из закрытого реестра, мир — текущий,
позицию и радиус — нулевые. Update поддерживает частичное состояние,
необязательные `x`/`y` (только вместе) и необязательный `radius`. Delete
проверяет authority удаления для сохранённой роли.

События: `entity_created`, `entity_updated`, `entity_removed`; доставляются до
хуков режима и `pre_tick`. В них есть `id`, `type`, `version`, `owner`,
`world` и `revision`; состояние читайте через `vangers.net.get(id)`.

`true` означает «поставлено в очередь», а не «создано». Настоящий id приходит
в `entity_created` или в следующем запросе. Ошибки локальной проверки пишутся
в лог; это не `command.result`.

## 9. Проверка

Автоматические тесты:

```sh
ctest --test-dir build -R "script_live_session|script_game_mode|network_" \
  --output-on-failure
```

В репозитории сервера есть двухклиентный acceptance-тест snake и unit-тесты
манифестов, реестров типов, authority, видимости, смены хоста и очистки.

Ручной чек-лист на двух клиентах:

1. Запустите сервер и два клиента с одинаковыми модами.
2. Клиент A создаёт и конфигурирует игру; клиент B подключается.
3. Оба проходят проверки манифеста, реестра типов и конфигурации игры.
4. Войдите в мир и проверьте снапшот сущностей.
5. Host-only create от B отклоняется.
6. Self-обновление прогресса от B доходит до A.
7. Убейте A; после окна восстановления B становится хостом и создаёт
   недостающие сущности.
8. B фиксирует общий результат.
9. Смените мир; `global`-записи выживают, рендер остаётся в пределах мира.
10. Разверните объект side-мода; оба клиента его видят, обновляет только
    владелец.

## 10. Диагностика

| Симптом | Вероятная причина |
| --- | --- |
| `server does not support mod entities` | на сервере нет `VANGERS-ENTITIES/3` |
| `different mod manifest` | файлы модов отличаются |
| `different entity type registry` | отличаются схема/модель/behavior/content hash типа |
| `game mode is not installed` | у клиента нет пака режима |
| `different game configuration` | отличаются поля режима, authority или schema hash |
| create вернул true, но сущности нет | отклонение по authority, миру или схеме; смотрите логи |
| `entity not found` при update | create ещё не пришёл или сущность удалена |
| host-only create отклонён | этот клиент не является хостом-конфигуратором |
| обновление прогресса отклонено | self-роль, но не владелец |
| global-запись не рисуется | рендер рисует только текущий мир |

## 11. Лимиты

| Лимит | Значение |
| --- | --- |
| Типов сущностей на игру | 256 |
| Живых сущностей на игру | 4096 |
| Полей состояния сущности | 64 |
| Полей схемы типа | 64 |
| Имя типа/поля | 96 байт |
| Текстовое поле | 256 байт |
| Очередь create/update/delete за тик | по 32 |
| Событий сущностей за тик | 256 |
| Полей типизированной конфигурации | 64 |
| Записей манифеста модов | 64 |

## 12. Правила проектирования

- Сервер — ретранслятор; долговечные правила должны жить в реплицируемых
  сущностях.
- Хост — это роль, а не сервер. Он может исчезнуть.
- Храните победителя как id станции.
- Ограничивайте количество записей и убирайте их.
- Не перезаписывайте чужую self-запись.
- Считайте `true` значением «в очереди» и следите за событиями/логами.
- Реплицируйте только то, что нужно другим клиентам.
- Проверяйте на одинаковых файлах модов, затем убивайте хоста.
