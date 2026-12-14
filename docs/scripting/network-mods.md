# Multiplayer mods: replicated entities and the relay

Status: current implementation reference for the `VANGERS-ENTITIES/3`,
`VANGERS-MODS/1` and `VANGERS-GAMECONFIG/3` extensions. This document describes
how a Lua mod runs a multiplayer mode or a side mod without adding a new C++
game-mode driver.

> **Target API note (revision 6).** The manifest/schema/behavior target is
> specified in [`docs/spec/mod-api/README.md`](../spec/mod-api/README.md).
> Schema 2 uses `mod.toml` with `schema = 2`, `main.lua`, `mod:init` and
> `mod:start`; the older `contract`, `presentation`, `scripted`,
> `replication` and `zone` names are migration aliases, not target terms.
> The feature-level status is tracked in
> [`docs/spec/mod-api/12-refactoring-checklist.md`](../spec/mod-api/12-refactoring-checklist.md).

The short version:

- the server is a relay; it stores, validates and forwards shared state;
- each client runs the same Lua mod locally;
- gameplay state that must survive a host change lives in replicated entities;
- the client that configures the game is the host, and the host is only an
  authority role, not a simulation server;
- `checkpoint_race` and `timed_race` remain C++ reference drivers, while new
  rule kinds are `kind = "scripted"` Lua modes;
- a side mod uses the same entity channel without registering a mode.

The practical, task-oriented version of this document is chapter
[10. Multiplayer mods](manual/en/10-multiplayer.md) of the manual. The wire
formats and the relay implementation are documented in the `vangers-srv`
repository (`docs/protocol.md` and `docs/mod-entities.md`).

## 1. Division of responsibility

| Layer | Owns |
| --- | --- |
| C++ client | transport, entity ids, serialization, schema validation, authority pre-checks, replication, lifecycle events, rendering hooks, legacy snapshots |
| Lua mod | mode rules, object behaviour, scoring, timers, presentation decisions, local hit checks, local damage |
| Relay server | game/player/world registry, manifest and type-registry comparison, typed game config storage, entity store, authority enforcement, visibility filtering, host migration, snapshots |
| Server-side Lua | nothing; the relay never loads mod Lua or simulates gameplay |

The server never decides who wins, never moves a turret and never applies
damage. It only checks that the declared role policy allows the mutation, that
the state matches the sealed schema, and then relays the record to the clients
that are allowed to see it.

## 2. Connection and negotiation sequence

A modded client performs the following sequence before it can play:

```text
TCP handshake (protocol 6)
  -> SERVER_TIME_QUERY with the capability list
  <- SERVER_TIME with the recognised capability tokens
  -> MOD_MANIFEST (game id 0 for a new game, or the selected game id)
  <- MOD_MANIFEST_ACK
  -> ENTITY_TYPES (game id + the sealed type registry)
  <- ENTITY_TYPES_ACK
  -> ATTACH_TO_GAME
  <- ATTACH_TO_GAME_RESPONSE, Z_TIME_RESPONSE, global object replay
  -> GAME_CONFIG_QUERY
  <- GAME_CONFIG_RESPONSE
  -> SET_WORLD
  <- world snapshot, player list, entity snapshot, WORLD_SNAPSHOT_END
```

Important properties:

- capabilities are latched **before attach**; a client that is already in a
  game cannot enable a new extension for that session;
- the manifest and the entity type registry are sent **before** attach;
- for a new game (`game id 0`) the first client freezes its manifest and type
  registry into the game;
- every later client must present exactly the same manifest content and the
  same type registry, or the attach is rejected;
- the typed game config is set once by the configuring client and is then read
  by every client;
- the world snapshot and the entity snapshot are sent per joining player.

The client capability string is:

```text
VANGERS-MODS/1,VANGERS-GAMECONFIG/3,VANGERS-ENTITIES/3
```

The server echoes only the tokens it understands. If a mod is loaded and the
server does not advertise the matching capability, the client refuses the
connection instead of joining a game where its state cannot be replicated.

## 3. Compatibility: what must match

Three independent hashes protect a multiplayer game.

### 3.1 Mod manifest

Every enabled mod contributes one entry:

| Field | Meaning |
| --- | --- |
| `name` | mod name from `mod.toml` |
| `version` | manifest API version as text |
| `content_hash` | hash of the actual mod directory |
| `flags` | `trusted` flag bit |

