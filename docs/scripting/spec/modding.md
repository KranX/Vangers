# Modding and extension guide

Status: as-built schema 2 extension surface. The normative revision 6 mod API
is [`../../spec/mod-api/README.md`](../../spec/mod-api/README.md); the
implemented checklist is
[`../../spec/mod-api/12-refactoring-checklist.md`](../../spec/mod-api/12-refactoring-checklist.md).

## 1. What a mod can do today

A mod is a directory under `<script-root>/mods/<name>/` with a schema 2
`mod.toml` and optional `main.lua` / `content/`. It can:

- declare object types, properties, visibility, multiplayer modes, slots,
  access rules and settings in `mod:init(mod_schema)`;
- register types/modes, view settings and callbacks in `mod:start(ctx)`;
- replicate typed objects through `ctx.net.objects` when `net.*` is declared;
- publish public Lua values/functions on its returned `mod` table for
  `vangers.mods.<name>` and declared dependents through `ctx.mods.<name>`;
- add data-only content records under `content/**/*.toml`;
- use `vangers.content.data`, `vangers.content.types`, events, timers, RNG,
  `vangers.save` and diagnostics from core scripts;
- run `vangers mod validate/schema/hash/list` in development and CI.

The live VM sandbox hides `vangers` and exposes only the capability-gated `ctx`.
Rendering, physics, audio playback, input, resource IO and network transport
remain in C++.

## 2. Package layout and manifest

```text
mods/example/
  mod.toml
  main.lua
  content/items.toml
  README.md
```

```toml
schema = 2
name = "example"
version = "1.0.0"
api = 2
requires = ["content", "multiplayer_mode", "net.objects", "world.read"]
dependencies = ["shared >= 1.0.0"]
```

Only these six keys are accepted. `name` is `[a-z][a-z0-9_]*` up to 32 bytes
and must not be a Lua keyword; `version` is semver without pre-release/build;
`api` and `schema` must both be `2`. Dependencies are loaded in deterministic
topological order; missing/cyclic/conflicting dependencies are structural
errors.

Package limits (appendix B.1): 128 enabled mods, 1024 files per mod, 16 MiB
per file, 64 MiB total, 240-byte relative ASCII paths, no `..`, `\`, drive
letter, colon, symlink, junction or reparse point.

## 3. Phases and sandbox

| Phase | Entry | Result |
| --- | --- | --- |
| manifest | `mod.toml` | structural validation |
| chunk / schema | `main.lua` top level, `mod:init(mod_schema)` | compiled schema |
| compile | schema validation | registry, game-config definitions, hashes |
| behavior | `mod:start(ctx)` | registered types, modes, callbacks |
| runtime | callbacks, events, commands | replicated objects and game effects |
| stop | `mod:on_stop(ctx)` | warnings only |

Sandbox standard library: base (minus blocked globals), `table`, `string`,
`math` (no `random`/`randomseed`), `utf8`, `setmetatable` for own tables. No
`vangers`, `io`, `os`, `package`, `debug`, `require`, `load*`, `rawget`,
`rawset`, `collectgarbage`, `print` or `coroutine`.

Both schema and behavior sandboxes use a bounded allocator (64 MiB) and VM
budgets: top-level and `mod:init`/`mod:start` 2,000,000 instructions; object
callback 200,000; mode `on_tick` 1,000,000; mode lifecycle 500,000. Budget
errors contain `script_budget`.

## 4. `mod_schema` and behavior

`mod_schema` is a data builder, not the runtime handle:

```lua
local mod = ...

