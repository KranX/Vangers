# Пример: `turret` (side-мод)

Мод не регистрирует режим. Он добавляет сетевой объект, который игрок
может развернуть в мире, и обновляет его свойства.

## Манифест

```toml
schema = 2
name = "turret"
version = "1.0.0"
api = 2
requires = ["content", "net.objects", "world.read"]
dependencies = []
```

`content` нужен для модели `BtrEng`, `net.objects` — для создания и
обновления записи, `world.read` — для `local_player()`.

## `mod_schema`

```lua
local mod = ...

function mod:init(mod_schema)
	local turret_type = mod_schema:add_object_type("turret:turret", {
		visible_to = "everyone",
		properties = {
			angle = {
				type = "int",
				min = 0,
				max = 4095,
				required = true,
			},
			speed = {
				type = "int",
				min = 1,
				max = 1000,
			},
		},
	})
end
```

`angle` обязателен: без него турель не может быть создана. `speed`
опционален; если не задан, сервер заполнит `0`, поэтому в `create` мы
всегда передаём `100`.

`visible_to = "everyone"` позволяет владельцу видеть и удалять турель
после смены мира. Рендер всё равно проверяет `world_id`.

## Поведение

```lua
function mod:start(ctx)
	local turret_type = mod:register_object_type("turret:turret")

	turret_type:set_model("BtrEng")
	turret_type:set_height(0)
	turret_type:set_scale(2.2)
	turret_type:set_label("Turret")

	turret_type:on_create(function(ctx, object)
		ctx.log("turret created", object:id())
	end)

	turret_type:on_tick(function(ctx, object, dt_ms)
		local status = ctx.net.status()
		if not status.connected then
			return
		end
		if object:station_id() ~= status.station_id then
			return
		end
		if not object:can_update() then
			return
		end

		local angle = object:get("angle")
		local speed = object:get("speed")
		object:set("angle", (angle + speed) % 4096)
	end)

	turret_type:on_destroy(function(ctx, object, reason)
		ctx.log("turret removed", object:id(), reason)
	end)

	function mod.deploy(player)
		local status = ctx.net.status()
		if not status.connected then
			return nil, {
				code = "not_connected",
				message = "turret requires a multiplayer session",
			}
		end

		player = player or ctx.world.local_player()
		if player == nil then
			return nil, {
				code = "no_player",
				message = "local player is not in a world",
			}
		end

		local turret_creation, creation_error = ctx.net.objects.create(turret_type, {
			world_id = player:world_id(),
			x = player:x(),
			y = player:y(),
			radius = 64,
			properties = {
				angle = 0,
				speed = 100,
			},
			view = {
				model = "BtrEng",
				height = 0,
				scale = 2.2,
				label = "Turret",
			},
		})

		if turret_creation == nil then
			return nil, creation_error
		end

		turret_creation:on_created(function(object)
			ctx.log("turret deployed", object:id())
		end)

		turret_creation:on_rejected(function(error)
			ctx.log("turret rejected", error.code, error.message)
		end)

		return turret_creation
	end
end

return mod
```

## Разбор

### Почему нет `register_multiplayer_mode`

Side-мод не владеет правилами матча. Он использует default access
активного режима:

- под `owner` игрок может создать и обновлять свою турель;
- под `host` create будет отклонён, если режим не объявил слот
  `turret`;
- под `everyone` турель может обновлять любой.

Это ожидаемо: политика принадлежит режиму, а не side-моду.

### Почему `station_id`

`object:station_id()` — станция-владелец записи. `owner` в `access` —
это игрок, который владеет объектом; это разные понятия, поэтому у них
разные имена.

### Почему `can_update`

`on_tick` выполняется на каждом клиенте. Без проверки каждый клиент
пытался бы обновить чужую турель и получал `not_authorized`.
`can_update()` — локальная оптимистичная проверка; сервер всё равно
проверит ещё раз.

### Почему `speed` не `dt_ms`

`dt_ms` — время тика. Скорость — игровое свойство. Не смешивайте
единицы: `angle` в шагах `0..4095`, `speed` в шагах за тик, `dt_ms` в
миллисекундах.

## Проверка

```text
vangers mod validate mods/turret
vangers mod schema mods/turret
```

Ожидаемый dump:

```toml
schema = 2
name = "turret"
version = "1.0.0"
api = 2
requires = ["content", "net.objects", "world.read"]
dependencies = []

[[object_types]]
name = "turret:turret"
version = 1
visible_to = "everyone"

[[object_types.properties]]
name = "angle"
type = "int"
min = 0
max = 4095
required = true

[[object_types.properties]]
name = "speed"
type = "int"
min = 1
max = 1000
```

## Что можно добавить

- `fireball` объект с `owner_station` и `angle`;
- `mod.undeploy()` с `object:delete()`;
- `ctx.input.new_queue("deploy")` для клавиши;
- `ctx.audio.request` на выстрел;
- `ctx.fx.request` на попадание.

Каждое добавление начинается с `mod_schema`: свойство, слот,
`visible_to`. Только потом — поведение.