The per-mod hash covers the mod name, entry path, version, sorted dependencies
and every regular file under the mod directory (relative path, size and bytes).
The aggregate hash is FNV-1a over the sorted entries. A changed Lua file, a
changed content TOML, a changed README or an added file changes the hash. Every
client must install the same mod files, not just the same mod names.

### 3.2 Entity type registry

The sealed registry contains every non-base scripted type that can be
replicated. Each record carries:

- canonical type name and version;
- flags;
- `content_hash` of the type definition (model, behaviour, schema and other
  type fields);
- the declared state schema (field names, types, ranges, text limits, required
  and opaque flags).

The server compares the whole registry, including the schema and content hash.
Changing a type schema without bumping the type version is still a mismatch.
The registry is sorted by name, so symbol ids are deterministic on every
client.

### 3.3 Typed game config

The typed config carries the mode name, mode version, RNG seed, rules hash and
typed fields. The rules hash is FNV-1a over the mode name, version, seed and
sorted fields. The fields include the content mode's `[[game_modes.fields]]`
values, the mode schema hash and the reserved authority fields. A client builds
the same config locally and compares it with the server response. A missing
mode or a changed field rejects the join.

The server does not interpret gameplay fields. It does interpret the reserved
authority fields, because it must enforce them.

## 4. Declaring replicated content

A replicated type is an ordinary scripted content type with a state schema:

```toml
[[objects]]
name = "example:hot_zone_zone"
version = 1

[[objects.state]]
name = "mode"
type = "text"
max_length = 96
required = true
opaque = true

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
name = "z"
type = "int"
min = 0
max = 4096
```

Field rules:

| Attribute | Meaning |
| --- | --- |
| `type` | `int`, `bool` or `text`; default `int` |
| `min` / `max` | inclusive range for `int` |
| `max_length` | `1..256` bytes for `text` |
| `required` | the field must be present in create **and** update |
| `opaque` | the wire type is checked, but the relay does not range-check the value |

The relay validates every create and update before storing it. A missing
required field, a wrong type, an out-of-range integer, a too-long text or an
undeclared field is rejected. A type with an empty schema keeps the legacy
generic limits; a declared schema is strict.

Two field names have relay-level meaning:

- `visibility` — `world` (default), `owner`, `team` or `global`;
- `team` — integer `0..31`; when absent, the owner's player body color is used.

`role` is not a relay-level name, but every mode declares a role field and uses
it for authority. Keep the role value in the replicated state, not only in a
Lua local.

The state schema is part of the type content hash, so all clients must load the
same TOML.

## 5. Declaring a scripted mode

A content mode selects the Lua driver with `kind = "scripted"`:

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

The Lua module registers the same mode name:

```lua
local handlers = {}

function handlers.on_start(ctx) end
function handlers.on_host_start(ctx) end
function handlers.on_tick(ctx) end
function handlers.on_finish(ctx) end

vangers.mode.register("example:hot_zone", handlers)
```

Hooks:

| Hook | When |
| --- | --- |
| `on_start` | once when this client activates the mode |
| `on_host_start` | when this client is or becomes the host, including after migration |
| `on_tick` | every live tick after entity events and before `pre_tick` |
| `on_finish` | once after `vangers.mode.finish(reason)` is accepted |

The context table contains `active`, `host`, `name`, `kind`, `world`,
`world_name`, `map_size_x`, `map_size_y`, `station`, `tick`, `now_ms`,
`role_field`, `finished`, `reason` and `config`. `config` contains the typed
mode fields with the reserved authority/schema fields removed.

`vangers.mode.finish(reason)` is a local presentation request. It does not ask
the server to end the game. Replicate the result entity first, then finish
locally; every client finishes from the replicated result.

## 6. The replicated entity API

`vangers.net` is available only when a network session has attached the entity
sink. In single-player it is absent or `vangers.net.station()` returns `-1`.
Side mods should check this before doing anything:

```lua
local function net_ready()
  return type(vangers.net) == "table"
    and type(vangers.net.station) == "function"
    and vangers.net.station() > 0
end
```

### 6.1 Entity table

`vangers.net.entities(filter)` and `vangers.net.get(id)` return tables with:

