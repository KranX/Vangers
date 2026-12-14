# 05. Modding: packages, schema 2 and Lua types

This chapter covers the current schema 2 mod package format, the `mod:init` /
`mod:start` lifecycle, data-only content packs, runtime limits and the test
tools. The normative field-by-field reference is
[`../../spec/mod-api/`](../../../spec/mod-api/README.md).

## 1. What a mod can add

A mod is a directory under `<script-root>/mods/<name>/`. It can:

- declare object types, multiplayer modes, slots, access rules and settings in
  `mod:init(mod_schema)`;
- register behaviour, callbacks, view and mode lifecycle in `mod:start(ctx)`;
- replicate typed objects through `ctx.net.objects` when `net.objects` is
  declared in `requires`;
- add data-only content records in `content/**/*.toml` (`items`, `mechs`,
  `worlds`, `towns`, `passages`, `tabutasks`, `music`, `sounds`, `messages`,
  `effects` aliases and other content sections);
- add public Lua functions on its `mod` table for `vangers.mods.<name>` and
  `ctx.mods.<name>` consumers;
- add headless scenarios and tests.

Mods cannot access the filesystem, processes, wall-clock time, raw C++ pointers
or the global `vangers` table. Rendering, input, audio playback, physics,
resource IO and network transport stay in C++.

## 2. Directory layout

```text
scripts/mods/example/
  mod.toml              # required schema 2 manifest
  main.lua              # optional Lua chunk (required for object types/modes)
  content/              # optional data-only content root
    items.toml
  README.md             # optional, included in package_hash
```

- `main.lua` is the only Lua entry point; there is no `require` inside mods.
- `content/types.toml` and `content/modes.toml` are legacy errors in schema 2;
  object types and modes are declared by `main.lua`.
- Paths are relative ASCII, at most 240 bytes, with no `..`, backslash, drive
  letter, colon or symlink/junction/reparse point.
- `mod.toml` is parsed once by the single `ModPackage` loader.

## 3. `mod.toml`

```toml
schema = 2
name = "example"
version = "1.0.0"
api = 2
requires = ["content", "net.objects", "world.read"]
dependencies = ["shared >= 1.0.0"]
```

| Field | Type | Required | Meaning |
| --- | --- | --- | --- |
| `schema` | integer | yes | must be `2` |
| `name` | string | yes | `[a-z][a-z0-9_]*`, 1..32 bytes, not a Lua keyword |
| `version` | string | yes | `MAJOR.MINOR.PATCH` semver |
| `api` | integer | yes | must be `2` |
| `requires` | array<string> | no | capabilities requested from the host |
| `dependencies` | array<string> | no | `name` or `name >= 1.0.0` requirements |

Known capabilities: `content`, `multiplayer_mode`, `net.status`,
`net.objects`, `net.actions`, `world.read`, `world.command`, `inventory`,
`trade`, `combat`, `spawn`, `travel`, `input`, `ui`, `audio`, `fx`. Core
services (`log`, `diagnostics`, `events`, `timer`, `rng`, `save`) are always
available and must not be listed in `requires`.

Unknown keys, duplicate keys/capabilities/dependencies, missing or cyclic
dependencies and unknown capabilities are structural errors: the mod set does
not load.

## 4. Lua lifecycle

`ScriptHost::LoadMods` discovers every mod directory with `mod.toml`, sorts
mods by name, validates manifests and dependencies, then runs the phases:

1. top-level `main.lua` chunk (`local mod = ...`);
2. `mod:init(mod_schema)` — data only, no `ctx`;
3. schema validation, normalization and compilation;
4. `mod:start(ctx)` — register types/modes and callbacks;
5. runtime callbacks, events and commands;
6. `mod:on_stop(ctx)` on unload, in reverse load order.

`main.lua` must return a table. A shortcut in `mod:init` / `mod:start` is
validated in a separate sandbox at load time and again in the live VM.

Sandbox rules:

- available: base, `table`, `string`, `math` (except `random`/`randomseed`),
  `utf8`, `setmetatable`; `assert`, `error`, `pcall`, `xpcall`, `tonumber`,
  `tostring`, `type`, `ipairs`, `pairs`, `next`, `select`;
- unavailable: `vangers`, `io`, `os`, `package`, `debug`, `require`, `dofile`,
  `loadfile`, `load`, `loadstring`, `rawget`, `rawset`, `collectgarbage`,
  `print`, `coroutine`;
- `mod:init` and `mod:start` have 2,000,000 VM instructions each; object and
  mode callbacks have phase budgets (B.4 in
  [`appendix-b-limits-errors.md`](../../../spec/mod-api/appendix-b-limits-errors.md));
- exceeding a budget raises `script_budget`.

## 5. Declaring types and modes

`mod_schema` is a data builder passed to `mod:init`:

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

Rules:

- every declared object type and mode should be registered in `mod:start`;
- `visible_to` is one of `same_world`, `owner`, `team`, `everyone`; `team`
  (`0..31`) is only allowed with `visible_to = "team"`;
- property and setting types are `int`, `bool`, `text`; `text` requires
  `max_text` in `1..256`;
- property/slot/setting names are `[a-z][a-z0-9_]*` up to 32 bytes; object and
  mode names start with the mod name and are at most 96 bytes;
- limits from appendix B.2: 64 object types, 32 properties per type, 16 modes,
  32 slots/access rules/settings per mode;
