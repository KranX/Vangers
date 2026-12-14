# Host API: `vangers.log`, `diagnostics`, `events`, `timer`, `rng`, `save`

This document specifies the modules that every initialized `ScriptEngine`
provides. They are installed before any script chunk runs.

## The `vangers` global

`ScriptEngine::Initialize()` creates a global table named `vangers` with:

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
| `vangers.fx` | table | transient effect intents drained by the host |
| `vangers.audio` | table | transient audio intents drained by the host |

Data and world modules are added later by their hosts:

- `vangers.content.data`, `vangers.content.types`, `vangers.content.packs`,
  `vangers.content.text`, `vangers.content.toml` by `GameData::RegisterLua()`;
- `vangers.world` by `HeadlessWorld::RegisterLua()` or
  `LiveScriptSession::RegisterLua()`;
- `vangers.worlds`, `vangers.tabutask`, `vangers.net`, `vangers.input`,
  `vangers.multiplayer_mode` by `LiveScriptSession`;
- `vangers.mods` by `ScriptHost` after schema 2 mods load.

### String arguments and coercion

APIs that take names use Lua's string checks. Lua numbers are coerced to
strings, so `vangers.events.on(5, fn)` behaves like `on("5", fn)`. Scripts MUST
pass actual strings; boolean, table, function and nil arguments raise an error.
Do not rely on numeric coercion for names or save keys.

Scripts MAY extend the table:

```lua
vangers.rules = vangers.rules or {}
vangers.rules.trade = vangers.rules.trade or {}

function vangers.rules.trade.can_afford(balance, total)
	return balance >= total
end
```

Scripts MUST NOT replace host-provided fields such as `vangers.events` or
`vangers.save`. Host modules are installed before gameplay chunks; a script
that overwrites them can break later scripts and the live bridge.

## `vangers.log`

```lua
vangers.log(value1, value2, ...)
```

- Accepts any number of arguments.
- Converts each argument with Lua `tostring` semantics, including `__tostring`.
- Joins arguments with one tab character.
- Appends a newline.
- Writes the line to the host's standard error stream, prefixed with `[lua] `.
- Returns no values.
- Errors raised by a `__tostring` metamethod propagate to the caller.

`print` is not available in the sandbox. Use `vangers.log` for diagnostics. The
logger is synchronous and intended for development, not high-frequency spam.

## `vangers.diagnostics`

### Host functions

| Function | Returns | Description |
| --- | --- | --- |
| `vangers.diagnostics.stats()` | table | current VM statistics and limits |
| `vangers.diagnostics.eval(chunk)` | value | compile and run one chunk, return its first result |

`stats()` fields: `memory_used`, `memory_peak`, `instructions`, `calls`,
`errors`, `memory_limit`, `instruction_budget`.

`eval(chunk)` runs in the same sandbox and under the same instruction hook as
normal scripts. Compilation and runtime errors propagate to the caller. It is a
developer-console primitive, not a gameplay API.

### Lua helpers (`scripts/core/diagnostics.lua`)

| Function | Description |
| --- | --- |
| `profile(name, fn, ...)` | run `fn`, record call/instruction deltas, rethrow errors |
| `report()` | deterministically name-sorted profile rows |
| `counter(name[, amount])` | increment a named counter |
| `metric(name, value)` | set a named gauge |
| `trace(...)` | write a `[trace]` line through `vangers.log` |
| `deprecated(name[, replacement])` | warn once about a deprecated API, with a replacement hint |
| `console(chunk)` | alias for `eval` with a string check |
| `snapshot()` | `{ stats, counters, metrics }` |
| `reset()` | clear profiles, counters, metrics and deprecation warnings |

`deprecated` also installs `vangers.deprecated` as a convenience alias. It logs
once per name and returns `false` for repeated calls. Deprecation records are
development diagnostics and are cleared by `reset()`.

Profiles, counters and metrics are development diagnostics. They are not saved
and do not affect replay hashes.

## `vangers.api.require`

```lua
local value = vangers.api.require(name) -- cached module return value (or true)
```