| Field | Meaning |
| --- | --- |
| `id` | stable positive u64 id; opaque to Lua |
| `type` | canonical `mod:category/leaf` type name |
| `version` | type version |
| `owner` | owning station (player bind id), not the client id |
| `world` | world id stored with the record |
| `x`, `y` | replicated position |
| `radius` | replicated radius |
| `revision` | incremented by the relay on every accepted update |
| `state` | table of declared state fields |

The table is a copy. Mutating it does not change the replicated record.

### 6.2 Filters

```lua
local zone = vangers.net.entities({ type = "example:hot_zone_zone", limit = 1 })[1]
local mine = vangers.net.entities({ type = "turret:turret", owner = station })
local progress = vangers.net.entities({
  type = "example:snake_checkpoint",
  role = "progress",
  state = { expected = 0 },
})
```

Supported keys:

| Key | Meaning |
| --- | --- |
| `id` | exact entity id |
| `type` | type name; both `mod:leaf` and `mod:category/leaf` match |
| `owner` | exact owner station |
| `world` | exact stored world |
| `role` | exact `role` state field |
| `state` | table of exact state field values |
| `limit` | maximum number of returned records |

Unknown filter keys raise a Lua error. The filter is applied locally to the
locally replicated snapshot; it does not query the server.

### 6.3 Create

```lua
local ok, err = vangers.net.create({
  type = "example:hot_zone_zone",
  -- version = 1,          -- optional; 0/omitted means the sealed local version
  -- world = ctx.world,    -- optional; -1/omitted means the current world
  x = 1500,
  y = map_size_y - 1000,
  radius = 500,
  state = {
    mode = "example:hot_zone",
    role = "zone",
    visibility = "global",
    z = 128,
    scale_percent = 200,
    model = "Teleport",
    label = "Hot Zone",
  },
})
```

Rules:

- `type` is required;
- `version` defaults to the sealed local type version;
- `world` defaults to the current world;
- `x`, `y`, `radius` default to zero;
- `state` is a table of declared fields; values are strings, booleans or
  integers;
- the call returns `true` when the intent is queued, not when the entity
  exists;
- the actual id arrives through the `entity_created` event or a later
  `vangers.net.entities` query;
- the client bridge validates the type, version, state schema and local
  authority before sending; the server validates them again.

Create is idempotent per `(owner, client_seq)` while the entity is alive. The
bridge supplies `client_seq`; Lua never does. Retrying the same create after a
lost response does not duplicate the entity.

### 6.4 Update

```lua
local ok, err = vangers.net.update({
  id = zone.id,
  -- revision = 0,       -- optional; 0/omitted means the stored revision
  x = 1600,
  y = 900,
  radius = 500,
  state = { hold_ms = 1200 }, -- partial: fields not listed keep their value
})
```

Rules:

- `id` is required and must be positive;
- `revision` defaults to the locally stored revision; the server requires the
  exact current revision and increments it on success;
- `x` and `y` must be supplied together or not at all;
- `radius` is optional;
- `state` is partial: listed fields override the stored values, other fields
  are preserved;
- the merged state must still satisfy the schema, including required fields;
- update checks authority for both the stored role and the incoming role, so a
  role rewrite cannot escape a host-only policy;
- a world-visibility entity can only be updated by a player in that world;
  owner/team/global entities can be updated across worlds.

A rejected update does not bump the revision. The next successful update still
uses the old revision.

### 6.5 Delete

```lua
local ok, err = vangers.net.delete(zone.id)
```

Delete checks the stored role's delete authority. The world is not checked, so
an owner can clean up a global turret after changing worlds. Deleting a
missing entity is a local error (`entity not found`).

### 6.6 Events

The session emits these events before `pre_tick` and before mode hooks:

```lua
vangers.events.on("entity_created", function(ev)
  -- ev.id, ev.type, ev.version, ev.owner, ev.world, ev.revision
end)

vangers.events.on("entity_updated", function(ev) end)
vangers.events.on("entity_removed", function(ev) end)
```

The event does not include `state`; call `vangers.net.get(ev.id)` when the
state is needed. A world-enter `ENTITY_SNAPSHOT` record is delivered as
`entity_created`, so a joining client can build its state from the same event
path as a live create.

Events are queued at most 256 per tick. If the queue overflows, the oldest
event is dropped and the session increments a dropped-event counter; do not
rely on an unbounded event history.

### 6.7 Queue and error semantics

`create`, `update` and `delete` each have a separate queue of 32 intents per
tick. The queue is drained after `post_tick` and before live commands are
applied. The return value means "queued":

