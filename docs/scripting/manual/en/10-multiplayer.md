# 10. Multiplayer mods

This chapter is the practical guide to running Lua gameplay in a network game.
It covers scripted game modes and side mods built on replicated entities.

The detailed reference for hashes, wire formats, authority and the relay
implementation is [`../../network-mods.md`](../../network-mods.md). The server-side
view is documented in the `vangers-srv` repository under `docs/`.

## 1. What a multiplayer mod can do

A multiplayer mod is still an ordinary mod: a directory under
`<script-root>/mods/<name>/` with `mod.toml`, an entry module and optional
content packs. What changes is where durable state lives.

| Task | Where it lives |
| --- | --- |
| Rules, scoring, timers, presentation decisions | Lua module |
| Shared world objects (zone, checkpoint, timer) | replicated entity |
| Per-player progress/score | replicated entity owned by that player |
| Final result and winner | replicated entity |
| Local animation, HUD text, compass target | Lua locals plus `vangers.mode` calls |

The server stores, validates and relays entities. It does not run Lua and does
not decide the winner.

There are two shapes:

- **scripted mode** — a content mode with `kind = "scripted"` and a Lua module
  registered through `vangers.mode.register`;
- **side mod** — a mod that does not register a mode and runs next to whatever
  mode is active.

Both use the same `vangers.net` entity channel.

## 2. Prerequisites

- The server must advertise `VANGERS-MODS/1`, `VANGERS-GAMECONFIG/3` and
  `VANGERS-ENTITIES/3`.
- Every client must install exactly the same mod files. The manifest hashes the
  whole mod directory, including Lua files, TOML packs and README files.
- The mod types must be declared in a content pack with a state schema.
- A scripted mode must be selected when the game is configured.
- A side mod needs a network game; in single-player it should do nothing.

The client refuses to join with a clear error when the server or another client
uses a different manifest, entity type registry or typed game config.

## 3. Declaring replicated types

Add a state schema to the object type:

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

Rules:

- every replicated type needs a schema; an empty schema keeps the generic
  limits but is not validated against declared fields;
- `required` fields must be present in both create and update;
- `opaque` checks the wire type but not the value range;
- the schema is part of the type content hash, so changing it requires the same
  change on every client;
- keep `role` in the state if the mode uses authority rules.

Two field names are special:

- `visibility` — `world` (default), `owner`, `team` or `global`;
- `team` — `0..31`; defaults to the owner's body color.

## 4. Scripted mode

### 4.1 Content declaration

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

`kind = "checkpoint_race"` and `kind = "timed_race"` are the C++ reference
drivers. New rule kinds use `kind = "scripted"`; no new C++ driver is needed.

### 4.2 Lua registration

```lua
local handlers = {}

function handlers.on_start(ctx)
  -- this client activated the mode
end

function handlers.on_host_start(ctx)
  -- this client is or became the host
end

function handlers.on_tick(ctx)
  -- every tick, after entity events, before pre_tick
end

function handlers.on_finish(ctx)
  vangers.log("finished", ctx.reason)
end

vangers.mode.register("example:hot_zone", handlers)
```

The context contains `active`, `host`, `name`, `kind`, `world`, `world_name`,
`map_size_x`, `map_size_y`, `station`, `tick`, `now_ms`, `role_field`,
`finished`, `reason` and `config`.

`config` contains the mode's typed fields. The reserved authority and schema
fields are not included.

### 4.3 Host and players

The host is the client that configured the game. It creates shared world
objects:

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

Each player creates its own progress record:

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

With `global` visibility the host can read every player's record; an `owner`
record stays private. The host cannot update another player's self-owned
record. That is the intended split.

### 4.4 Finish

`vangers.mode.finish(reason)` is a local presentation request. It does not end
the game on the server. Replicate the result first:

```lua
vangers.net.update({
  id = result.id,
  state = { finished = 1, winner = best_station },
})
```

Then every client reads the result, shows the winner and finishes locally after
a short delay. Store the winner as a station id, not a player name.

## 5. Side mod

A side mod does not register a mode. It uses events and the entity channel:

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

Rules for side mods:

1. Check `vangers.net.station() > 0`; do nothing in single-player.
2. Use your own namespaced content types and roles.
3. Do not call `vangers.mode.register`.
4. Use `world.tick`/`input.key`; do not assume a mode context exists.
5. Let the owner update its objects; other clients only read and simulate.
6. Clean up on world change, death or redeploy.
7. Keep the number of records bounded.

Side-mod roles fall back to the active mode's default authority. Under
`authority = "self"` a player may create and own its turret. A host-only default
rejects it unless the mode declares a rule for the turret roles.

## 6. Authority and visibility

