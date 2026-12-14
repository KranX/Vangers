# 08. Кулинарная книга и диагностика

Эта глава содержит готовые рецепты. Все фрагменты предполагают включённый
live-мост (это режим по умолчанию). Рецепты, добавляющие типы или использующие
`vangers.content.types`, также предполагают включённые ext types (по умолчанию) и
обнаруженный или заданный data root.

## 1. Наблюдать за игроком каждый тик

```lua
-- scripts/live/init.lua
vangers.events.on("world.tick", function(ev)
	local player = vangers.world.player()
	if not player then
		return
	end
	vangers.log("tick", ev.tick,
		"world", player.world,
		"town", player.town,
		"credits", player.credits,
		"armor", player.armor,
		"energy", player.energy)
end)
```

## 2. Логировать каждого актёра раз в тик

```lua
vangers.events.on("entity.tick", function(ev)
	local actor = vangers.world.get(ev.entity.index)
	if actor then
		vangers.log(actor.id, actor.kind, actor.world, actor.town,
			actor.x, actor.y, actor.credits)
	end
end)
```

Не считайте `vangers.world.get(1)` «игроком»; id локальны для процесса и не
стабильны. Используйте `vangers.world.player()` или `kind == "player"`.

## 3. Купить предмет при открытом магазине

```lua
vangers.events.on("world.tick", function()
	local shop = vangers.world.shop()
	if not shop.open then
		return
	end

	local player = vangers.world.player()
	if not player then
		return
	end

	local ok, err = vangers.world.command.buy(player.id, "RUBBOX", 1)
	if not ok then
		vangers.log("buy queue failed", err)
	end
end)
```

Экран магазина должен быть открыт, потому что legacy-магазин вычисляет
финальные цены и готовит списки ActInt именно там. Поставленная покупка
применяется после `post_tick`; проверьте `vangers.world.command.results()` на
следующем тике.

## 4. Продать предмет при открытом магазине

```lua
vangers.events.on("world.tick", function()
	local shop = vangers.world.shop()
	if not shop.open then
		return
	end
	local player = vangers.world.player()
	if not player then
		return
	end
	local ok, err = vangers.world.command.sell(player.id, "RUBBOX", 1)
	if not ok then
		vangers.log("sell queue failed", err)
	end
end)
```

## 5. Добавить и удалить предметы вне магазина

```lua
local player = vangers.world.player()
if player then
	vangers.world.command.add_item(player.id, "RUBBOX", 2)
	vangers.world.command.remove_item(player.id, "RUBBOX", 1)
end
```

Обе команды отклоняются при открытом магазине игрока. Следующие результаты
покажут `live inventory is full`, `unknown item` или `does not own enough
items`.

## 6. Добавить товар в магазин через TOML

`mods/example/content/types.toml`:

```toml
[[items]]
name = "example:corn"
type = 500
status = 5          # товар
size = 1
count = 2
steeler_full = 4    # существующий тип иконки actint
steeler_empty = 2
param1 = 7
param2 = 9
shop = "Podish"     # или "all"
price = 120
sell_price = 40
```

Требования:

- `status` обязателен для live-предмета;
- `steeler_full`/`steeler_empty` должны переиспользовать существующий тип
  иконки; 0 выделяет свободное steler-значение;
- `shop` — существующий город или `"all"`;
- пак должен загрузиться до закрытия реестра типов.

Проверка:

```lua
vangers.log(vangers.content.types.exists("item", "example:corn"))
local shop = vangers.world.shop()
if shop.open then
	for _, item in ipairs(shop.items) do
		if item.name == "example:corn" then
			vangers.log("corn price", item.price, item.sell_price)
		end
	end
end
```

## 7. Добавить мех

```toml
[[mechs]]
name = "example:runner"
model = "OxidizeMonk" # существующая модель game.lst
type = 1              # лёгкий
category = 0          # основной
price = 1200
sell_price = 400
box = [4, 4, 4, 4]
max_speed = 80
max_armor = 50
max_energy = 60
max_oxigen = 60
```

Основные/raffa-мехи вставляются до распределения магазинов; базовые индексы
остаются стабильными. Конструкторы (`category = 2`) добавляются в группу
конструкторов. `model` обязателен и должен быть существующей моделью, а не
новым ассетом.

## 8. Добавить мир, город и проход