- `true` — accepted into the local queue;
- `false, error` — rejected before queueing (missing type, bad state value,
  unknown id shape, queue full, missing sink).

Validation that happens while draining (unknown type, local authority, schema
mismatch) is logged through the network log. It is not a `command.result` and
does not produce a Lua return value. If an entity never appears, check the log
and the server log, not the return value of `create`.

## 7. Authority in detail

The mode declares a default and optional per-role rules:

```toml
authority = "self"

[[game_modes.authority_rules]]
role = "checkpoint"
create = "host"
update = "host"
delete = "host"

[[game_modes.authority_rules]]
role = "progress"
create = "self"
update = "self"
delete = "self"

[[game_modes.authority_rules]]
role = "result"
create = "host"
update = "shared"
delete = "host"
```

Values:

| Value | Create | Update | Delete |
| --- | --- | --- | --- |
| `self` | any player may create; the creator becomes the owner | only the owner | only the owner |
| `host` | only the configuring client | only the host | only the host |
| `shared` | any player | any player | any player |

The server stores the policy parsed from the typed game config and checks every
create, update and delete. The C++ client performs the same check before
sending, so an illegal intent usually fails locally and never reaches the
server.

The role is read from the mode's `role_field` (default `role`). A role without
an explicit rule uses the mode default. Side-mod roles therefore work under a
mode whose default is `self`, and are rejected by a mode whose default is
`host` unless the mode declares a rule for them.

### 7.1 Host identity and migration

- The host is the client that successfully called `SET_GAME_DATA` (the client
  that configured the game), not the first player who joined.
- If the host's TCP connection drops, the server keeps the player for a
  60-second restore window. A reconnect with `RESTORE_CONNECTION` restores the
  same station and the host role.
- When the restore window expires, the server removes the player, promotes the
  first remaining player who is in a world (falling back to join order), and
  broadcasts `HOST_CHANGED` with the new station.
- The client sets `network_game_is_host` from `HOST_CHANGED`; the next mode tick
  sees `ctx.host == true` and calls `on_host_start`.
- Leaving only the current world does not change the host.

A new host must resume from replicated state. Keep every durable value in
entities, never in Lua locals:

- the zone or route;
- per-player score/progress;
- the countdown/timer;
- the final result and winner.

### 7.2 Cross-world rules

- A host may create a host-authority entity in another stage world; this is how
  a multi-stage mode prepares the next stage.
- Self/shared creates must use the player's current world.
- A world-visibility entity can only be updated by a player in its world.
- Owner/team/global entities can be updated across worlds.
- Delete does not check the world.

## 8. Visibility

`visibility` is stored in the entity state and controls relay filtering:

| Value | Who receives it | World scope |
| --- | --- | --- |
| `world` (default) | players in the entity's world | current world only |
| `owner` | the owner station | cross-world |
| `team` | players with the same team | cross-world |
| `global` | every player | cross-world |

Team identity is the player body color (`0..31`). An explicit `team` state field
overrides it. A team entity without an explicit team uses the owner's color.

The relay filters create/update/remove packets per viewer and filters the
world-enter snapshot. `world` entities are only sent to players in that world;
the other three are sent across worlds, subject to owner/team filtering.

`global` is useful for state that must survive a world change or be visible to
the owner after leaving the world. It is **not** a rendering instruction: the
C++ world renderer draws scripted records whose `world` matches the current
world. A side mod that uses `global` should still check
`entity.world == vangers.net.world()` before drawing or applying local effects.

## 9. Scripted mode pattern

A scripted mode is a normal `mods/<name>` mod with a content pack and a Lua
module. The host runs the rules; every client runs the same module and can read
the replicated state.

### 9.1 Host-owned world state

The host creates shared world objects once and keeps them in sync:

```lua
local function ensure_host_entities(ctx)
  if not ctx.host then return end
  if not find_first({ type = ZONE_TYPE, limit = 1 }) then
    create_zone(ctx)
  end
  if not find_first({ type = RESULT_TYPE, limit = 1 }) then
    create_result(ctx)
  end
end
```

Use a retry throttle and a small attempt limit. A create can be delayed by the
relay or rejected by authority; retrying every tick floods the 32-intent queue.

### 9.2 Per-player state

Each player owns one record for its own progress:

```lua
local function own_score(ctx)
  return find_first({
    type = SCORE_TYPE,
    state = { station = ctx.station },
    limit = 1,
  })
end
```

