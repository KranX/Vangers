# Пример: `checkpoint_race` (встроенный драйвер)

Режим не пишет свой `on_tick`: драйвер `checkpoint_race` сам создаёт
чекпоинты, двигает прогресс и проверяет прохождение.

## Манифест

```toml
schema = 2
name = "example"
version = "1.0.0"
api = 2
requires = ["content", "multiplayer_mode"]
dependencies = []
```

`net.objects` и `world.read` не нужны: драйвер — host-side код. Мод
обращается только к `ctx.multiplayer_mode`. Если мод начнёт сам читать
объекты, он добавит соответствующие capability.

## `mod_schema`

```lua
local mod = ...

function mod:init(mod_schema)
	local checkpoint_type = mod_schema:add_object_type("example:snake_checkpoint", {
		visible_to = "everyone",
		properties = {
			index = {
				type = "int",
				min = 0,
				max = 63,
				required = true,
			},
		},
	})

	local progress_type = mod_schema:add_object_type("example:snake_progress", {
		visible_to = "owner",
		properties = {
			expected = {
				type = "int",
				min = -1,
				max = 63,
			},
		},
	})

	local mode = mod_schema:add_multiplayer_mode("example:snake", {
		default_access = "owner",
		object_types = {
			checkpoint = checkpoint_type,
			progress = progress_type,
		},
		access = {
			checkpoint = {
				create = "host",
				update = "host",
				delete = "host",
			},
			progress = {
				create = "owner",
				update = "owner",
				delete = "owner",
			},
		},
		settings = {
			checkpoints_number = {
				type = "int",
				min = 1,
				max = 64,
			},
		},
	})
end
```

Слоты `checkpoint` и `progress` обязательны: по ним драйвер находит
объекты. Настройка `checkpoints_number` тоже обязательна.

## Поведение

```lua
function mod:start(ctx)
	local mode = mod:register_multiplayer_mode("example:snake")
	mode:set_title("Snake")
	mode:set_setting_default("checkpoints_number", 9)

	local race = mode:use_checkpoint_race()
	race:set_pass_radius(48)
	race:set_spawn_radius(400)
	race:set_spawn_ring_slots(8)
	race:set_progress_field("expected")
	race:set_checkpoint_model("Teleport")
	race:set_checkpoint_scale(2.5)
	race:set_start_message("Grab the checkpoints")

	race:on_checkpoint(function(ctx, checkpoint, index)
		ctx.multiplayer_mode.show_message("Checkpoint " .. index)
	end)

	race:on_finish(function(ctx, reason)
		if reason == "chain_complete" then
			ctx.multiplayer_mode.show_message("Chain complete")
		end
	end)
end

return mod
```

## Разбор

### Почему нет `on_tick`

Драйвер владеет тиком. Если добавить `mode:on_tick`, загрузчик
поднимет `behavior_driver_conflict`: два владельца тика — это
неопределённый порядок.

### Почему `set_progress_field`

Драйвер не угадывает имя свойства. `progress` — отдельный объект, и
имя свойства `expected` задаётся явно.

### Почему `progress` — `owner`

Прогресс игрока приватный. Хост не должен обновлять чужой progress;
каждый клиент владеет своим. `visible_to = "owner"` и
`update = "owner"` это обеспечивают.

### Почему `checkpoint` — `host`

Чекпоинты создаёт и двигает только хост. Клиенты читают их, но не
меняют. `visible_to = "everyone"` позволяет видеть чекпоинты после
смены мира; рендер проверяет `world_id`.

### Почему `set_start_message`

Это view, а не схема. Сообщение можно менять без изменения
`mod_schema_hash`; оно попадёт только в `view_hash`.

## Проверка

```text
vangers mod validate mods/example
vangers mod schema mods/example
```

Ожидаемый dump содержит:

- объект `example:snake_checkpoint` со свойством `index`;
- объект `example:snake_progress` со свойством `expected`;
- режим `example:snake` со слотами `checkpoint`, `progress`,
  доступом и настройкой `checkpoints_number`.

## Что можно добавить

- `race:on_checkpoint` для звука;
- `mode:on_host_start` для восстановления UI;
- `ctx.multiplayer_mode.set_compass` на следующий чекпоинт;
- отдельный объект `result` для таблицы победителей.
