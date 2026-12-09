# 08. Cookbook and troubleshooting

This chapter contains complete, runnable recipes. All snippets assume the live
bridge is on, which is the default. Recipes that add types or use
`vangers.types` also assume ext types are on (the default) and a detected or
configured data root.

## 1. Observe the player each tick

```lua
-- scripts/live/init.lua
vangers.events.on("world.tick", function(ev)
	local player = vangers.game.player()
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

## 2. Log every actor once per tick

```lua
vangers.events.on("entity.tick", function(ev)
	local actor = vangers.game.get(ev.entity.index)
	if actor then
		vangers.log(actor.id, actor.kind, actor.world, actor.town,
			actor.x, actor.y, actor.credits)
	end
end)
```

Do not use `vangers.game.get(1)` as "the player"; ids are process-local and not
stable. Use `vangers.game.player()` or `kind == "player"`.

## 3. Buy an item when the shop is open

```lua
vangers.events.on("world.tick", function()
	local shop = vangers.game.shop()
	if not shop.open then
		return
	end

	local player = vangers.game.player()
	if not player then
		return
	end

	local ok, err = vangers.game.command.buy(player.id, "RUBBOX", 1)
	if not ok then
		vangers.log("buy queue failed", err)
	end
end)
```

The shop screen must be open because the legacy shop computes final prices and
prepares the ActInt lists there. A queued buy is applied after `post_tick`; check
`vangers.game.command.results()` next tick.

## 4. Sell an item when the shop is open

```lua
vangers.events.on("world.tick", function()
	local shop = vangers.game.shop()
	if not shop.open then
		return
	end
	local player = vangers.game.player()
	if not player then
		return
	end
	local ok, err = vangers.game.command.sell(player.id, "RUBBOX", 1)
	if not ok then
		vangers.log("sell queue failed", err)
	end
end)
```

## 5. Add and remove items outside the shop

```lua
local player = vangers.game.player()
if player then
	vangers.game.command.add_item(player.id, "RUBBOX", 2)
	vangers.game.command.remove_item(player.id, "RUBBOX", 1)
end
```

Both are rejected while the player's shop screen is open. Check the next
results for `live inventory is full`, `unknown item` or `does not own enough
items`.

## 6. Add a shop item with TOML

`mods/example/content/types.toml`:

```toml
[[items]]
name = "example:corn"
type = 500
status = 5          # goods
size = 1
count = 2
steeler_full = 4    # existing actint icon type
steeler_empty = 2
param1 = 7
param2 = 9
shop = "Podish"     # or "all"
price = 120
sell_price = 40
```

Requirements:

- `status` is required for a live item;
- `steeler_full`/`steeler_empty` should reuse an existing icon type; 0 allocates
  an unused steler value;
- `shop` must be an existing town or `"all"`;
- the pack must be loaded before the type registry is sealed.

Verify:

```lua
vangers.log(vangers.types.exists("item", "example:corn"))
local shop = vangers.game.shop()
if shop.open then
	for _, item in ipairs(shop.items) do
		if item.name == "example:corn" then
			vangers.log("corn price", item.price, item.sell_price)
		end
	end
end
```

## 7. Add a mech

```toml
[[mechs]]
name = "example:runner"
model = "OxidizeMonk" # existing game.lst model
type = 1              # light
category = 0          # main
price = 1200
sell_price = 400
box = [4, 4, 4, 4]
max_speed = 80
max_armor = 50
max_energy = 60
max_oxigen = 60
```

Main/raffa mechs are inserted before shop distribution; base indices stay
stable. Constructor mechs (`category = 2`) append to the constructor group.
`model` is required and must be an existing model, not a new asset.

## 8. Add a world, town and passage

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

Rules:

- a new world must use the mod namespace;
- `template` copies size/light; explicit `x_power`/`y_power` override;
- new towns clone the template shop/trade/item lists and bunch;
- passage source coordinates must be inside the `from` world;
- extra worlds switch saves to the wider version-15 arrays.

## 9. Add a door

```toml
[[engines]]
name = "example:door"
version = 1
model = "vxod10"       # data.vot mobile-location name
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