With `global` visibility the host can read every player's record; an `owner`
record stays private to its player. The host cannot update another player's
`self` record. That is the intended split: a player is authoritative for its
own progress, the host is authoritative for shared objects.

### 9.3 Shared result

A result record with `update = "shared"` lets any surviving client finalize the
match if the host stops ticking:

```lua
vangers.net.update({
  id = result.id,
  state = { finished = 1, winner = best_station },
})
```

Store the winner as a **station id**, never a player name. Names are localised,
may change and are not unique. `ctx.station` is the local station; compare it
with the stored winner to show "you won" versus "station N won".

After the result is replicated, each client waits a short presentation delay
and calls `vangers.mode.finish("score_target")`. The server does not end the
game; the local finish transition is enough.

### 9.4 Compass, spawn and messages

- `vangers.mode.set_compass(x, y, world)` feeds the legacy compass. Keep it on
  the visible zone/target entity, not on a Lua-only coordinate.
- `vangers.mode.set_spawn(x, y)` feeds the spawn override for the current mode.
- `vangers.mode.message(text)` shows a transient world/HUD message.
- `vangers.mode.config(name)` reads one typed mode field; `nil` when absent.
- `vangers.mode.context()` returns the current context table.

These are presentation/legacy hooks. They do not replicate anything.

## 10. Side mods

A side mod is a mod that does not register `vangers.mode`. It can run next to
checkpoint, timed and scripted modes because it owns its content types and
roles.

The `turret` mod is the reference implementation:

- `input.key` deploys a turret in front of the local mech;
- the turret and fireballs are replicated entities with `turret:turret` and
  `turret:fireball` types;
- the owner updates fireball positions; every client simulates their motion
  locally for hit detection;
- the client whose player is hit calls `vangers.game.command.damage`;
- the normal shell update replicates the resulting armor change;
- the turret is `global` so the owner can clean it up after a world change, but
  it is only drawn in the current world.

Rules for a side mod:

1. Check `vangers.net.station() > 0`; do nothing in single-player.
2. Declare every replicated type and role in your own content pack.
3. Do not call `vangers.mode.register`.
4. Use `world.tick` and `input.key`; do not assume a mode context exists.
5. Keep durable state in entities, not in module locals.
6. Let the owner update its own objects; other clients only read/simulate.
7. Clean up on world change, death or redeploy; use `owner`/`global` visibility
   so the owner can still see the record.
8. Keep the number of active records bounded; the renderer and the relay both
   have limits.

Side-mod roles use the active mode's default authority. Under
`authority = "self"` a player may create and own its turret. A mode with a
host-only default rejects the turret unless it declares a rule for the turret
roles.

## 11. Worked example: hot zone (legacy schema 1)

The legacy reference mode `example:hot_zone` now lives in
`tests/script_fixtures/legacy_mods/example/hot_zone.lua`; the shipped
`scripts/mods/example` is schema 2 and uses `example:control_point` instead.
The legacy mode demonstrates a complete scripted schema 1 mode:

- the host creates one `example:hot_zone_zone` record (`global`, host-only
  create/update/delete);
- every player creates one `example:hot_zone_score` record (`global`, self-only)
  with `station`, `hold_ms` and `target_ms`;
- the local player accumulates hold time while inside the 500-unit zone, keeps
  a local accumulator so a slow relay echo cannot reset it, and mirrors it to
  the replicated score at most twice per second;
- every client scans the replicated scores; the first score that reaches its
  target wins;
- any client may update the `example:hot_zone_result` record (`shared` update)
  with `finished = 1` and the winning station;
- clients show the winner for 2.5 seconds and call
  `vangers.mode.finish("score_target")`;
- the zone defaults to `(1500, map_size_y - 1000)`, i.e. 1000 units above the
  lower world border, and an explicit `zone_y` overrides it;
- a new host resumes from the zone/score/result records instead of replaying
  history.

The mode uses `vangers.mode.set_compass` on the zone record, so every client
sees the same target even if the zone was created by an earlier host.

## 12. Worked example: turret

The turret side mod shows the owner-simulation pattern:

- pressing `Y` removes the player's previous turret and creates a new one 160
  units in front of the mech;
