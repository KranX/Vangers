# Multiplayer mods: as-built guide

Status: implemented schema 2 multiplayer mod surface, revision 6 vocabulary
(`object`, `object_type`, `properties`, `visible_to`, `access`, `settings`,
`slot`, `view`, `lua`). The normative contract is
[`../spec/mod-api/08-multiplayer.md`](../spec/mod-api/08-multiplayer.md) and
[`../spec/mod-api/07-multiplayer-modes.md`](../spec/mod-api/07-multiplayer-modes.md).

## 1. Protocol and handshake

| Protocol | Contents |
| --- | --- |
| `VANGERS-MODS/2` | minimal manifest: `schema`, `name`, `version`, `api`, `requires`, `dependencies`; aggregate `manifest_hash` |
| `VANGERS-OBJECTS/4` | object type registry (`name`, `version`, `visible_to`, `team`, `properties`, `content_hash`), create/update/remove records, `OBJECT_CREATED`/`OBJECT_REJECTED` |
| `VANGERS-GAMECONFIG/4` | mode slots, access rules, default access, settings schema/values, `mod_schema_hash`, `behavior_hash` |

Clients join only when the server and all clients agree on the aggregate
manifest, type registry and game settings. The server validates hashes,
properties, access and visibility; it never runs Lua.

## 2. Mod declaration

Types and modes are data in `mod:init(mod_schema)`; `mod:start(ctx)` registers
behavior. `scripts/mods/control_point` ships the reference control-point
(hot zone) mod, `scripts/mods/snake`, `scripts/mods/timed_race` and
`scripts/mods/snake_campaign` ship the checkpoint-race modes;
`scripts/mods/turret` is the side-mod reference.

```toml
schema = 2
name = "control_point"
version = "1.0.0"
api = 2
requires = ["content", "multiplayer_mode", "net.objects", "world.read"]
```

```lua
local mod = ...

function mod:init(mod_schema)
	local marker_type = mod_schema:add_object_type("control_point:marker", {
		visible_to = "everyone",
		properties = {
			holder_station = { type = "int", min = 0, max = 255 },
			active = { type = "bool" },
		},
	})

	local result_type = mod_schema:add_object_type("control_point:result", {
		visible_to = "everyone",
		properties = {
			finished = { type = "bool" },
			winner_station = { type = "int", min = 0, max = 255 },
		},
	})

	mod_schema:add_multiplayer_mode("control_point:control_point", {
		default_access = "owner",
		object_types = {
			control_point = marker_type,
			result = result_type,
		},
		access = {
			control_point = { create = "host", update = "host", delete = "host" },
			result = { create = "host", update = "everyone", delete = "host" },
		},
		settings = {
			hold_ms = { type = "int", min = 1000, max = 600000 },
		},
	})
end

function mod:start(ctx)
	local mode = mod:register_multiplayer_mode("control_point:control_point")
	mode:set_title("Control Point")
	mode:set_setting_default("hold_ms", 30000)
	mode:on_start(function(mode_ctx) end)
	mode:on_tick(function(mode_ctx, dt_ms) end)
	mode:on_finish(function(mode_ctx, reason) end)
	mode:on_host_start(function(mode_ctx) end)
end

return mod
```

Allowed `visible_to` values: `same_world`, `owner`, `team` (with `team`
`0..31`), `everyone`. Property/slot/setting names are `[a-z][a-z0-9_]*` up to
32 bytes; object/mode names start with the mod name and are at most 96 bytes.
Limits: 64 object types, 32 properties per type, 16 modes, 32 slots/access/
settings per mode.

## 3. Mode callbacks and context

`mode:on_start`, `mode:on_tick`, `mode:on_finish`, `mode:on_host_start` receive
a mode context. `mode_ctx.settings` holds resolved settings;
`mode_ctx.multiplayer_mode` provides `setting`, `show_message`, `finish`,
`object_type`, `context`, `is_host`, `set_compass`, `set_spawn`.

`use_checkpoint_race()` and `use_timed_race()` select built-in drivers; their
setters (`set_pass_radius`, `set_spawn_radius`, `set_spawn_ring_slots`,
`set_progress_field`, `set_timer_field`, `set_checkpoint_model`,
`set_checkpoint_scale`, `set_start_message`, `on_checkpoint`, `on_finish`)
configure them. See [`../spec/mod-api/04-behavior.md`](../spec/mod-api/04-behavior.md).

