# 02. Host API reference

Every initialized `ScriptEngine` installs the global `vangers` table before any
script chunk runs.

## 1. The `vangers` table

| Field | Type | Value |
| --- | --- | --- |
| `vangers.api.version` | always | integer API generation, currently `2` |
| `vangers.api.engine_version` | string | `"0.2.0"` |
| `vangers.log` | function | host logger |
| `vangers.diagnostics` | table | VM stats, profiler and console helpers |
| `vangers.api.require` | function | deterministic module loader (installed by `ScriptHost`) |
| `vangers.events` | table | event subscriptions |
| `vangers.timer` | table | tick timers |
| `vangers.rng` | table | deterministic random streams |
| `vangers.save` | table | persistent script state |
| `vangers.fx` | table | transient effect intents |
| `vangers.audio` | table | transient audio/music intents |

Hosts add more tables later:

- `vangers.content.data`, `vangers.content.types`, `vangers.content.packs`, `vangers.content.text`, `vangers.content.toml` by `GameData::RegisterLua`;
- `vangers.world` by `HeadlessWorld::RegisterLua` or `LiveScriptSession::RegisterLua`;
- `vangers.worlds`, `vangers.tabutask`, `vangers.net`, `vangers.input`, `vangers.multiplayer_mode`, `vangers.fx`, `vangers.audio` by `LiveScriptSession`.

Scripts may add their own tables under `vangers` (for example
`vangers.mods.example`). They must not replace host-provided fields such as
`vangers.events` or `vangers.save`.

### 1.1 String coercion

APIs that take names use Lua's string checks. Lua numbers are coerced to strings,
so `vangers.events.on(5, fn)` behaves like `on("5", fn)`. Do not rely on numeric
coercion for names or save keys; pass real strings.

## 2. `vangers.log`

```lua
vangers.log(value1, value2, ...)
```

- Accepts any number of arguments.
- Converts each argument with Lua `tostring` semantics, including
  `__tostring`.
- Joins arguments with one tab character and appends a newline.
- Writes the line to standard error with a `[lua] ` prefix.
- Returns no values.
- Errors raised by `__tostring` propagate to the caller.

`print` is not available. The logger is synchronous; do not use it for
high-frequency spam.

## 3. `vangers.diagnostics`

| Function | Returns | Description |
| --- | --- | --- |
| `stats()` | table | `memory_used`, `memory_peak`, `instructions`, `calls`, `errors`, `memory_limit`, `instruction_budget` |
| `eval(chunk)` | value | compile and run one chunk, return its first result |

`eval` runs in the same sandbox and under the same instruction hook as normal
scripts. Compilation and runtime errors propagate. It is a developer-console
primitive, not a gameplay API.

The Lua helpers from `core/diagnostics` are described in chapter 01.

## 4. `vangers.events`

| Function | Returns | Description |
| --- | --- | --- |
| `on(name, callback[, id])` | nothing | subscribe with an optional stable id |
| `clear([name])` | nothing | remove one event or all events |

Rules and payloads are in chapter 01. Named subscriptions are saved as metadata
in `VTS1`; callbacks are never serialized.

The live bridge also emits `input.key` for platform key transitions. The event
is buffered and delivered at the start of the next live tick, before `pre_tick`:

```lua
vangers.events.on("input.key", function(ev)
	if ev.down and not ev.is_repeat and ev.name == "X" then
		-- ev.scancode, ev.name, ev.down, ev.is_repeat
	end
end)
```

Gamepad buttons mapped to keys produce the same event. The buffer holds at most
64 events per tick; older events are dropped on overflow.

## 5. `vangers.timer`

| Function | Returns | Description |
| --- | --- | --- |
| `after(delay, callback[, name])` | integer id | run once after `delay` ticks |
| `every(delay, callback[, name])` | integer id | run every `delay` ticks |
| `cancel(id)` | nothing | cancel a timer |

Rules are in chapter 01. Named timers keep their schedule across save/load.

## 6. `vangers.rng`

