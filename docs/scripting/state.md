# Script state save/load

Status: registered persistent script data only. Arbitrary Lua upvalues,
timers and event subscriptions are not serialized.

## Lua API

```lua
vangers.save.set("bought", true)
vangers.save.set("quest", {step = 2, visited = {"Fostral", "Glorx"}})

local bought = vangers.save.get("bought") or false
local quest = vangers.save.get("quest")

vangers.save.clear()
```

Supported values:

- `nil`, booleans, integers, numbers, strings;
- tables with string or integer keys;
- nested tables up to 32 levels and 100000 entries per table;
- strings up to 16 MiB.

Functions, userdata, threads and tables with cycles are rejected. The data is
intended for small gameplay flags and state, not for caches or large data
structures.

## C++ API

```cpp
std::string state;
if (!engine.SaveState(&state, &error)) {
    // handle error
}

if (!engine.LoadState(state, &error)) {
    // handle error
}
```

`SaveState()` serializes the table behind `vangers.save`; `LoadState()` replaces
it on success. On failure the previous state is kept.

Load order:

1. create and initialize `ScriptEngine`;
2. `LoadState()`;
3. register `vangers.content.data` and `vangers.world`;
4. load scripts;
5. start ticking.

This lets scripts read restored flags during initialization.

## Format

The format is a small versioned binary format:

```text
VSS1 <version:uint32>
<serialized table>
```

Type tags cover nil, boolean, integer, number, string and table. Integers are
stored as 64-bit values; doubles are stored bit-exactly. Table entries are
sorted by their serialized key before writing, so equal Lua tables produce
equal bytes across runs and platforms.

## Example: headless purchase

`scripts/headless/scenario.lua` stores its `bought` flag in
`vangers.save`:

```lua
local bought = vangers.save.get("bought") or false
-- ...
bought = true
vangers.save.set("bought", true)
```

After saving both the world and the engine state, a restored session does not
buy the same item a second time. The `script_headless` test covers this
round-trip.

## Limitations

- Lua local variables/upvalues are not saved; use `vangers.save` for values
  that must survive;
- timers and event subscriptions are not saved yet;
- migrations are not applied automatically on load; scripts call
  `vangers.save.get_versioned` from their initialization;
- the registry is data-only; no closures or object references.

`scripts/core/save_schema.lua` provides registered schema versions, one-step
migration callbacks and `get_versioned`/`set_versioned` helpers. The complete
persistence contract is in
[`spec/host-api.md`](spec/host-api.md#vangerssave).