## 4. Replicated objects through `ctx.net.objects`

With the `net.objects` capability:

```lua
local creation = ctx.net.objects.create(marker_type, {
	world_id = ctx.net.status().world_id,
	x = 1500,
	y = 900,
	radius = 500,
	visible_to = "everyone",
	properties = { holder_station = 0, active = true },
	view = { model = "Teleport", height = 128, scale = 2.0, label = "Point" },
})

creation:on_created(function(object)
	object:set("holder_station", ctx.net.status().station_id)
end)
creation:on_rejected(function(error)
	ctx.log("rejected", error.code, error.message)
end)
```

- `ObjectCreation`: `state()` (`pending`, `created`, `rejected`, `cancelled`),
  `on_created`, `on_rejected`, `cancel`.
- `ctx.net.objects.get(id)` returns an `Object` handle or `nil`.
- `ctx.net.objects.find({ object_type, world_id, station_id, visible_to, team,
  properties, near, limit })` returns a snapshot array capped at 1024.
- `ctx.net.objects.delete(id)` queues a delete.
- `Object`: `id()`, `object_type()`, `type_version()`, `world_id()`,
  `station_id()`, `x()`, `y()`, `radius()`, `revision()`, `visible_to()`,
  `team()`, `properties()`, `view()`, `get(name)`, `set(name, value)`,
  `set_view(spec)`, `set_visible_to(who, team?)`, `delete()`, `can_update()`,
  `can_delete()`, `is_valid()`, `on("updated" | "removed" | "rejected", fn)`.
- `ctx.net.objects.on("created" | "updated" | "removed" | "rejected", fn)`
  subscribes mod-wide; `created` fires when a local creation binds, `rejected`
  receives `(creation, error)`.
- Snapshot queries use `object_type`, `slot`, `properties`; old `type`/
  `role`/`state` keys are removed.

Queues accept at most 32 creates, 32 updates and 32 deletes per tick; a mod may
have at most 1024 active objects; object events are capped at 256 per tick.
Violations return `limit_exceeded`/`queue_full` runtime errors.

## 5. Visibility and access

| `visible_to` | Who receives it | Cross-world |
| --- | --- | --- |
| `same_world` | players in the object's world | no |
| `owner` | owner station | yes |
| `team` | same team (`team` or owner color) | yes |
| `everyone` | all players | yes |

Access rules per slot: `owner` (owner station), `host` (configuring host),
`everyone`. Server rejects unauthorized create/update/delete; a rejected
creation reaches `on_rejected`/`rejected`. Side mods may declare their own
types and slot names; access falls back to the active mode's `default_access`.

## 6. Host migration and persistence

Keep all durable state in replicated objects: zone, progress, score, timer and
result. `on_host_start` runs when a client becomes host; rebuild any local
presentation from the current object snapshot and the mode's resolved settings.
`finish(reason)` is a local presentation request; replicate a result object
first so every client finishes consistently.

Type-aware saves append `VSH1` (catalog hashes/pack list) and `VSP1`; object
records use `VSO2` (accepts `VSO1`). Unknown types are dropped with warnings in
recovery mode; strict loads reject catalog mismatches. Engine state lives in
`VSE1` v2 (`VPH1`).

## 7. Built-in examples

- `scripts/mods/control_point` — `control_point:control_point` hot zone
  with `control_point:{marker,score,result}` and `hold_ms`.
- `scripts/mods/snake` — `snake:snake` nine zig-zag checkpoints with
  `snake:{checkpoint,progress}` and owner progress.
- `scripts/mods/timed_race` — `timed_race:timed_race` four checkpoints
  plus a shared countdown timer (`timed_race:{checkpoint,progress,timer}`).
- `scripts/mods/snake_campaign` — `snake_campaign:snake_campaign`
  three-checkpoint route (`snake_campaign:{checkpoint,progress}`).
- `scripts/mods/turret` — side mod with replicated `turret:turret` and
  `turret:fireball` objects; `Y` deploys, the owner fires eight-fireball
  volleys, and every client applies 10% max-armor chip damage to its own
  player. `vangers.mods.turret.deploy(player)` is the script entry point.
- `docs/spec/mod-api/examples/` — full target examples for turret,
  control-point, checkpoint-race and content-only mods.