Deterministic, independent, named random streams. The modern implementation is
a 32-bit xorshift generator, not a cryptographic generator. Legacy streams
reproduce the original 31-bit `RND()` state update.

### 6.1 Modern streams

| Function | Returns | Description |
| --- | --- | --- |
| `int(name, limit)` | integer `0 .. limit-1` | next value from a stream |
| `float(name)` | number in `[0, 1)` | next value divided by `2^32` |
| `seed(name, seed)` | nothing | set the 32-bit stream state |
| `get_state(name)` | integer `0 .. 2^32-1` | read the stream state |
| `set_state(name, value)` | nothing | write the stream state |
| `stream(name)` | table | bound stream object |

Rules:

- `name` must be a string. Streams with different names are independent.
- `limit` must be a positive integer. Zero or negative raises an error.
- A stream is created on first use and seeded from an FNV-1a hash of its name.
- `seed`/`set_state` accept a 32-bit value. Zero is normalized to
  `0x9E3779B9` so the generator never enters the all-zero state.
- `int` uses modulo reduction; there is a small modulo bias. Do not use it for
  cryptography or statistical work.
- `ResetRandomStreams()` clears all streams; the next access reseeds from the
  name.

### 6.2 Legacy `RND()` compatibility

| Function | Returns | Description |
| --- | --- | --- |
| `legacy_int(name, limit)` | integer `0 .. limit-1`, or `0` when `limit == 0` | advance and reduce a legacy stream |
| `legacy_float(name)` | number in `[0, 1)` | legacy state divided by `2^31` |
| `legacy_get_state(name)` | integer `0 .. 2^32-1` | read the raw legacy state |
| `legacy_set_state(name, value)` | nothing | write the raw legacy state |
| `legacy(name)` | table | bound legacy stream object |

Rules:

- The legacy algorithm advances the state even for `RND(0)`, then returns zero.
  `legacy_int(name, 0)` preserves that behavior.
- Zero is a valid absorbing legacy state. `legacy_set_state(name, 0)` is not
  normalized, unlike the modern `set_state`.
- Seed a ported domain with the original `RNDVAL` through
  `legacy_set_state`. Do not mix modern and legacy draws on the same name; they
  use separate stream maps.
- A legacy stream is created on first use and seeded from a 31-bit FNV-1a hash
  of its name. Name streams per domain (`shop.price`, `shop.stock`, `ai.start`)
  so call-order changes stay local.

Call-order mapping used by the shipped rules:

| Domain | Legacy order | Named stream | Lua |
| --- | --- | --- | --- |
| Shop price word | `RND(3)`, `RND(2)` | `shop.price` | `vangers.rules.trade.price_word(rnd:int(3), rnd:int(2))` |
| Shop stock | `RND(5)` | `shop.stock` | `vangers.rules.trade.stock_quantity(rnd:int(5))` |
| Starting mech offset | `RND(MAX_MECHOS_CONSTRACTOR)` | `start.mech` | `vangers.rules.legacy.start_mech_offset(rnd, count)` |
| Passenger wait reset | `RND(5)`, then `RND(3)` only when still waiting | `town.passengers` | `vangers.rules.legacy.passenger_reset(rnd, wait)` |
| Fly-farmer corn | `RND(5) + 1` | `loot.corn` | `vangers.rules.legacy.fly_farmer_param(rnd)` |
| Crypt item offset | `RND(icount)` | `loot.crypt` | `vangers.rules.legacy.crypt_item_index(rnd, count)` |

### 6.3 Bound stream objects

```lua
local stream = vangers.rng.stream("shop")
stream:seed(12345)
local a = stream:int(100)
local b = stream:float()
local state = stream:get_state()
stream:set_state(state)
```

The methods capture the stream name and must be called with colon syntax. Two
tables from `vangers.rng.stream(name)` share the same underlying stream state.