Installed lazily by `ScriptHost::Load()` or explicitly by
`ScriptHost::InstallRequire()`.

- Dotted names map to rooted `.lua` paths: `rules.trade` -> `rules/trade.lua`.
- A manifest may register an explicit path for a name.
- Modules execute once in an isolated environment; the chunk's return value is
  cached by name and returned on repeated requires (`true` when the chunk
  returns nothing).
- Dependencies load depth-first in call order.
- Cycles raise `module cycle: a -> b -> a`.
- Paths still go through the trusted-root checks; `..` and absolute paths are
  rejected.
- The module chunk runs inside the caller's protected call, so the instruction
  budget and debug hook stay active.

`ScriptHost::LoadManifest(relative_path, error)` loads a text manifest:

```text
name path [api=N] [dependency...]
```

Entries load in file order after their dependencies; blank lines and `#`
comments are ignored. `api=N` declares the minimum host API version. Unknown or
duplicate names, newer API requirements and cycles fail before execution.

## `vangers.commands`

`scripts/core/commands.lua` adds a generic validated batch queue on top of any
host command table. It does not apply commands itself: `flush()` forwards the
batch in order to the backend, and the host still performs the authoritative
state checks when its command phase runs.

```lua
vangers.api.require("core/commands")

local queue = vangers.commands.new(vangers.world.command)
assert(queue:add_item(actor_id, "RUBBOX", 1))
assert(queue:move(actor_id, 1024, 1024))

local results = queue:flush() -- one { type, applied, error, ... } per command
for _, result in ipairs(results) do
	if not result.applied then
		vangers.log("rejected", result.type, result.error)
	end
end
```

### Queue API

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
| `vangers.commands.validate(type, ...)` | table or `nil, error` | run the cheap checks without queueing |
| `vangers.commands.names()` | array | sorted supported type names |

Supported types and arguments:

| Type | Arguments |
| --- | --- |
| `add_item`, `remove_item`, `buy`, `sell`, `restock_item`, `assort_item` | `actor_id, item, count` |
| `buy_mech`, `sell_mech` | `actor_id, mech` |
| `restock_mech` | `actor_id, mech, count` |
| `set_stage` | `actor_id, stage` |
| `set_energy`, `set_oxygen` | `actor_id, value` |
| `move` | `actor_id, x, y` |
| `enter_town`, `travel`, `universe_enter_town`, `universe_travel` | `actor_id, target` |

### Validation and results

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
- With no backend, `flush()` returns `nil, error` and keeps the pending commands.
- The backend must expose functions with the canonical type names. Live scripts
  can pass `vangers.world.command` directly. Headless or custom hosts can pass an
  adapter table and translate arguments to `vangers.world` functions.

This queue performs only cheap shape/range checks. The live bridge additionally
checks actor existence and game state at submission, then the command sink checks
slots, stock, network mode and other runtime rules at application. Those
rejections appear in `vangers.world.command.results()`, not in the flush result.

## `vangers.events`

### Functions

| Function | Returns | Description |
| --- | --- | --- |
| `vangers.events.on(name, callback[, id])` | nothing | subscribe a function with an optional stable id |
| `vangers.events.clear([name])` | nothing | remove one event or all events |

### Rules

- `name` MUST be a string; `callback` MUST be a function. Non-coercible values
  raise a Lua error. Use real strings rather than relying on number coercion.
- Subscriptions are stored per event name and invoked in registration order.
- The same callback may be registered more than once; it will run once per
  registration.
- There is no unsubscribe-by-handle. Use `clear(name)` to remove every
  subscriber of that event, or `clear()` to remove all subscriptions.
- An event with no subscribers succeeds without doing anything.
- An optional `id` is a stable 1..64 byte name without NUL. Ids are unique
  per VM and are persisted as metadata by `VTS1`; the callback itself is never
  serialized. A script must re-register the same id during initialization to
  keep the subscription.
- Anonymous subscriptions are not saved.
- `ScriptHost::ReloadAll()` and `ScriptEngine::ClearEventSubscriptions()` remove
  all subscriptions; reloaded modules must register again.

### Event payload