Spawn:

```lua
local player = vangers.game.player()
vangers.game.command.spawn_scripted("engine", "example:door",
	player.x + 100, player.y, 0)
```

Without `model`, the type is a plain touch volume; with `model`, it becomes a
rich `ScriptedEngine` with door state and animation.

## 10. Add a cyclic engine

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

`mode = "cyclic"` loops open/close with the given seconds. `open_time`/
`close_time` are converted to ticks with `round(seconds * 30 * GAME_TIME_COEFF)`.

## 11. Add an elevator

```toml
[[engines]]
name = "example:lift"
version = 1
mode = "elevator"
town = "Podish"     # existing town in the current world
radius = 96
height = 200
close_time = 2
active_phase = 0
deactive_phase = 0
sound = 4
behavior = "mods/example/behaviors/lift"
```

The elevator:

- attaches to the existing town `EnterCenter`;
- creates an `ESCAVE`/`SPOT` trigger sensor;
- uses the legacy `ExternalSensor`/`ExternalMode` teleport;
- requires the town to be in the current world and to have a loaded enter
  center;
- can omit `model`; with a model, it animates between phases.

Test: spawn it near the player, walk into the trigger, and verify the town
changes through the normal transition. The script layer does not teleport the
player directly.

## 12. Add a sensor trap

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
		-- queue a command here if needed; commands apply after post_tick
	end,
}
```

Spawn:

```lua
vangers.game.command.spawn_scripted("sensor", "example:tripwire",
	player.x + 150, player.y, 0)
```

## 13. Add a bullet type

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
vangers.game.command.spawn_scripted("bullet", "example:rocket",
	player.x, player.y, player.z or 0)
```

The projectile is aimed at the active player. Without `template`, the type is
headless only.

## 14. Add a device with an item prototype

```toml
[[items]]
name = "example:tool_item"
type = 700
status = 3          # device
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
template = "SomeBaseDevice" # existing device.lst name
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

Lifecycle:

```lua
vangers.game.command.add_item(player.id, "example:tool_item", 1)
vangers.game.command.attach_device(player.id, "example:tool_item", 0)
vangers.game.command.detach_device(player.id, "example:tool_item")
```

C++ enforces `energy`/`cooldown`/`ammo` before `device_quant`. `device_in`
clears the store id and resets cooldown/empty; the inventory item becomes the
save authority.

## 15. Add a tabutask offer and completion condition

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

Requirements: ext types enabled (default); the offer's town must have a base task
group; task items must exist at pack-load time; conditions run once per active
task per tick, capped at 32 calls/tick and 64 handlers.

## 16. Add a world message, music and sound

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

Music must be `.ogg`; sound must be `.wav`; paths are relative and safe.

## 17. Add a UI label and action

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

Add `example` to `ui.screens`, add transitions, and add a C++ `StartExample`/
`QuantExample` path if it must be drawn in-game. Without the C++ path, the model
is headless-testable only.

## 18. Version and migrate saved data

```lua
vangers.require("core/save_schema")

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

Migrations run on read, one version per callback. Do not store functions or live
objects.

## 19. Named timer that survives save/load

```lua
local id = vangers.timer.every(300, function()
	local player = vangers.game.player()
	if player then
		vangers.log("periodic", player.world)
	end
end, "example.periodic")
```

The name is the persistent identity. The id is VM-local; do not save it.

## 20. Diagnostics around a suspicious callback

```lua
vangers.require("core/diagnostics")

local profile = vangers.diagnostics.profile
profile("example.tick", function()
	vangers.events.on("world.tick", function()
		-- callback body
	end)
end)

vangers.log(vangers.diagnostics.report())
```

`profile` measures calls/instructions and rethrows errors. `report` is
deterministically sorted.

## 21. Headless scenario