| Method | Equivalent |
| --- | --- |
| `stream:int(limit)` | `vangers.rng.int(name, limit)` |
| `stream:float()` | `vangers.rng.float(name)` |
| `stream:seed(seed)` | `vangers.rng.seed(name, seed)` |
| `stream:get_state()` | `vangers.rng.get_state(name)` |
| `stream:set_state(value)` | `vangers.rng.set_state(name, value)` |

### 6.4 Determinism rules

- Use named streams for separate systems (`shop`, `ai`, `worldgen`, `loot`).
- Do not share one stream across unrelated systems if replay order can change.
- Seed explicitly when a replay or save must reproduce a sequence.
- RNG streams are not part of `VSS1`; the live save stores them in `VRS1`, and
  headless bundles include `VRS1`.
- For custom hosts, persist stream states through `vangers.save`:

```lua
local state = vangers.rng.get_state("shop")
vangers.save.set("rng.shop", state)

local restored = vangers.save.get("rng.shop")
if restored then
	vangers.rng.set_state("shop", restored)
end
```

- `math.random` and `math.randomseed` are removed.

## 7. `vangers.save`

`vangers.save` is a per-VM key/value registry for small persistent gameplay
flags. It is the only Lua state that survives a save/load round-trip by default.

### 7.1 Functions

| Function | Returns | Description |
| --- | --- | --- |
| `set(key, value)` | nothing | store a value by string key |
| `get(key)` | value or `nil` | read a value |
| `clear()` | nothing | remove all saved values |

Rules:

- `key` must be a string. `value` may be any Lua value at `set` time, but only
  serializable values can later be written by `SaveState()`.
- `set(key, nil)` removes the key.
- Values are stored by reference. Mutating a table after `set` changes what a
  later `SaveState()` serializes.
- `get` on a missing key returns `nil`.
- `clear` replaces the registry with a new empty table.

### 7.2 Supported serialized values

| Lua value | Serialized |
| --- | --- |
| `nil` | yes, as a value; setting a key to nil removes it |
| boolean | yes |
| integer | yes, signed 64-bit |
| non-integer number | yes, IEEE-754 double, bit-exact |
| string | yes, up to 16 MiB |
| table | yes, with string or integer keys |

Constraints:

- table keys must be strings or integer-subtype numbers; other key types are
  rejected;
- floating-point numeric keys, including `1.0`, are rejected even when their
  value is integral;
- nesting depth is limited to 32 levels;
- each table is limited to 100,000 entries;
- strings are limited to 16 MiB;
- cycles are rejected;
- functions, userdata, threads and other non-data values are rejected;
- a table referenced from two places is serialized twice; table identity is not
  preserved;
- table entries are sorted by serialized key bytes, so equal data produces
  identical bytes across runs and platforms.

Validation happens during `SaveState()`, not during `set()`. A script can store
a function and only discover the problem when the host saves. Do not store
functions, userdata or live game objects.

### 7.3 Format `VSS1`

```text
"VSS1"                 4-byte magic
uint32 version         little-endian, currently 1
<serialized value>     root must be a table
```

Serialized values use one-byte tags:

| Tag | Meaning |
| --- | --- |
| `N` | nil |
| `B` | boolean, one byte |
| `I` | 64-bit signed integer, little-endian |
| `D` | IEEE-754 double, bit pattern little-endian |
| `S` | string: uint32 byte length plus bytes |
| `T` | table: repeated key/value entries, terminated by `E` |

Table keys use the `S` or `I` encoding only. Entries are sorted by encoded key
bytes before writing; the format is deterministic for equal data.

### 7.4 Runtime state `VTS1`

`ScriptEngine::SaveRuntimeState` writes named timers and named subscriptions:

```text
"VTS1"                 4-byte magic
uint32 version         currently 1
uint64 base_tick       engine tick at save time
uint32 timer_count
  uint32 name_len, bytes
  uint8  repeating
  uint64 interval
  uint64 remaining     ticks from base_tick to next fire
uint32 subscription_count
  uint32 event_len, bytes
  uint32 name_len, bytes
```

