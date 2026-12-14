# 10. Multiplayer mods

This chapter describes schema 2 multiplayer mods: replicated object types,
`lua` multiplayer modes, side mods, host migration and the server contract.
The complete field reference is in
[`../../spec/mod-api/08-multiplayer.md`](../../../spec/mod-api/08-multiplayer.md)
and [`07-multiplayer-modes.md`](../../../spec/mod-api/07-multiplayer-modes.md).

## 1. Shapes of a multiplayer mod

A multiplayer mod is an ordinary schema 2 mod (`mod.toml` + `main.lua`):

- **lua mode** — declares `mod_schema:add_multiplayer_mode(...)` in
  `mod:init`, registers it in `mod:start`, and drives it with `on_start`,
  `on_host_start`, `on_tick` and `on_finish` callbacks;
- **side mod** — registers object types and replicas but no mode; it runs next
  to any active mode and owns its own types/slots.

Both use the same replicated object channel and the same server validation.

## 2. Prerequisites and handshake

- Server advertises `VANGERS-MODS/2`, `VANGERS-OBJECTS/4` and
  `VANGERS-GAMECONFIG/4`.
- Every client installs the same mod files. `package_hash` covers the whole mod
  directory (Lua, TOML, README); `manifest_hash`, `mod_schema_hash`,
  `behavior_hash` and aggregate hashes must match the server.
- The server stores, validates and relays object records and mode settings; it
  never runs Lua or decides the winner.
- Join is rejected on manifest/schema/behavior/config mismatch.

## 3. Declaring replicated types

Types are declared in `mod:init(mod_schema)`:

```lua
local mod = ...

function mod:init(mod_schema)
	local zone = mod_schema:add_object_type("example:hot_zone_zone", {
		visible_to = "everyone",
		properties = {
			target_ms = { type = "int", min = 1000, max = 600000 },
		},
	})

	local score = mod_schema:add_object_type("example:hot_zone_score", {
		visible_to = "owner",
		properties = {
			hold_ms = { type = "int", min = 0, max = 1000000 },
			finished = { type = "bool" },
		},
	})

	mod_schema:add_multiplayer_mode("example:hot_zone", {
		default_access = "owner",
		object_types = {
			zone = zone,
			score = score,
		},
		access = {
			zone = { create = "host", update = "host", delete = "host" },
			score = { create = "owner", update = "owner", delete = "owner" },
		},
		settings = {
			hold_ms = { type = "int", min = 1000, max = 600000 },
		},
	})
end
```

Rules:

- `visible_to` is `same_world`, `owner`, `team` or `everyone`; `team` (0..31)
  requires `visible_to = "team"`;
- `properties` are validated against declared types/ranges/max_text; required
  properties must be supplied on create;
- `access` rules (`owner`, `host`, `everyone`) apply per slot name in mode
  context and fall back to `default_access` for side mods;
- all declarations are capped by appendix B.2 (64 types, 32 properties, 16
  modes, 32 slots/access/settings per mode).

## 4. Registering a lua mode

```lua
function mod:start(ctx)
	local mode = mod:register_multiplayer_mode("example:hot_zone")
	mode:set_title("Hot Zone")
	mode:set_setting_default("hold_ms", 30000)

	mode:on_start(function(mode_ctx)
		mode_ctx.multiplayer_mode.show_message("Hold the center")
	end)

	mode:on_tick(function(mode_ctx, dt_ms)
		if not mode_ctx.multiplayer_mode.is_host() then
			return
		end
		local zone_type = mode_ctx.multiplayer_mode.object_type("zone")
		if zone_type == nil then
			return
		end
		-- update replicated state through ctx.net.objects / Object handles
	end)

	mode:on_host_start(function(mode_ctx)
		-- became host: rebuild shared objects and timer state from replicas
	end)

	mode:on_finish(function(mode_ctx, reason)
		mode_ctx.log("finished", reason)
	end)
end
```

Mode context:

- `mode_ctx.multiplayer_mode.setting(name)` reads a resolved setting;
- `mode_ctx.settings` contains the resolved setting values;
- `mode_ctx.multiplayer_mode.object_type(slot)` returns the `ObjectType`
  handle bound to a declared slot, or `nil, error`;
- `mode_ctx.multiplayer_mode.context()` returns
  `{ multiplayer_mode_name, multiplayer_mode_version, world_id, station_id,
  host_station_id, tick, time_ms, map_size = {x, y}, settings = {...} }`;