| Authority | Create | Update | Delete |
| --- | --- | --- | --- |
| `self` | any player; creator becomes owner | owner only | owner only |
| `host` | configuring host only | host only | host only |
| `shared` | any player | any player | any player |

The mode declares a default and per-role rules. The server enforces them; the
client checks them before sending.

| Visibility | Who receives it | Cross-world |
| --- | --- | --- |
| `world` | players in the entity's world | no |
| `owner` | the owner station | yes |
| `team` | players with the same team | yes |
| `global` | every player | yes |

`global` is not a rendering instruction. The renderer only draws records whose
`world` matches the current world. Filter by `entity.world` before drawing or
applying local effects.

## 7. Host migration

If the host's TCP connection drops, the server keeps the player for a 60-second
restore window. A reconnect restores the same station and host role. When the
window expires, the server promotes the first remaining player in a world and
sends `HOST_CHANGED`.

The new host receives `ctx.host == true` and `on_host_start` runs. It must
resume from replicated entities:

- the zone/route;
- every player's progress;
- the timer;
- the result.

Do not replay history from Lua locals. A new host may not have seen the old
host's local state.

A useful pattern is a result record with `update = "shared"` so any surviving
client can finalize the match if the host stops ticking. The host still creates
the result record; the shared update policy lets a survivor write the winner.

## 8. Entity API summary

```lua
vangers.net.entities(filter)  -- array of entity tables
vangers.net.get(id)           -- entity table or nil
vangers.net.create(request)   -- true, error?  (queued)
vangers.net.update(request)   -- true, error?  (queued)
vangers.net.delete(id)        -- true, error?  (queued)
vangers.net.station()         -- local station or -1
vangers.net.world()           -- current world or -1
vangers.net.map_size()        -- width, height
```

Entity fields: `id`, `type`, `version`, `owner`, `world`, `x`, `y`, `radius`,
`revision`, `state`.

Filters: `id`, `type`, `owner`, `world`, `role`, `state`, `limit`. Type filters
accept both `mod:leaf` and `mod:category/leaf`.

Create defaults: type version from the sealed registry, world from the current
world, zero position/radius. Update supports partial state, optional `x`/`y`
(together) and optional `radius`. Delete checks the stored role's delete
authority.

Events: `entity_created`, `entity_updated`, `entity_removed`, delivered before
mode hooks and `pre_tick`. They carry `id`, `type`, `version`, `owner`, `world`
and `revision`; read `state` with `vangers.net.get(id)`.

`true` means "queued", not "created". The real id arrives through
`entity_created` or a later query. Local validation failures are logged; they
are not `command.result`.

## 9. Testing

Automated tests:

```sh
ctest --test-dir build -R "script_live_session|script_game_mode|network_" \
  --output-on-failure
```

The server repository has a two-client snake acceptance test and unit tests for
manifests, type registries, authority, visibility, host migration and cleanup.

Manual two-client checklist:

1. Start the server and two clients with the same mods.
2. Client A creates and configures the game; client B joins.
3. Both pass the manifest, type registry and game config checks.
4. Enter the world and verify the entity snapshot.
5. A host-only create from B is rejected.
6. A self-owned progress update from B reaches A.
7. Kill A; after the restore window B becomes host and creates missing
   entities.
8. B finalizes the shared result.
9. Change world; `global` records survive, rendering stays world-scoped.
10. Deploy a side-mod object; both clients see it and only the owner updates it.

## 10. Troubleshooting

| Symptom | Likely cause |
| --- | --- |
| `server does not support mod entities` | server lacks `VANGERS-ENTITIES/3` |
| `different mod manifest` | mod files differ |
| `different entity type registry` | type schema/model/behavior/content hash differs |
| `game mode is not installed` | client lacks the mode pack |
| `different game configuration` | mode fields, authority or schema hash differ |
| create returns true but no entity | authority, world or schema rejection; check logs |
| `entity not found` on update | create echo not applied yet, or entity deleted |
| host-only create rejected | this client is not the configuring host |
| progress update rejected | self role, not the owner |
| global record not drawn | renderer only draws the current world |

## 11. Limits

| Limit | Value |
| --- | --- |
| Entity types per game | 256 |
| Live entities per game | 4096 |
| State fields per entity | 64 |
| Schema fields per type | 64 |
| Type/field name | 96 bytes |
| Text field | 256 bytes |
| Queued creates/updates/deletes per tick | 32 each |
| Entity events per tick | 256 |
| Typed config fields | 64 |
| Mod manifest entries | 64 |

## 12. Design rules

- The server is a relay; durable rules belong in replicated entities.
- The host is a role, not a server. It can disappear.
- Store winners as station ids.
- Keep records bounded and clean them up.
- Do not rewrite another player's self-owned record.
- Treat `true` as "queued" and observe events/logs.
- Replicate only what other clients need.
- Test with the exact same mod files, then kill the host.