- `base_tick` restores the engine tick baseline, so a save taken at tick `T`
  does not fire a timer early after loading.
- Named timers are sorted by name. On load, a matching registered timer adopts
  `base_tick + remaining`, `interval` and `repeating`. If the script has not
  registered the timer yet, the record is kept pending and applied when a timer
  with that name is created.
- Subscription records are metadata only; scripts must re-register the same
  event/id pair. Unmatched records are ignored.
- Unnamed timers and subscriptions are not written.

### 7.5 Versioned records and migrations

`vangers.api.require("core/save_schema")` adds:

| Function | Returns | Description |
| --- | --- | --- |
| `schema(name, version)` | current version | register/raise a schema version; downgrade fails |
| `migrate(name, from_version, fn)` | next version | register a one-step migration |
| `set_versioned(key, version, value)` | version | store `{ version, data }` |
| `version(key)` | version or `nil` | stored version (raw values count as 1) |
| `get_versioned(key, target, fallback)` | data, version | apply migrations up to `target` |

Recommended pattern:

```lua
vangers.save.schema("quest", 2)
vangers.save.migrate("quest", 1, function(old)
	return { step = old.step or 1, visited = old.visited or {} }
end)

local quest = vangers.save.get_versioned("quest", 2, { step = 1 })
vangers.save.set_versioned("quest", 2, quest)
```

Migrations run on read, one version per callback. Missing steps or a save newer
than the target raise errors. The host does not apply migrations automatically;
game initialization decides when to read versioned keys. Values are ordinary
nested tables, so `VSS1` needs no format change.

Keep saved data small: flags, counters, quest steps, short lists. Do not store
copies of `vangers.content.data`, large caches, per-frame snapshots or references to
live actors.

### 7.6 Load order

The host should load state after VM initialization and before gameplay chunks,
so scripts can read restored values during initialization:

```cpp
engine.Initialize();
engine.LoadState(saved_script_state);
data.RegisterLua(engine);
world.RegisterLua(engine);
host.Load("live/init.lua");
```

The live bridge instead creates a fresh session after a save load and applies
the saved registry before the next tick; modules re-register their callbacks.

## 8. `vangers.fx`

Transient effect intents. The host drains the queue after the Lua phase and
clears it; requests never enter save state or replay hashes.

```lua
local id, err = vangers.fx.request("effect", "explosion", {
	effect_id = 3,
	power = 65536,
	placement = "center",
	x = 100,
	y = 200,
})
local pending = vangers.fx.pending()
vangers.fx.clear()
```

- `kind` is `effect`, `deform` or `crater`; `name` is 1..64 bytes.
- `x`/`y` are integers in `[-1000000, 1000000]`; `power` is
  `0..2^31-1`; `effect_id` is `0..255`; `placement` is empty, `none`, `center`,
  `up` or `down`.
- At most 64 requests are queued. Invalid input returns `nil, error`; the queue
  is unchanged.
- `pending()` returns fresh copies.
- The live bridge applies at most 16 effects per tick; the rest are counted as
  dropped.
- `effect` requests map to `EffD.CreateExplosion`; deform/crater requests are
  currently dropped by the live sink.

## 9. `vangers.audio`

Transient audio intents with the legacy distance attenuation parameter.

```lua
local id, err = vangers.audio.request("explosion_cruster", 128)
local music_id, music_err = vangers.audio.play_music("ST_INTRO")
local pending = vangers.audio.pending()
vangers.audio.clear()
```

- `request(name, distance)` queues an effect intent; `name` is 1..64 bytes and
  `distance` is an optional integer in `[0, 1000000]` (default 0).
- `play_music(name)` queues a music intent. The live sink resolves the name
  through the sealed music catalog: legacy `ST_*` names, numeric track ids,
  canonical `base:music/...` names and mod tracks such as `example:theme`.
- At most 32 requests are queued. Invalid input returns `nil, error`.
- `pending()` returns fresh copies and includes `kind` (`effect` or `music`).
- The live bridge applies at most 8 audio requests per tick; the rest are
  counted as dropped.