- `mode:use_checkpoint_race()` / `mode:use_timed_race()` select the built-in
  drivers and require their slots/setters; see
  [`04-behavior.md`](../../../spec/mod-api/04-behavior.md) and
  [`07-multiplayer-modes.md`](../../../spec/mod-api/07-multiplayer-modes.md).

### Runtime context

In the current live VM, `ctx` in `mod:start` and object callbacks exposes:

- `ctx.name`, `ctx.version`, `ctx.api`;
- `ctx.log(...)` — truncated to 1024 bytes, default log prefix
  `[mod:<name>]`;
- `ctx.diagnostics.counter/metric/report/snapshot/reset`;
- `ctx.mods` — read-only tables of declared dependencies;
- `ctx.events` — core event bus; callbacks receive the event table;
- `ctx.world` — only when `requires` includes a `world.*` capability; shared
  read/command API with field-style actor snapshots;
- `ctx.net` — only when `requires` includes a `net.*` capability;
- mode contexts additionally expose `ctx.settings` and
  `ctx.multiplayer_mode` (`setting`, `show_message`, `finish`,
  `object_type`, `context`, `is_host`, `set_compass`, `set_spawn`);
  `show_message` is delivered to the world HUD.

Object callbacks (`on_create`, `on_tick`, `on_destroy`) run for schema 2
replicated objects in the local network view. Validation also provides
non-functional stubs for the remaining target namespaces (`timer`, `rng`,
`save`, `content`, `input`, `ui`, `audio`, `fx`) so scripts can be checked
before runtime. The target contract for all namespaces is in
[`05-context.md`](../../../spec/mod-api/05-context.md).

The shipped schema 2 test mods are separate packages:
`scripts/mods/control_point` (`control_point:control_point`, Control Point /
Hot Zone), `scripts/mods/snake` (`snake:snake`), `scripts/mods/timed_race`
(`timed_race:timed_race`), `scripts/mods/snake_campaign`
(`snake_campaign:snake_campaign`) and `scripts/mods/turret`
(deployable firing turret).

## 6. Data-only content packs

`content/**/*.toml` files are loaded in sorted relative-path order. They are
for data definitions, not for object types or multiplayer modes. Supported
sections include `[[items]]`, `[[mechs]]`, `[[worlds]]`, `[[towns]]`,
`[[passages]]`, `[[tabutasks]]`, `[[music]]`, `[[sounds]]`, `[[messages]]`,
`[[effects]]` aliases, `[[bunches]]` and the content type sections for
non-object categories. `[[objects]]` and `[[game_modes]]` are rejected with
`manifest_legacy_mod_schema_section`.

Content pack limits: 1024 files per mod, 16 MiB per file, 64 MiB total,
240-byte relative paths, at most 128 enabled mods.

## 7. Save compatibility

- Type-aware live saves append `VSH1` catalog/pack metadata and a `VSP1`
  footer; unknown Lua objects are dropped in recovery mode with warnings.
- A changed type version is accepted in recovery mode; strict loads reject
  unknown types.
- Physical engine state is stored in `VPH1`/`VSE1` version 2; version 1
  engine-only saves remain loadable.
- Persist durable mod state through replicated objects (`ctx.net.objects`) and
  small values through `ctx.save`/`vangers.save`; anonymous timers and module
  locals are not saved.
- Removing a mod or changing its package hash rejects join on the server and
  can prevent old saves from loading.

## 8. Limits and safety

| Limit | Value |
| --- | --- |
| Enabled mods | 128 |
| Files per mod | 1024 |
| File size | 16 MiB |
| Total mod size | 64 MiB |
| Relative path | 240 bytes |
| Mod name | 32 bytes |
| Object/mode name | 96 bytes |
| Property/slot/setting name | 32 bytes |
| Object types / properties / modes | 64 / 32 / 16 |
| Slots / access / settings per mode | 32 / 32 / 32 |
| `mod:init` / `mod:start` VM instructions | 2,000,000 each |
| Object callback VM instructions | 200,000 |
| Mode `on_tick` / lifecycle VM instructions | 1,000,000 / 500,000 |
| `ctx.log` line | 1024 bytes |
| Active objects per mod | 1024 |

Security rules: all paths are relative and symlink-free; content/manifest
sizes and counts are bounded; Lua has no I/O or clock access; `ctx` and
`vangers` are read-only; a callback error disables only that callback and is
logged.

## 9. Tools and tests

```sh
vangers mod validate mods/example
vangers mod validate mods/example --no-behavior --format json
vangers mod schema mods/example --format toml
vangers mod hash mods/example
vangers mod list mods/
```

- `validate` runs the schema and behavior sandboxes and reports
  `path:line: code: message` diagnostics.
- `schema` prints a deterministic TOML/JSON dump.
- `hash` prints per-mod and package hashes.
- `list` scans a mods directory.

Testing checklist:

1. `vangers mod validate` succeeds for schema and behavior.
2. `vangers mod schema` output is stable and reviewed.
3. Run with `--ext-types=off` to confirm `mod_schema_ext_objects_disabled`
   behavior for a schema-bearing mod.
4. Load the mod with its declared dependencies and verify `vangers.mods`.
5. Exercise callbacks, replica updates, mode transitions and `ctx.log`.
6. Save/load with the exact mod set; verify objects and inventory survive.
7. Check `ctx.diagnostics.report()` for callbacks disabled or dropped events.