```toml
[[worlds]]
name = "example:newworld"
add = true
template = "Necross"
x_power = 9
y_power = 12

[[towns]]
name = "example:newtown"
template = "Podish"
world = "example:newworld"
x = 500
y = 600

[[passages]]
name = "example:gate"
from = "Necross"
to = "example:newworld"
x = 1024
y = 1024
```

Правила:

- новый мир должен использовать пространство имён мода;
- `template` копирует размер/свет; явные `x_power`/`y_power` перекрывают;
- новые города клонируют магазин/торговлю/предметы и банч шаблона;
- координаты источника прохода должны быть внутри мира `from`;
- extra-world сохранения переключаются на широкие массивы версии 15.

## 9. Добавить дверь

```toml
[[engines]]
name = "example:door"
version = 1
model = "vxod10"       # имя mobile-location data.vot
mode = "door"
radius = 64
height = 128
open_time = 2
close_time = 2
active_phase = 1
deactive_phase = 0
sound = 4
lock = 0
behavior = "mods/example/behaviors/door"
```

`behaviors/door.lua`:

```lua
return {
	touch = function(ctx, other)
		vangers.log("door touch", ctx.id, other.id)
	end,
	tick = function(ctx) end,
}
```

Спавн:

```lua
local player = vangers.world.player()
vangers.world.command.spawn_lua("engine", "example:door",
	player.x + 100, player.y, 0)
```

Без `model` тип — обычный объём касания; с `model` создаётся полноценный
`ScriptedEngine` с состоянием двери и анимацией.

## 10. Добавить циклический движок

```toml
[[engines]]
name = "example:fan"
version = 1
model = "some_mobile_location"
mode = "cyclic"
open_time = 3
close_time = 2
active_phase = 2
deactive_phase = 0
behavior = "mods/example/behaviors/door"
```

`mode = "cyclic"` зацикливает открытие/закрытие с заданными секундами.
`open_time`/`close_time` переводятся в тики как
`round(seconds * 30 * GAME_TIME_COEFF)`.

## 11. Добавить лифт

```toml
[[engines]]
name = "example:lift"
version = 1
mode = "elevator"
town = "Podish"     # существующий город в текущем мире
radius = 96
height = 200
close_time = 2
active_phase = 0
deactive_phase = 0
sound = 4
behavior = "mods/example/behaviors/lift"
```

Лифт:

- привязывается к существующему `EnterCenter` города;
- создаёт триггерный сенсор `ESCAVE`/`SPOT`;
- использует legacy-телепорт `ExternalSensor`/`ExternalMode`;
- требует город в текущем мире с загруженным enter center;
- может не иметь `model`; с моделью анимируется между фазами.

Тест: спавните рядом с игроком, войдите в триггер и проверьте смену города
через обычный переход. Слой скриптов не телепортирует игрока напрямую.

## 12. Добавить сенсор-ловушку

```toml
[[sensors]]
name = "example:tripwire"
version = 1
radius = 48
height = 96
behavior = "mods/example/behaviors/tripwire"
```

```lua
return {
	touch = function(ctx, other)
		vangers.log("tripwire", ctx.id, other.id, other.type)
		-- при необходимости поставьте команду; она применится после post_tick
	end,
}
```

Спавн:

```lua
vangers.world.command.spawn_lua("sensor", "example:tripwire",
	player.x + 150, player.y, 0)
```

## 13. Добавить тип пули

```toml
[[bullets]]
name = "example:rocket"
version = 1
template = "rocket"
behavior = "mods/example/behaviors/rocket"
```

```lua
return {
	spawn = function(ctx) vangers.log("rocket", ctx.id) end,
	tick = function(ctx) end,
	destroy = function(ctx) vangers.log("rocket gone", ctx.id) end,
}
```

```lua
vangers.world.command.spawn_lua("bullet", "example:rocket",
	player.x, player.y, player.z or 0)
```

Снаряд нацелен на активного игрока. Без `template` тип остаётся headless.

## 14. Добавить устройство с прототипом предмета

```toml
[[items]]
name = "example:tool_item"
type = 700
status = 3          # устройство
size = 1
count = 1
steeler_full = 4
steeler_empty = 2
shop = "Podish"
price = 250
sell_price = 80

[[devices]]
name = "example:tool"
version = 1
template = "SomeBaseDevice" # существующее имя device.lst
item = "example:tool_item"
energy = 1
cooldown = 2
ammo = 20
behavior = "mods/example/behaviors/tool"
```