- Supported effect names map to `StartEFFECT`: `explosion_cruster`,
  `explosion`, `collision`, `shot`, `pick`, `drop`, `crash`, `thunder`,
  `checkpoint`. Unknown names are dropped and reported.
- Pack `[[sounds]]` entries are resolved by name and played from their `.wav`
  file. Pack `[[music]]` entries are resolved by `play_music`.

## 10. `vangers.api.require`

```lua
local pkg = vangers.api.require("rules.trade")
```

See chapter 01 for the full loader semantics. A module can return any value;
`require` returns it. A module without a return value yields `true`.

## 11. `vangers.commands` (batch queue)

`scripts/core/commands.lua` adds a generic validated batch queue on top of any
host command table. It does not apply commands itself: `flush()` forwards each
command to the backend, and the host still performs authoritative state checks.

```lua
vangers.api.require("core/commands")

local queue = vangers.commands.new(vangers.world.command)
assert(queue:add_item(actor_id, "RUBBOX", 1))
assert(queue:move(actor_id, 1024, 1024))

local results = queue:flush()
for _, result in ipairs(results) do
	if not result.applied then
		vangers.log("rejected", result.type, result.error)
	end
end
```

### 11.1 Queue API

| Function | Returns | Description |
| --- | --- | --- |
| `vangers.commands.new(backend[, options])` | queue | `backend` is a command table or `nil`; `options.limit` defaults to 64 |
| `queue:push(type, ...)` | `true` or `false, error` | validate and append a command |
| `queue:add_item(...)` etc. | `true` or `false, error` | generated methods for every supported type |
| `queue:size()` / `#queue` | integer | pending command count |
| `queue:flush()` | array or `nil, error` | submit all pending commands in order |
| `queue:results()` | array | results of the last successful `flush()` |
| `queue:clear_results()` | `true` | drop the last result set |
| `queue:clear()` | `true` | drop pending commands |
| `queue:set_backend(backend)` | `true` | replace or clear the backend |
| `vangers.commands.validate(type, ...)` | table or `nil, error` | run cheap checks without queueing |
| `vangers.commands.names()` | array | sorted supported type names |

### 11.2 Supported types

| Type | Arguments |
| --- | --- |
| `add_item`, `remove_item`, `buy`, `sell`, `restock_item`, `assort_item` | `actor_id, item, count` |
| `buy_mech`, `sell_mech` | `actor_id, mech` |
| `restock_mech` | `actor_id, mech, count` |
| `set_stage` | `actor_id, stage` |
| `set_energy`, `set_oxygen` | `actor_id, value` |
| `move` | `actor_id, x, y` |
| `enter_town`, `travel`, `universe_enter_town`, `universe_travel` | `actor_id, target` |

### 11.3 Validation and results

- `actor_id` must be a positive integer; `x`/`y` are integers in
  `-1000000..1000000`.
- Item, mech and destination names are 1..64 bytes and must not contain NUL.
- Item counts are integers in `1..100`; stage is `0..15`; energy/oxygen values
  are integers in `0..1000000`.
- Integer arguments are strict: Lua floats such as `1.0` are rejected.
- A full queue rejects the next command; limits apply per queue object.
- `flush()` preserves order and clears the pending list. Each result contains
  the validated fields plus `type`, `applied` and `error`.
- A backend function that returns `false, message`, `nil`, a table
  `{ applied = bool, error = text }`, or raises an error is converted into a
  result; a backend error does not stop following commands.
- With no backend, `flush()` returns `nil, error` and keeps pending commands.
- The backend must expose functions with the canonical type names. Live scripts
  can pass `vangers.world.command` directly.

This queue performs only cheap shape/range checks. The live bridge additionally
checks actor existence and game state at submission, then the command sink
checks slots, stock, network mode and other runtime rules at application. Those
rejections appear in `vangers.world.command.results()`, not in the flush result.

## 12. `vangers.domains`

`vangers.api.require("core/domains")` installs a weighted domain registry used by
migration coverage tests.