```lua
-- scripts/headless/example.lua
vangers.events.on("world.tick", function(ev)
	local entities = vangers.sim.entities()
	if #entities == 0 then
		return
	end
	local actor = entities[1]
	if ev.tick == 1 then
		vangers.sim.move(actor.index, actor.generation, 10, 20)
		vangers.sim.add_item(actor.index, actor.generation, "RUBBOX", 1)
	end
end)
```

The host must call `HeadlessWorld::Tick`; timers need `ScriptHost::Tick` or
`ScriptEngine::UpdateTimers`.

## 22. Safe hot reload

```lua
-- live/init.lua
vangers.rules = vangers.rules or {}
vangers.mods = vangers.mods or {}
vangers.mods.example = vangers.mods.example or {}

vangers.events.on("world.tick", function(ev)
	-- re-registered on every reload; do not keep external callbacks
end, "example.tick")
```

`vangers.game.reload()` clears subscriptions/timers and re-executes modules.
Named timers/subscriptions adopt saved schedules/metadata. Do not keep references
to old closures.

## 23. Troubleshooting

| Symptom | Likely cause | Fix |
| --- | --- | --- |
| `vangers.game` is `nil` | scripting is off (`--scripting=off`), shadow mode failed to init, or entry point failed | remove `--scripting=off`; check stderr for `live scripting init failed` |
| `vangers.data` is `nil` | no data root detected or configured, or load failed | set a valid `VANGERS_LIVE_DATA_ROOT`; check `.prm` files |
| `vangers.types` is `nil` | ext types are off (`--ext-types=off`) or no data root | enable ext types (default) and provide a data root |
| mod not loaded | missing `entry`, name/directory mismatch, dependency failure | check `mod.toml`, directory name, `depends`, log |
| content pack skipped | bad TOML, unknown section, duplicate type, missing dependency | read the warning; fix the pack; it leaves no partial types |
| `unknown scripted type` | type not registered, no behavior, registry sealed too early | check that ext types are enabled, pack load order, behavior module |
| `scripted runtime is unavailable` | a behavior module in that category failed | fix every behavior module in the category; one error disables the runtime |
| `mod lacks the object.spawn capability` | content pack lacks capability | add `"object.spawn"`/`"effect.spawn"` to `capabilities` |
| `unknown base bullet template` | `template` is not a base bullet | use an existing bullet family |
| `unknown base device template` | `template` is not a base device | use an existing `device.lst` name |
| `scripted elevator town has no enter center` | town has no loaded `EnterCenter` (wrong world or not live) | use a town in the current world; spawn after the world is loaded |
| `scripted elevator town is not in the current world` | elevator target in another world | move the elevator definition to the current world |
| `live inventory is full` | mech box capacity exceeded | free space or use a bigger mech |
| `unknown item` | item name not in `uvsItemTable` | check item spelling/status/pack load |
| `close the live shop before editing items` | add/remove/drop/use while shop open | close the shop or use `buy`/`sell` |
| `shop is not open` / trade rejected | shop screen not prepared | open the shop; check `vangers.game.shop().open` |
| `script domain is disabled` | `--script-domain` excludes the command | enable the domain or remove the filter |
| `live commands are disabled in shadow mode` | running `--scripting=shadow` | use `--scripting=on` |
| `type registry is sealed` | registering after startup | register from `live/init.lua`, a plan module or a mod entry |
| `table is read-only` | writing to `vangers.data` | copy the table; data is immutable |
| `module cycle` | circular `vangers.require` | break the cycle |
| `script instruction budget exceeded` | callback too heavy | split work across ticks; reduce loops |
| UI label missing | text key absent in `en`/`ru` | add both keys; `renderer.text` raises |
| UI button does nothing | action not registered in screen module | add the action to `scripts/ui/screens/<name>.lua` |
| layout not drawn | screen has no C++ `Start`/`Quant` path | add the renderer path; layout model alone is headless |
| save rejected after mod change | different pack/catalog hashes | load with the same pack set; create a new save |
| save rejected without footer | item mods loaded with a legacy save | create a new save with the same packs |
| `live module failed` | module raised during load | read the log; fix the module; other modules keep running |
| `mod dependency cycle` | `depends` cycle | remove the cycle |
| `mod is not trusted` | host requires trusted mods | set `trusted = true` or disable the policy |
| `engine model must be a safe name` | model has `/`, `\`, `..`, `:` | use a plain `.vot`/`game.lst` name |
| `engine mode is out of range` | invalid mode | use `door`, `cyclic` or `elevator` |
| `device rules are out of range` | energy/cooldown/ammo outside limits | check ranges in chapter 05 |
| `type version mismatch` | pack type version changed | recovery mode accepts with warning; keep versions stable for saves |
| `unknown scripted type` on load | type removed from the pack set | restore the type or accept the entity being dropped |
| `duplicate actor id` / tick failure | bridge snapshot problem | check for duplicate live ids; scripting disables after the error |

## 24. Debug checklist

1. Confirm scripting and ext types are enabled (both are on by default) and a
   data root is detected or configured.
2. Check stderr for `live scripting init failed`, `live module failed`,
   `live command rejected`, pack warnings and behavior registration errors.
3. Log `vangers.api_version`, `vangers.types.sealed()`, `content_hash()`.
4. Check `vangers.types.exists(category, name)` before spawning.
5. Log the full next `command.results()` entry, not only `ok`.
6. Verify the actor has a live unit before movement/device commands.
7. Verify the shop is open before trade.
8. Save/load once before shipping.
9. Run `--scripting=shadow` to catch command validation errors without mutation.
10. Run with a clean save and the exact pack set used by players.

## 25. Key-spawned pickup that teleports to B-Zone

`input.key` makes an X press observable, and `teleport` moves the player into a
loaded town in the current world. The spawn uses `player.angle` to place the
device in front of the mech:

```lua
vangers.events.on("input.key", function(ev)
	if not ev.down or ev.is_repeat or ev.name ~= "X" then
		return
	end
	local player = vangers.game.player()
	if not player or not player.has_unit then
		return
	end
	local radians = player.angle * (2 * math.pi / 4096)
	vangers.game.command.spawn_scripted(
		"device",
		"example:bzone_beacon",
		player.x + math.cos(radians) * 100,
		player.y + math.sin(radians) * 100,
		0
	)
end)
```

The spawned device needs a `[[devices]]` type with `template` and an optional
`model` override. Its behavior teleports on pickup:

```lua
local behavior = {}