```lua
return {
	device_in = function(ctx) vangers.log("in", ctx.owner_id, ctx.slot) end,
	device_active = function(ctx) vangers.log("active") end,
	device_quant = function(ctx)
		vangers.log("tick", ctx.ammo, ctx.cooldown)
	end,
	device_empty = function(ctx) vangers.log("empty") end,
	device_deactive = function(ctx) vangers.log("off") end,
	device_out = function(ctx) vangers.log("out") end,
}
```

Жизненный цикл:

```lua
vangers.world.command.add_item(player.id, "example:tool_item", 1)
vangers.world.command.attach_device(player.id, "example:tool_item", 0)
vangers.world.command.detach_device(player.id, "example:tool_item")
```

C++ проверяет `energy`/`cooldown`/`ammo` до `device_quant`. `device_in` очищает
id store и сбрасывает cooldown/empty; предмет инвентаря становится источником
сохранения.

## 15. Добавить оффер табутаска и условие завершения

```toml
[[tabutasks]]
name = "example:scan"
town = "Podish"
target = "item"
work = "example:scan" # -> example:tabutask_work/scan
cash = 50
luck = 5
cycle = 60
items = ["TEST_GUN"]
counts = [1]
```

```lua
vangers.tabutask.condition("example:tabutask_work/scan", function(task)
	return task.real[1] >= task.required[1]
end)

vangers.tabutask.on("resolve", "example:tabutask_work/scan", function(task)
	vangers.log("resolved", task.id, task.resolution)
end)
```

Требования: ext types включены (по умолчанию); у города оффера должна быть
базовая группа задач; предметы задач должны существовать на момент загрузки
пака; условия выполняются раз в тик на активную задачу, не более 32 вызовов/тик
и 64 обработчиков.

## 16. Добавить сообщение мира, музыку и звук

```toml
[[messages]]
name = "example:warning"
type = 7
lines = [
  { time = 60, color = 175, en = "Example warning", ru = "Пример" },
]

[[music]]
name = "example:theme"
file = "resource/music/example.ogg"

[[sounds]]
name = "example:beep"
file = "resource/sound/example.wav"
```

```lua
vangers.audio.play_music("example:theme")
vangers.audio.request("example:beep", 0)
```

Музыка — `.ogg`; звук — `.wav`; пути относительные и безопасные.

## 17. Добавить метку и действие UI

`scripts/ui/text.lua`:

```lua
en = { example = { title = "Example", ok = "OK" } },
ru = { example = { title = "Пример", ok = "OK" } },
```

`scripts/ui/screens/example.lua`:

```lua
return {
	actions = {
		confirm = function(payload) return { accepted = true } end,
		back = function() return {} end,
	},
}
```

`scripts/ui/layouts/example.lua`:

```lua
return [[
name = "example"
width = 800
height = 600

[[widgets]]
id = "title"
kind = "label"
x = 300
y = 40
w = 200
h = 40
text = "example.title"

[[widgets]]
id = "ok"
kind = "button"
x = 350
y = 300
w = 100
h = 40
text = "example.ok"
action = "confirm"
]]
```

Добавьте `example` в `ui.screens`, добавьте переходы и C++ путь
`StartExample`/`QuantExample`, если экран должен рисоваться в игре. Без C++
пути модель тестируема только headless.

## 18. Версионировать и мигрировать сохранённые данные

```lua
vangers.api.require("core/save_schema")

vangers.save.schema("example.progress", 2)

vangers.save.migrate("example.progress", 1, function(old)
	return {
		step = old.step or 1,
		visited = old.visited or {},
	}
end)

local progress = vangers.save.get_versioned(
	"example.progress", 2, { step = 1, visited = {} })

progress.step = progress.step + 1
vangers.save.set_versioned("example.progress", 2, progress)
```

Миграции выполняются при чтении, по одной версии за callback. Не храните
функции и живые объекты.

## 19. Именованный таймер, переживающий сохранение

```lua
local id = vangers.timer.every(300, function()
	local player = vangers.world.player()
	if player then
		vangers.log("periodic", player.world)
	end
end, "example.periodic")
```

Имя — постоянная идентичность. Id локален для VM; не сохраняйте его.

## 20. Диагностика подозрительного callback-а

```lua
vangers.api.require("core/diagnostics")

local profile = vangers.diagnostics.profile
profile("example.tick", function()
	vangers.events.on("world.tick", function()
		-- тело callback-а
	end)
end)

vangers.log(vangers.diagnostics.report())
```