| Function | Description |
| --- | --- |
| `domains.new()` | create `{ entries = {} }` |
| `domains.register(registry, name, module, weight)` | add an entry; weight is a positive integer |
| `domains.coverage(registry)` | `vangers.api.require` every module; return `total`, `covered`, `percent`, `missing` |

`vangers.domains.default` covers 24 rule, universe, dialog and AI modules.

## 13. `vangers.net` (high-level intents)

`vangers.api.require("net/actions")` installs `vangers.net`. It validates high-level
network actions but does not open sockets or speak the protocol.

```lua
local net = vangers.net
local queue = net.new()
assert(queue:chat("hello"))
assert(queue:respawn(0))
assert(queue:request_sync())
assert(queue:team(1))
local pending = queue:pending()
queue:clear()
```

Actions:

| Action | Arguments | Validation |
| --- | --- | --- |
| `chat` | text | 1..128 bytes |
| `respawn` | checkpoint | integer `0..64` |
| `request_sync` | none | always valid |
| `team` | team | integer `0..32` |

The queue holds 16 entries. `net.request(queue, action, ...)`,
`net.pending(queue)` and `net.clear(queue)` are the functional forms.
Transport, framing and server authority stay in C++.

`vangers.api.require("net/validate")` adds `vangers.net.validate` with `command`,
`event` and `batch` helpers that reuse `core/commands` and `core/events`; the
same module can run in a server validator.

## 14. `vangers.input` (local input intents)

`vangers.api.require("player/input")` installs `vangers.input`.

```lua
local player = vangers.input
local queue = player.new_input()
assert(queue:move(100, 200))
assert(queue:turn(45))
assert(queue:fire(0))
assert(queue:use())
assert(queue:interact())
assert(queue:jump())
assert(queue:brake())
assert(queue:target(actor_id))
```

Intents: `move(x, y)`, `turn(angle -360..360)`, `fire(slot 0..15)`, `use`,
`interact`, `jump`, `brake`, `target(actor_id)`. The queue holds 16 entries.
`player.request`, `player.pending`, `player.clear` are the functional forms.
Input backend and unit physics stay in C++.

## 15. `vangers.session`

`vangers.api.require("session/state")` installs `vangers.session`.

States: `boot`, `main_menu`, `new_game`, `load_menu`, `game`, `escave`,
`death`, `results`, `quit`.

Actions: `boot_done`, `new_game`, `continue_game`, `open_load`, `load`,
`cancel`, `start`, `enter_escave`, `leave_escave`, `die`, `finish`,
`return_to_menu`, `quit`.

| Function | Description |
| --- | --- |
| `session.plan(state, action, flags)` | `{ next, action, valid }` or `nil, error` |
| `session.apply(current, action, flags)` | copied state table or `nil, error` |
| `session.run(initial, events)` | replay a sequence; return final state/history or error |

`continue_game` and `load` require `flags.has_save == true`.

## 16. `vangers.ui` (headless screen state)

`vangers.api.require("ui/state")` installs `vangers.ui`.

| Function | Description |
| --- | --- |
| `ui.new(screen)` | create a screen stack |
| `ui.can_transition(from, to)` | check the explicit transition table |
| `ui.push/pop/replace/current` | update or read a stack copy |
| `ui.apply(state, action, payload)` | validate named actions: `open`, `back`, `close`, `replace`, `focus`, `select`, `scroll`, `confirm`, `cancel` |

Invalid screens, transitions, action names and payload types return `nil, error`.
The C++ layout renderer and input remain authoritative; see chapter 06.

## 17. Extension rules

- Namespace your tables: `vangers.mods.example`.
- Namespace saved keys: `mod.example.enabled`.
- Do not replace host modules or write into `vangers.content.data`.
- Treat all `vangers.content.data` records as immutable copies.
- Check `vangers.api.version` before using newer helpers.
- Keep callbacks small and deterministic.
- Never assume a command applied until you see its result or the next snapshot.