function mod:init(mod_schema)
	local marker_type = mod_schema:add_object_type("example:marker", {
		visible_to = "everyone",
		properties = {
			active = { type = "bool" },
			label = { type = "text", max_text = 32 },
			value = { type = "int", min = 0, max = 100, required = true },
		},
	})

	mod_schema:add_multiplayer_mode("example:control_point", {
		default_access = "owner",
		object_types = { control_point = marker_type },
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
	local marker = mod:register_object_type("example:marker")
	marker:set_model("BtrEng")
	marker:set_height(0)
	marker:set_scale(2.0)
	marker:set_label("Marker")

	marker:on_create(function(callback_ctx, object)
		callback_ctx.log("created", object:id())
	end)
	marker:on_tick(function(callback_ctx, object, dt_ms)
		callback_ctx.diagnostics.counter("ticks", 1)
	end)
	marker:on_damage(function(callback_ctx, object, amount, source_id) end)
	marker:on_destroy(function(callback_ctx, object, reason) end)

	local mode = mod:register_multiplayer_mode("example:control_point")
	mode:set_title("Control Point")
	mode:set_setting_default("hold_ms", 30000)
	mode:on_start(function(mode_ctx) end)
	mode:on_tick(function(mode_ctx, dt_ms) end)
	mode:on_finish(function(mode_ctx, reason) end)
end

return mod
```

Schema limits (appendix B.2): 64 object types, 32 properties per type, 16
modes, 32 slots/access rules/settings per mode; identifiers are
`[a-z][a-z0-9_]*` up to 32 bytes; object/mode names are up to 96 bytes and
start with the mod namespace; `visible_to` is `same_world`, `owner`, `team` or
`everyone`; `team` (0..31) is allowed only with `visible_to = "team"`; setting
and property `max_text` is `1..256`.

## 5. Runtime context (as built)

In the current live VM, `ctx` in `mod:start` and object callbacks exposes:

- `name`, `version`, `api`;
- `log(...)` — values are stringified/tab-separated, truncated to 1024 bytes,
  default prefix `[mod:<name>]`;
- `diagnostics.counter/metric/report/snapshot/reset` — per-mod development
  counters, metrics, `events_dropped`, `callbacks_disabled`; names match
  `[a-z][a-z0-9_.]*` up to 64 bytes;
- `mods` — read-only tables of declared dependencies;
- `events` — the core event bus (`events.on(name, fn)`); callbacks receive
  the event table (the same payload as `vangers.events`);
- `world` — only when `requires` includes a `world.*` capability; it is the
  shared read/command world API (actor tables expose fields such as `id`,
  `x`, `y`, `world`, `kind`, `has_unit`, `max_armor`; commands are under
  `ctx.world.command.*`);
- `net` — only when `requires` includes a matching `net.*` capability.

Mode callbacks additionally get `settings` (resolved from the active game
config) and `multiplayer_mode`: `setting`, `show_message`, `finish`,
`object_type`, `context`, `is_host`, `set_compass`, `set_spawn`.
`show_message` feeds the live mode sink (world HUD message). `ctx` and nested
tables are read-only; writes raise `ctx_read_only`.

Object type callbacks (`on_create`, `on_tick`, `on_destroy`) now run for
schema 2 replicated objects in the local network view; `on_tick` runs only for
objects in the current world. `ctx.net.objects` also parses `view` at create
time, supports canonical or short type names/filters in `find`, and
`Object:set_position(x, y)` updates a replicated position.

The validation sandbox provides stubs for the target namespaces `events`,
`timer`, `rng`, `save`, `content`, `world`, `input`, `ui`, `audio`, `fx`.
Live currently wires `events` and `world`; the remaining namespaces are
validation-only stubs. Their full target contract is in
[`../../spec/mod-api/05-context.md`](../../spec/mod-api/05-context.md).

## 6. Replicated objects

With `net.objects`, `ctx.net.objects` provides:

- `create(object_type, options)` — returns `ObjectCreation` or `nil, error`;
  options contain `world_id`, `x`, `y`, `radius`, `visible_to`, `team`,
  `properties`, `view`; coordinates/ranges/team follow appendix B.3;
- `get(id)`, `find(filter)` (max 1024 results), `delete(id)`;
- `on("created" | "updated" | "removed" | "rejected", fn)`.

`ObjectCreation` exposes `state()`, `on_created(fn)`, `on_rejected(fn)`,
`cancel()`. `Object` exposes `id/object_type/type_version/world_id/station_id/
x/y/radius/revision/visible_to/team/properties/view/get/set/set_view/
set_position/set_visible_to/delete/can_update/can_delete/is_valid/on`.

The network object renderer still reads replicated presentation properties
`model`, `label`, `z` and `scale_percent`; the shipped example mods declare
them in their object schemas and set them together with `view` so every client
draws the same objects.

Runtime limits: 32 create/update/delete queue entries, 1024 active objects per
mod, 256 object events per tick, 128 timers per mod, 256 subscriptions, 64 RNG
streams per mod, 1024 save keys, `view.model`/`view.label` 64 bytes, `team`
`0..31`.

## 7. Content packs and save compatibility

Data-only `content/**/*.toml` files are scanned recursively and loaded in sorted
path order. Object types and multiplayer modes are declared by `main.lua`, not
by TOML: `content/types.toml` / `content/modes.toml` fail with
`manifest_legacy_mod_schema_file`, and `[[objects]]` / `[[game_modes]]` fail
with `manifest_legacy_mod_schema_section`. Supported sections include `items`,
`mechs`, `worlds`, `towns`, `passages`, `tabutasks`, `music`, `sounds`,
`messages`, `effects` aliases, `bunches` and non-object content type sections.

Type-aware live saves append `VSH1` (catalog hashes/pack list) and a `VSP1`
footer; unknown Lua objects are dropped with warnings in recovery mode, strict
loads reject unknown types, and `VSE1` v2 (`VPH1`) stores engine state while v1
remains loadable.

## 8. Tools

```sh
vangers mod validate mods/example [--no-behavior] [--format text|json]
vangers mod schema mods/example [--format toml|json]
vangers mod hash mods/example
vangers mod list [--json]
```

`validate` prints `path:line: code: message` diagnostics; `vangers mod
contract` is removed and returns a usage error. Golden schema/hash checks run
in `mod_api_ci`.