`profile` измеряет вызовы/инструкции и пробрасывает ошибки. `report`
детерминированно сортирован.

## 21. Headless-сценарий

```lua
-- scripts/headless/example.lua
vangers.events.on("world.tick", function(ev)
	local entities = vangers.world.entities()
	if #entities == 0 then
		return
	end
	local actor = entities[1]
	if ev.tick == 1 then
		vangers.world.move(actor.index, actor.generation, 10, 20)
		vangers.world.add_item(actor.index, actor.generation, "RUBBOX", 1)
	end
end)
```

Хост должен вызвать `HeadlessWorld::Tick`; таймеры требуют `ScriptHost::Tick`
или `ScriptEngine::UpdateTimers`.

## 22. Безопасный hot reload

```lua
-- live/init.lua
vangers.rules = vangers.rules or {}
vangers.mods = vangers.mods or {}
vangers.mods.example = vangers.mods.example or {}

vangers.events.on("world.tick", function(ev)
	-- регистрируется заново при каждом reload; не храните внешние callback-и
end, "example.tick")
```

`vangers.world.reload()` очищает подписки/таймеры и повторно выполняет модули.
Именованные таймеры/подписки принимают сохранённые расписания/метаданные. Не
держите ссылки на старые замыкания.

## 23. Диагностика проблем