function behavior.device_in(ctx)
	local player = vangers.game.player()
	if player and player.world == "Necross" then
		vangers.game.command.teleport(player.id, "B-Zone")
	end
end

return behavior
```

`teleport` is player-only and current-world-only. From another world the pickup
can still reach B-Zone in two ways:

- `enter_town(player.id, "B-Zone")` starts the same multi-world route as
  `travel` and docks at the spot after arrival. This is asynchronous: the mech
  drives to the passages under autopilot, and world changes happen through the
  normal passage sensors. `command.result.applied` means the first leg was
  accepted, not that the player has arrived.
- `travel(player.id, "Necross")`, then `teleport(player.id, "B-Zone")` once
  `player.world == "Necross"`. From that point the teleport is instant.

Both need a live unit: the player must be on the world map, not inside a town
UI. Manual driving cancels the route, and the route is not persisted in saves.

If the player may pick the device up in another world, replace the behavior
above with this two-step version. It keeps the instant arrival UI and only
needs a small poll:

```lua
local behavior = {}
local want_bzone = false

function behavior.device_in(ctx)
	want_bzone = true
	local player = vangers.game.player()
	if player and player.has_unit and player.world ~= "Necross" then
		vangers.game.command.travel(player.id, "Necross")
	end
end

vangers.events.on("post_tick", function()
	if not want_bzone then
		return
	end
	local player = vangers.game.player()
	if not player or not player.has_unit then
		return
	end
	if player.world == "Necross" then
		want_bzone = false
		vangers.game.command.teleport(player.id, "B-Zone")
	end
end)

return behavior
```

The normal B-Zone arrival UI opens on the next tick after `teleport`.