- the turret record stores `z = 0` (ground level) and a 48-unit radius;
- every two seconds the owner creates eight `turret:fireball` records in a
  radial pattern, with `z` spread from 8 to 56 so the volley crosses the mech
  body instead of flying above it;
- each fireball stores `angle`, `speed`, `damage_percent` and a fallback
  `damage`;
- every client simulates fireball motion locally; the owner sends position
  updates about every 50 ms;
- each client checks its own player against every fireball and calls
  `vangers.game.command.damage(player.id, max_armor * 10 / 100)`;
- damage is applied to the local player's armor directly, bypassing the energy
  shield; zero armor enters the normal `VangerUnit` death/respawn path;
- the owner deletes the turret after 120 seconds or when it changes world;
- the mod does not register a mode and loads next to the example modes.

The fireball's `damage_percent` is replicated so every client agrees on the
damage value even if its local actor snapshot is stale.

## 13. Testing and debugging

### 13.1 Automated coverage

The client repository covers the network layer with:

- `script_live_session` — entity API, filters, queues, turret and hot-zone
  integration;
- `script_game_mode` — side-mod content coexistence and mode parsing;
- `network_game_mode_runtime`, `network_game_config`, `network_entity`,
  `network_entity_store`, `network_mod_manifest`, `script_live_network`,
  `script_types`.

The server repository covers the relay with unit tests for manifests, type
registries, typed config, authority, visibility, idempotent creates, host
migration, cleanup, event-log replay and a two-client snake acceptance test.

### 13.2 Manual two-client checklist

1. Start the server and two clients with the same mod set.
2. Create a game on client A and configure the modded mode.
3. Join with client B; both must pass the manifest, type registry and game
   config checks.
4. Enter the world; verify the entity snapshot creates the zone/checkpoints.
5. Verify a host-only create from client B is rejected.
6. Verify a self-owned progress update from client B is relayed to A.
7. Kill client A; after the restore window, B must become host and
   `on_host_start` must create missing host entities.
8. Verify the shared result can be finalized by B after A is gone.
9. Change world on both clients; verify `global` records survive and the
   renderer only draws current-world records.
10. Deploy a turret; verify both clients see it and only the owner updates the
    fireballs.

### 13.3 Common failures

| Symptom | Likely cause |
| --- | --- |
| `server does not support mod entities` | server lacks `VANGERS-ENTITIES/3` |
| `different mod manifest` | mod files differ, not just names/versions |
| `different entity type registry` | type schema, model, behavior or content hash differs |
| `game mode is not installed` | client lacks the mode content pack |
| `different game configuration` | mode fields, authority or schema hash differ |
| `create` returns true but no entity appears | local/server authority, world or schema rejection; check logs |
| `entity not found` on update | update arrived before the create echo, or the entity was deleted |
| host-only create rejected | this client is not the configuring host |
| progress update rejected | self role, not the owner |
| global record not drawn | renderer only draws the current world; filter by `entity.world` |

## 14. Limits

| Limit | Value |
| --- | --- |
| Replicated entity types per game | 256 |
| Live entities per game | 4096 |
| State fields per entity | 64 |
| Schema fields per type | 64 |
| Type name | 96 bytes |
| Field name | 96 bytes |
| Text field | 256 bytes |
| Queued creates per tick | 32 |
| Queued updates per tick | 32 |
| Queued deletes per tick | 32 |
| Entity events per tick | 256 |
| Typed config fields | 64 |
| Config name / text | 64 / 256 bytes |
| Mod manifest entries | 64 |
| Mod name / version | 96 / 32 bytes |

The server also bounds its entity event log to 4096 retained events and folds
older events into a compact base snapshot. The log is for diagnostics and
replay validation; it is not exposed as a Lua API.

## 15. Design rules

- The server is a relay. If a rule needs to survive a host crash, it must be
  represented in replicated entities.
- The host is a role. Never assume the host is the server or that it will stay
  alive.
- Store the winner as a station id, never a player name.
- Keep every replicated record bounded and clean it up. A dead turret or an old
  zone is still a record that every client must filter.
- Do not mutate another player's self-owned record. Use a shared result record
  or a host-owned aggregate.
- Treat `true` from `create`/`update`/`delete` as "queued". Observe the entity
  events and the logs for the real outcome.
- Replicate only what other clients need. Local timers and presentation state
  can stay in Lua; scoring, ownership and results must not.
- Test with the exact mod files on every client, then kill the host and verify
  that a surviving client can finish the match.