- `is_host()`, `show_message(text)`, `finish(reason)`, `set_compass(x, y,
  world?)`, `set_spawn(x, y)` provide local presentation intents;
- `finish` is local: replicate the result first, then finish on every client.

Built-in drivers are selected in `mod:start` with
`mode:use_checkpoint_race()` or `mode:use_timed_race()` and their setters
(`set_pass_radius`, `set_progress_field`, `set_timer_field`, ...). They require
the corresponding slots/settings; see
[`examples/checkpoint-race.md`](../../../spec/mod-api/examples/checkpoint-race.md).

## 5. Replicated objects

With `requires = ["net.objects", ...]` the mod gets `ctx.net`:

```lua
function mod:start(ctx)
	local marker_type = mod:register_object_type("example:control_point_marker")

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
		object:set("active", true)
		object:set_visible_to("team", 3)
		object:set_view({ label = "Blue point" })
	end)

	creation:on_rejected(function(error)
		ctx.log("rejected", error.code, error.message)
	end)
end
```

- `create(object_type, options)` returns an `ObjectCreation` (or `nil, error`
  for unknown types, invalid properties or a full queue). `state()` is
  `pending`, `created`, `rejected` or `cancelled`; terminal callbacks run once.
- `get(id)` returns an `Object` handle or `nil`;
  `find({ object_type, world_id, station_id, visible_to, team, properties,
  near, limit })` returns a snapshot up to 1024 records;
  `delete(id)` queues a delete.
- `Object:get/set`, `:set_view`, `:set_visible_to`, `:delete`, `:revision`,
  `:is_valid`, `:can_update`, `:can_delete`, `:on("updated"/"removed"/"rejected", fn)`.
- `ctx.net.objects.on("created" | "updated" | "removed" | "rejected", fn)`
  subscribes mod-wide; `created` runs when the creator binds a local object,
  `rejected` receives `(creation, error)`.
- Updates coalesce per object/tick; reads use handle-local revisions and
  `stale_revision` rejects outdated updates.
- Limits: 32 queued create/update/delete intents, 1024 active objects per mod,
  256 object events per tick, values from appendix B.3.

## 6. Visibility, access and host migration

| Visible to | Recipients | Cross-world |
| --- | --- | --- |
| `same_world` | players in the object's world | no |
| `owner` | owning station | yes |
| `team` | players of the same team | yes |
| `everyone` | all players | yes |

`team` without an explicit value uses the owner's player color. Access rules
are enforced server-side: create/update/delete are allowed per `access` slot
rule (`owner`, `host`, `everyone`) and default to the mode's `default_access`
(owner for `mod_schema` defaults; side mods fall back to the active mode).

Host migration is state-driven: every durable value (zone, score, timer,
result) lives in replicated objects. The new host reads snapshots, resumes
timers from replicated values and calls `on_host_start`; Lua locals do not
survive host change.

## 7. Side mods

A side mod registers no mode; it uses `ctx.net.objects` and callbacks:

1. check `ctx.net` exists and `ctx.net.status().connected`;
2. use its own namespaced types and slot names;
3. handle `created`/`updated`/`removed`/`rejected` events;
4. keep replicas bounded and clean them up on world change/death;
5. do not call `ctx.multiplayer_mode` (only mode callbacks and members get it).

## 8. Limits, protocol and compatibility

- Wire protocol: `VANGERS-OBJECTS/4` (object types, visibility/team,
  properties, `content_hash`) and `VANGERS-GAMECONFIG/4` (mode slots, access,
  settings schema/values, mod hashes).
- Server validates property ranges/types, access, visibility, host migration,
  idempotent creates and `OBJECT_REJECTED` (`0xE7`); client code receives
  rejection through `ObjectCreation:on_rejected` / `ctx.net.objects.on`.
- Saves: type-aware live saves store object snapshots (`VSO2`, accepts `VSO1`),
  engine state (`VSE1` v2) and loaded content packs; unknown objects are
  dropped with warnings in recovery mode.
- Failure policy: a bad callback disables only that callback and increments
  `callbacks_disabled`; a mode `on_tick` error finishes the mode with
  `script_error`.

See [`network-mods.md`](../../network-mods.md) for the current as-built summary
and [`spec/mod-api/08-multiplayer.md`](../../../spec/mod-api/08-multiplayer.md)
for wire/hash details.