```lua
vangers.events.on("world.tick", function(ev)
	-- ev.kind == "world.tick"
	-- ev.tick == integer game tick
end)

vangers.events.on("entity.tick", function(ev)
	-- ev.kind == "entity.tick"
	-- ev.tick == integer game tick
	-- ev.entity.index, ev.entity.generation
end)
```

The payload is one table per emission, shared by all subscribers of that
emission. Treat it as read-only.

Standard events:

| Event | Entity payload | When |
| --- | --- | --- |
| `input.key` | no | buffered platform key transition, emitted before `pre_tick` |
| `pre_tick` | no | before any entity events for the tick |
| `entity.tick` | yes | once per actor, before `world.tick` |
| `world.tick` | no | once per tick, after all entity events |
| `post_tick` | no | after `world.tick`, before queued commands apply |

Commands queued from `pre_tick`, `entity.tick`, `world.tick` or `post_tick` are
all applied after `post_tick`. `pre_tick` should prepare state; `post_tick`
should observe the final snapshot before command mutation.

Custom events may be emitted by the host through `ScriptEngine::Emit` or
`ScriptHost::Emit`. Their names and payload shape are host-defined; the payload
always contains `kind` and `tick`.

There is no event queue: callbacks run synchronously on the game thread. A slow
callback delays the tick. A callback error does not stop later subscribers, but
the host learns that the emission failed; see
[`runtime.md`](runtime.md#7-errors-and-failure-propagation).

### Typed gameplay events

`scripts/core/events.lua` installs `vangers.events.catalog`, a declarative
payload schema for host events:

```lua
vangers.api.require("core/events")
local ok, err = vangers.events.validate("trade.bought", {
	type = "buy",
	actor_id = 1,
	item = "RUBBOX",
	count = 2,
	applied = true,
	error = "",
})
```

`validate(name, payload)` returns `true` or `nil, error`. `is_known(name)` and
`describe(name)` expose the catalog. Required fields must be present with the
declared type; extra fields are allowed. The catalog is a consumer contract,
not an emitter filter.

Current host events:

| Event | Payload |
| --- | --- |
| `command.result` | `type`, `actor_id`, `item`, `mech`, `count`, `x`, `y`, `target`, `applied`, `error` |
| `command.rejected` | same fields as `command.result` for a rejected command |
| `trade.bought` / `trade.sold` | `type`, `actor_id`, `item`, `count`, `applied`, `error` |
| `mech.bought` / `mech.sold` | `type`, `actor_id`, `mech`, `applied`, `error` |
| `shop.item_restocked` | `type`, `actor_id`, `item`, `count`, `applied`, `error` |
| `shop.mech_restocked` | `type`, `actor_id`, `mech`, `count`, `applied`, `error` |
| `input.key` | `scancode`, `name`, `down`, `is_repeat` |

The live bridge emits `command.result` for every applied command, then exactly
one domain event for accepted `buy`/`sell`/`buy_mech`/`sell_mech`/restock
commands; rejected commands emit `command.rejected` instead. Events are
emitted after the command phase in submission order, so a subscriber may queue
commands for the next tick but cannot retroactively change the applied batch.
`kind` and `tick` are always host-set; the typed fields are additional keys.

`input.key` is buffered by the live bridge from the platform key handler and
emitted at the start of the next live tick, before `pre_tick`. `scancode` is an
SDL scancode; `name` is `SDL_GetScancodeName` (`"X"`, `"W"`, …); `down` is true
for a press and false for a release; `is_repeat` marks key repeat. Gamepad
buttons mapped to keys produce the same event. The queue is bounded (64 events
per tick); older events are dropped when it overflows.

### Live actor handles

Live `entity.tick` payloads always carry `generation = 1`. The `index` is the
stable live actor id accepted by `vangers.world.get()` and the command functions:

```lua
vangers.events.on("entity.tick", function(ev)
	local actor = vangers.world.get(ev.entity.index)
	if actor and actor.kind == "player" then
		vangers.log("player at", actor.x, actor.y)
	end
end)
```

Do not persist live ids across sessions; they are process-local.

### Headless entity handles

Headless `entity.tick` payloads carry the real `ObjectHandle` pair:

```lua
vangers.events.on("entity.tick", function(ev)
	local entity = vangers.world.get(ev.entity.index, ev.entity.generation)
	if not entity then
		return -- stale or destroyed
	end
end)
```

## `vangers.timer`

### Functions

| Function | Returns | Description |
| --- | --- | --- |
| `vangers.timer.after(delay, callback[, name])` | integer id | run once after `delay` ticks |
| `vangers.timer.every(delay, callback[, name])` | integer id | run every `delay` ticks |
| `vangers.timer.cancel(id)` | nothing | cancel a timer by id |

### Rules

- `delay` MUST be a non-negative integer. Negative values raise a Lua error;
  fractional values without an exact integer representation raise an error
  instead of being silently truncated. Pass integers.
- `callback` MUST be a function.
- `after` fires once and is removed.
- `every` fires, then reschedules from the current tick with an interval of at
  least one tick. A zero interval fires on every timer update after the first.
- A timer scheduled during tick `T` with delay `D` is due at `T + D`.
- Due timers are sorted by `(next_tick, id)` and each due timer runs once per
  update. A timer that is far behind does not run multiple times to catch up.
- Callbacks receive no arguments.
- A callback may call `cancel` for itself or another timer; cancellation takes
  effect immediately.
- `cancel` on an unknown id is a no-op.
- If multiple timers are due and one fails, the remaining due timers still run;
  the first error is reported to the host.
- An optional `name` is a stable 1..64 byte identifier without NUL, unique per
  VM. Named timers are saved in the `VTS1` runtime container with their
  remaining delay and interval. On load, a timer registered with the same name
  adopts the saved schedule, including when registration happens after the
  state load. Anonymous timers are not saved.
- Timer ids are VM-local and must not be persisted as stable identifiers; use
  names for persistence.

Example:

```lua
local poll = vangers.timer.every(10, function()
	local shop = vangers.world.shop()
	if shop.open then
		vangers.log("shop", shop.town, #shop.items)
	end
end)

-- Later:
vangers.timer.cancel(poll)
```

Timers advance only when the host drives the timer scheduler. The live bridge,
`HeadlessWorld::Tick` and `ScriptHost::Tick` do this automatically before
events through `GameplayHooks::OnTickStart`/`ScriptEngine::UpdateTimers`.

## `vangers.rng`

`vangers.rng` provides deterministic, independent, named random streams. The
implementation is a 32-bit xorshift generator, not a cryptographic generator.
It is shared with renderer-free callers through `core::NextRandom`/
`core::RandomSeedForName` in `src/core/rng.*`.

### Flat functions

| Function | Returns | Description |
| --- | --- | --- |
| `vangers.rng.int(name, limit)` | integer in `0 .. limit-1` | next value from a stream |
| `vangers.rng.float(name)` | number in `[0, 1)` | next value divided by `2^32` |
| `vangers.rng.seed(name, seed)` | nothing | set the 32-bit stream state |
| `vangers.rng.get_state(name)` | integer `0 .. 2^32-1` | read the stream state |
| `vangers.rng.set_state(name, value)` | nothing | write the stream state |
| `vangers.rng.stream(name)` | table | bound stream object |

Rules:

- `name` MUST be a string. Streams with different names are independent.
- `limit` MUST be a positive integer. Zero or negative raises a Lua error.
- A stream is created on first use and seeded from an FNV-1a hash of its name.
  This makes the initial sequence deterministic without an explicit seed.
- `seed` and `set_state` accept a 32-bit value. Zero is normalized to
  `0x9E3779B9` so the generator never enters the all-zero state.
- `get_state` and `set_state` expose the raw 32-bit state as a Lua integer.
  This is useful for save/restore experiments but is not part of `vangers.save`.
- `int` uses modulo reduction against the 32-bit value, so the distribution has
  a small modulo bias. Do not use it for cryptography or statistical work.
- `float` maps the 32-bit value to a double in `[0, 1)`.
- `ResetRandomStreams()` clears all streams; the next access reseeds each
  stream from its name.

### Legacy `RND()` compatibility

Legacy gameplay code calls the original 31-bit `RND()` generator directly. When
a domain is ported to Lua, it must consume the same number of values in the same
order, otherwise a seeded replay diverges. The legacy API mirrors the original
algorithm exactly:

| Function | Returns | Description |
| --- | --- | --- |
| `vangers.rng.legacy_int(name, limit)` | integer in `0 .. limit-1`, or `0` when `limit == 0` | advance and reduce a legacy stream |
| `vangers.rng.legacy_float(name)` | number in `[0, 1)` | legacy state divided by `2^31` |
| `vangers.rng.legacy_get_state(name)` | integer `0 .. 2^32-1` | read the raw legacy state |
| `vangers.rng.legacy_set_state(name, value)` | nothing | write the raw legacy state |
| `vangers.rng.legacy(name)` | table | bound legacy stream object |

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
- The bound object exposes `int(limit)`, `float()`, `get_state()` and
  `set_state(value)`. Its methods use colon syntax.

Call-order mapping:

| Domain | Legacy order | Named stream | Lua |
| --- | --- | --- | --- |
| Shop price word | `RND(3)`, `RND(2)` | `shop.price` | `local rnd = vangers.rng.legacy("shop.price"); local word = vangers.rules.trade.price_word(rnd:int(3), rnd:int(2))` |
| Shop stock | `RND(5)` | `shop.stock` | `vangers.rules.trade.stock_quantity(rnd:int(5))` |
| Starting mech offset | `RND(MAX_MECHOS_CONSTRACTOR)` | `start.mech` | `vangers.rules.legacy.start_mech_offset(rnd, count)` |
| Passenger wait reset | `RND(5)`, then `RND(3)` only when still waiting | `town.passengers` | `vangers.rules.legacy.passenger_reset(rnd, wait)` |
| Fly-farmer corn | `RND(5) + 1` | `loot.corn` | `vangers.rules.legacy.fly_farmer_param(rnd)` |
| Crypt item offset | `RND(icount)` | `loot.crypt` | `vangers.rules.legacy.crypt_item_index(rnd, count)` |

The table grows as domains migrate. The exact C++ sequence is covered by
`core_rng`; the Lua/C++ call-order mapping by `script_engine` and the domain
adapters by `script_legacy_rules`.

### Bound stream object

```lua
local stream = vangers.rng.stream("shop")
stream:seed(12345)
local a = stream:int(100)
local b = stream:float()
local state = stream:get_state()
stream:set_state(state)
```

The object methods are closures that capture the stream name. They MUST be
called with colon syntax (`stream:int(100)`), because the method expects the
stream object as the first argument and the value as the second. Calling
`vangers.rng.stream(name)` more than once returns separate Lua tables bound to
the same underlying named stream, so they share state.

| Method | Equivalent flat call |
| --- | --- |
| `stream:int(limit)` | `vangers.rng.int(name, limit)` |
| `stream:float()` | `vangers.rng.float(name)` |
| `stream:seed(seed)` | `vangers.rng.seed(name, seed)` |
| `stream:get_state()` | `vangers.rng.get_state(name)` |
| `stream:set_state(value)` | `vangers.rng.set_state(name, value)` |

### Determinism rules

- Use named streams for separate systems (`shop`, `ai`, `worldgen`, `loot`).
  Do not share one stream across unrelated systems if replay order can change.
- Seed explicitly when a replay or save must reproduce a sequence.
- RNG streams are not part of the `VSS1` value container. The live game save
  includes them automatically in a separate `VRS1` container inside the `VLS1`
  blob. For headless saves, custom save containers or direct `SaveState()` use,
  save the needed stream states through `vangers.save`:

```lua
local state = vangers.rng.get_state("shop")
vangers.save.set("rng.shop", state)
-- Restore:
local restored = vangers.save.get("rng.shop")
if restored then
	vangers.rng.set_state("shop", restored)
end
```

- `math.random` and `math.randomseed` are removed. Any script that calls them
  will fail with an attempt to call a nil value.

## `vangers.save`

`vangers.save` is a per-VM key/value registry for small persistent gameplay
flags. It is the only Lua state that survives a save/load round-trip by default.

### Functions

| Function | Returns | Description |
| --- | --- | --- |
| `vangers.save.set(key, value)` | nothing | store a value by string key |
| `vangers.save.get(key)` | value or `nil` | read a value |
| `vangers.save.clear()` | nothing | remove all saved values |

### Rules

- `key` MUST be a string. `value` may be any Lua value at `set` time, but only
  serializable values can later be written by `SaveState()`. Numeric keys are
  coerced to strings by Lua's string check; use explicit strings.
- `set(key, nil)` removes the key.
- Values are stored by reference. Mutating a table after `set` changes what a
  later `SaveState()` serializes.
- `get` on a missing key returns `nil`.
- `clear` replaces the registry with a new empty table; it does not affect any
  other VM state.

### Supported serialized values

| Lua value | Serialized |
| --- | --- |
| `nil` | yes, as a value; setting a key to nil removes it |
| boolean | yes |
| integer | yes, signed 64-bit |
| non-integer number | yes, IEEE-754 double, bit-exact |
| string | yes, up to 16 MiB |
| table | yes, with string or integer keys |

Constraints:

- table keys MUST be strings or integer-subtype numbers; other key types are
  rejected;
- floating-point numeric keys, including `1.0`, are rejected even when their
  value is integral;
- nesting depth is limited to 32 levels;
- each table is limited to 100,000 entries;
- strings are limited to 16 MiB;
- cycles are rejected;
- functions, userdata, threads and other non-data values are rejected;
- a table referenced from two places is serialized twice; table identity is
  not preserved;
- table entries are sorted by serialized key bytes, so equal data produces
  identical bytes across runs and platforms.

Validation happens during `SaveState()`, not during `set()`. A script can store
a function and only discover the problem when the host saves. Do not store
functions, userdata or live game objects.

### C++ API

```cpp
std::string state;
std::string error;
if (!engine.SaveState(&state, &error)) {
    // state is unchanged / no valid output
}

if (!engine.LoadState(state, &error)) {
    // previous registry is kept
}
```

- `SaveState` serializes the whole registry and returns a binary string.
- `LoadState` validates the magic, version and root table before replacing the
  registry. On failure the previous registry is kept.
- `ClearState` installs a new empty registry.
- The registry is independent of `HeadlessWorld::Save()`; a complete headless
  save normally contains both strings.

### Format

```text
"VSS1"                 4-byte magic
uint32 version          little-endian, currently 1
<serialized value>      root must be a table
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

Table keys use the `S` or `I` encoding only. Entries are sorted by their
encoded key bytes before writing; the format is deterministic for equal data.

### Runtime state `VTS1`

`ScriptEngine::SaveRuntimeState` writes named timers and named subscriptions in
a separate deterministic container:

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

- `base_tick` restores the engine's tick baseline, so a save taken at tick `T`
  does not fire a timer early after loading.
- Named timers are sorted by name. On load, a matching registered timer adopts
  `base_tick + remaining`, `interval` and `repeating`. If the script has not
  registered the timer yet, the record is kept pending and applied when a timer
  with that name is created.
- Subscription records are metadata only: callback functions cannot be
  serialized. Scripts must re-register the same event/id pair; unmatched records
  are ignored.
- Unnamed timers and subscriptions are not written.
- The live `VLS1` blob and the headless `VHLS1` bundle append this container as
  an optional section. Old saves without `VTS1` load normally.

### Replay metadata `VRM1`

`ScriptEngine::SaveReplayMetadata` writes:

```text
"VRM1"                 4-byte magic
uint32 version         currently 2
uint32 api_version     ScriptEngine::kApiVersion at save time
uint64 source_hash     hash of loaded file paths and contents
uint64 tick            engine tick at save time
uint32 engine_len      version 2 only
bytes  engine_version  version 2 only, UTF-8
```

Version 2 is the replay-format version, not `vangers.api.version`: it adds the
engine version string so a replay can report which runtime produced it.
Version 1 payloads (28 bytes, no engine string) still load and report
`format_version = 1` with an empty `engine_version`.

`source_hash` covers files loaded through `ScriptEngine::LoadFile` and module
files executed through `vangers.api.require`; ad-hoc `LoadString`/diagnostics chunks
are not included. Files are identified by path and hashed content, so reloading
the same file keeps the hash stable and changing any script changes it. The
hash is deterministic across runs for the same path set and contents.

`LoadReplayMetadata` validates the format and fills a `ReplayMetadata` value.
Live `VLS1` and headless `VHLS1` append the container as an optional section;
old saves without it load normally. The loaders reject a newer/unknown metadata
format and an incompatible API version.

### Versioned records and migrations

`scripts/core/save_schema.lua` adds helpers on top of the registry:

| Function | Returns | Description |
| --- | --- | --- |
| `vangers.save.schema(name, version)` | current version | register/raise a schema version; downgrade fails |
| `vangers.save.migrate(name, from_version, fn)` | next version | register a one-step migration |
| `vangers.save.set_versioned(key, version, value)` | version | store `{ version, data }` |
| `vangers.save.version(key)` | version or `nil` | stored version (raw values count as 1) |
| `vangers.save.get_versioned(key, target, fallback)` | data, version | apply migrations up to `target` |

Recommended pattern:

```lua
vangers.save.schema("quest", 2)
vangers.save.migrate("quest", 1, function(old)
	return { step = old.step or 1, visited = old.visited or {} }
end)

local quest = vangers.save.get_versioned("quest", 2, { step = 1 })
-- After changing quest data, persist it again:
vangers.save.set_versioned("quest", 2, quest)
```

Migrations run on read, are one version per callback, and missing steps or a
save newer than the target raise errors. The host does not apply migrations
automatically; game initialization decides when to read versioned keys. Values
are ordinary nested tables, so `VSS1` needs no format change.

Keep saved data small: flags, counters, quest steps, short lists. Do not store
copies of `vangers.content.data`, large caches, per-frame snapshots or references to
live actors.

### Load order

The host SHOULD load state after VM initialization and before running gameplay
chunks, so scripts can read restored values during initialization:

```cpp
engine.Initialize();
engine.LoadState(saved_script_state);
data.RegisterLua(engine);
world.RegisterLua(engine);
host.Load("live/init.lua");
```

Loading state after scripts have already registered callbacks is allowed, but
scripts will not see the values until they next read them.

## `vangers.fx`

Transient effect intents. The host drains `ScriptEngine::EffectRequests()`
after the Lua phase and clears the queue; requests never enter save state or
replay hashes.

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
- `x`/`y` are integers in `[-1000000, 1000000]`; `power` is 0..`2^31-1`;
  `effect_id` is 0..255; `placement` is empty, `none`, `center`, `up` or `down`.
- At most 64 requests are queued. Invalid input returns `nil, error`; the
  queue is unchanged. `pending()` returns fresh copies.

## `vangers.audio`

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
  `pending()` returns fresh copies and includes `kind` (`effect` or `music`).

## Versioning and feature detection

```lua
if vangers.api.version < 2 then
	error("Vangers scripting API is too old")
end

local has_data = vangers.content.data ~= nil
local has_game = vangers.world ~= nil
local has_sim = vangers.world ~= nil
```

- `vangers.api.version` is the contract version.
- `vangers.api.engine_version` is informational; do not parse it for feature decisions.
- Additive API changes keep the version; removals or incompatible behavior
  changes bump it.
- Deprecated APIs log once through `vangers.deprecated(name, replacement)` and
  stay available for at least one release cycle after the replacement is
  documented. New code must use the replacement.
- Optional modules are absent rather than stubbed. For example, `vangers.content.data`
  is not registered in a live session when no game data directory can be found
  or configured through `VANGERS_LIVE_DATA_ROOT`, and `vangers.world` is not
  registered in a live session.
- New optional fields may appear without a version bump. Read them with
  `field ~= nil` checks.

## Threading

None of these modules is thread-safe. Functions run on the game thread inside
a protected call. Do not call them from worker threads or signal handlers.