| Симптом | Вероятная причина | Решение |
| --- | --- | --- |
| `vangers.world` равен `nil` | скриптинг выключен (`--scripting=off`), shadow-инициализация упала или entry point не загрузился | уберите `--scripting=off`; смотрите stderr на `live scripting init failed` |
| `vangers.content.data` равен `nil` | data root не обнаружен/не задан или загрузка упала | задайте валидный `VANGERS_LIVE_DATA_ROOT`; проверьте `.prm` |
| `vangers.content.types` равен `nil` | ext types выключены (`--ext-types=off`) или нет data root | включите ext types (по умолчанию) и задайте data root |
| мод не загрузился | нет `entry`, имя не совпадает с каталогом, упала зависимость | проверьте `mod.toml`, имя каталога, `depends`, лог |
| content-пак пропущен | кривой TOML, неизвестная секция, дубль типа, отсутствующая зависимость | прочитайте предупреждение; исправьте пак; частичных типов не остаётся |
| `unknown lua type` | тип не зарегистрирован, нет behavior, реестр закрыт слишком рано | проверьте, что ext types включены, порядок паков, behavior-модуль |
| `lua runtime is unavailable` | behavior-модуль категории упал | исправьте все behavior-модули категории; одна ошибка отключает runtime |
| `mod lacks the object.spawn capability` | у content-пака нет capability | добавьте `"object.spawn"`/`"effect.spawn"` в `capabilities` |
| `unknown base bullet template` | `template` не базовая пуля | используйте существующее семейство |
| `unknown base device template` | `template` не базовое устройство | используйте существующее имя `device.lst` |
| `lua elevator town has no enter center` | у города нет загруженного `EnterCenter` (не тот мир/не live) | используйте город текущего мира; спавните после загрузки мира |
| `lua elevator town is not in the current world` | цель лифта в другом мире | перенесите определение в текущий мир |
| `live inventory is full` | превышена ёмкость коробки меха | освободите место или возьмите мех больше |
| `unknown item` | имени нет в `uvsItemTable` | проверьте написание/status/загрузку пака |
| `close the live shop before editing items` | add/remove/drop/use при открытом магазине | закройте магазин или используйте `buy`/`sell` |
| `shop is not open` / сделка отклонена | экран магазина не подготовлен | откройте магазин; проверьте `vangers.world.shop().open` |
| `script domain is disabled` | `--script-domain` исключает команду | включите домен или уберите фильтр |
| `live commands are disabled in shadow mode` | запущен `--scripting=shadow` | используйте `--scripting=on` |
| `type registry is sealed` | регистрация после старта | регистрируйте из `live/init.lua`, модуля плана или entry-мода |
| `table is read-only` | запись в `vangers.content.data` | скопируйте таблицу; данные неизменяемы |
| `module cycle` | циклический `vangers.api.require` | разорвите цикл |
| `script instruction budget exceeded` | callback слишком тяжёлый | разбейте работу по тикам; уменьшите циклы |
| метка UI пропала | ключа нет в `en`/`ru` | добавьте оба ключа; `renderer.text` вызывает ошибку |
| кнопка UI ничего не делает | действие не зарегистрировано в модуле экрана | добавьте действие в `scripts/ui/screens/<name>.lua` |
| layout не рисуется | у экрана нет C++ пути `Start`/`Quant` | добавьте путь рендера; модель layout-а сама по себе headless |
| сохранение отклонено после смены мода | другие хеши паков/каталога | загружайте с тем же набором паков; создайте новое сохранение |
| сохранение отклонено без футера | item-моды загружены со старым сохранением | создайте новое сохранение с теми же паками |
| `live module failed` | модуль упал при загрузке | прочитайте лог; исправьте модуль; остальные продолжают |
| `mod dependency cycle` | цикл в `depends` | уберите цикл |
| `manifest_unknown_key` | старый ключ манифеста `trusted`, `entry`, `capabilities` | используйте ключи schema 2 `mod.toml`; trust — политика хоста, а не поле манифеста |
| `engine model must be a safe name` | model содержит `/`, `\`, `..`, `:` | используйте простое имя `.vot`/`game.lst` |
| `engine mode is out of range` | неверный mode | используйте `door`, `cyclic` или `elevator` |
| `device rules are out of range` | energy/cooldown/ammo вне лимитов | проверьте диапазоны в главе 05 |
| `type version mismatch` | версия типа в паке изменилась | recovery принимает с предупреждением; держите версии стабильными |
| `unknown lua type` при загрузке | тип удалён из набора паков | верните тип или примите отбрасывание сущности |
| `duplicate actor id` / ошибка тика | проблема снапшота моста | проверьте дубли live id; после ошибки скриптинг отключается |

## 24. Чек-лист отладки

1. Убедитесь, что скриптинг и ext types включены (оба по умолчанию), а data root
   обнаружен или задан.
2. Проверьте stderr на `live scripting init failed`, `live module failed`,
   `live command rejected`, предупреждения паков и ошибки behavior.
3. Залогируйте `vangers.api.version`, `vangers.content.types.sealed()`,
   `content_hash()`.
4. Проверьте `vangers.content.types.exists(category, name)` перед спавном.
5. Логируйте полную запись следующего `command.results()`, а не только `ok`.
6. Убедитесь, что у актёра есть живой юнит, перед движением/устройствами.
7. Убедитесь, что магазин открыт, перед торговлей.
8. Сохраните и загрузите один раз до релиза.
9. Запустите `--scripting=shadow`, чтобы поймать ошибки валидации команд без
   мутаций.
10. Запустите на чистом сохранении и с точным набором паков, который будет у
    игроков.

## 25. Предмет по клавише X с телепортом в B-Zone

`input.key` позволяет увидеть нажатие X, а `teleport` переносит игрока в
загруженный город из любого мира. Спавн использует `player.angle`, чтобы
поставить устройство перед мехосом:

```lua
vangers.events.on("input.key", function(ev)
	if not ev.down or ev.is_repeat or ev.name ~= "X" then
		return
	end
	local player = vangers.world.player()
	if not player or not player.has_unit then
		return
	end
	local radians = player.angle * (2 * math.pi / 4096)
	local x = math.floor(player.x + math.cos(radians) * 100)
	local y = math.floor(player.y + math.sin(radians) * 100)
	vangers.world.command.spawn_lua(
		"device",
		"example:bzone_beacon",
		x,
		y,
		0
	)
end)
```

`spawn_lua` принимает целые Lua-числа. `math.cos`/`math.sin` возвращают
float, поэтому нужен `math.floor`; дробная координата вызывает Lua-ошибку внутри
обёртки команды, а не возвращает `false`.

Для заспавненного устройства нужен тип `[[devices]]` с `template` и
необязательным `model`. Его behavior телепортирует при подборе:

```lua
local behavior = {}

function behavior.device_in(ctx)
	local player = vangers.world.player()
	if player and player.has_unit then
		vangers.world.command.teleport(player.id, "B-Zone")
	end
end

return behavior
```

`teleport` работает только для игрока, но доступен из любого мира. Цель в
другом мире достигается через legacy-переход `GO_NEW_WORLD`: броня и энергия
сохраняются, а обычный UI прибытия в B-Zone открывается, когда новый мир готов.
`results()` сообщает `applied`, когда переход принят, а не когда появился UI,
поэтому `travel` и опрос не нужны.

Если у цели нет загруженного магазина, используйте `enter_town`: он проходит
обычный многошаговый маршрут через проходы и стыкуется по прибытии.
