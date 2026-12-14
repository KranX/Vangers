# Gameplay data API: `vangers.content.data`

`vangers.content.data` is a read-only, name-keyed view of the legacy `.prm` gameplay
data. It is registered by the host when `GameData` has been loaded:

- the live bridge registers it when `VANGERS_LIVE_DATA_ROOT` names a non-empty
  directory, or when it auto-detects the game data directory;
- the headless tools register it after `GameData::LoadDirectory()`;
- a bare `ScriptEngine` has no `vangers.content.data` until a host adds it.

The C++ `GameData` object remains the source of truth. Lua receives copied
values and Lua-side read-only proxies, never `uvs*` pointers or mutable C++
containers.

## 1. Sources

`GameData::LoadDirectory(directory)` reads these files:

| File | Required | Contents |
| --- | --- | --- |
| `item.prm` | yes | item names/classes, steler values, size/count, params |
| `car.prm` | yes | mech names/types, prices, boxes, movement/combat stats |
| `worlds.prm` | yes | world names and size powers |
| `price.prm` | yes | per-town base item buy/sell prices |
| `escaves.prm` | no | escave names, worlds, positions, traded goods |
| `spots.prm` | no | spot names, worlds, positions, traded goods |
| `bunches.prm` | no | escave bios, cycle counts and cycle names |
| `passages.prm` | no | directed world links and entry positions |

Load order is items, mechs, worlds, escaves, spots, trade linking, bunches,
passages, prices. Missing optional files simply produce empty town, cycle or
passage tables. Invalid records fail the whole load with an error.

`price.prm` may mention a town that is not present in `escaves.prm` or
`spots.prm`. Such a name appears under `vangers.content.data.prices` but not under
`vangers.content.data.towns`. The headless universe creates placeholder towns for
price-only names; the data bridge does not invent town records.

Data is copied at load time. Changing files on disk does not update an existing
`vangers.content.data` table; reload the data and create a fresh VM or re-register the
module under host control.

## 2. Registration and lifetime

```cpp
vangers::script::GameData data;
std::string error;
if (!data.LoadDirectory(data_directory, &error)) {
    // report and stop
}

vangers::script::ScriptEngine engine;
engine.Initialize();
if (!data.RegisterLua(engine, &error)) {
    // report and stop
}
```

- `RegisterLua` requires an initialized engine and loaded data.
- `GameData` MUST outlive the Lua state. The lookup functions (`item`, `mech`,
  `world`, `town`, `passage`, `price`) are closures that retain a C++ pointer
  to `GameData`, even though collection records are Lua copies/proxies.
- `GameData::Clear()` and `LoadDirectory()` do not update tables already
  registered in a Lua VM and invalidate the data seen by the registered lookup
  functions. Do not clear or reload while scripts can still call
  `vangers.content.data`. Use a fresh VM when the data set changes.
- Registering `vangers.content.data` is an overwrite of the `vangers.content.data` field. A
  host that wants two data sets must use two VMs, not two registrations in one
  VM.
- The live bridge treats a specified but unreadable data root as an
  initialization failure: scripting is disabled rather than running with a
  half-loaded data set.

## 3. Read-only semantics

There are two kinds of Lua tables in the API:

### 3.1 Proxy tables

The top-level `vangers.content.data`, the collections (`items`, `mechs`, `worlds`,
`towns`, `passages`, `prices`) and the named records inside them are Lua
proxies with:

- `__index` pointing at the real values;
- `__newindex` raising `vangers.content.data is read-only`.

Normal assignment to a proxy or adding a new key raises an error:

```lua
local ok, err = pcall(function()
	vangers.content.data.items.RUBBOX.size = 99
end)
-- ok == false, err mentions "vangers.content.data is read-only"
```

### 3.2 Plain copy tables

The lookup functions (`item`, `mech`, `world`, `town`, `passage`, `price`)
build a fresh plain Lua table for each call. These copies are **not** proxies:

```lua
local item = vangers.content.data.item("RUBBOX")
item.size = 99          -- allowed; only the local copy changes
assert(vangers.content.data.item("RUBBOX").size ~= 99)
```

Nested arrays inside collection records (`mech.box`, `town.cycle_names`,
`town.trades`, `town.demands`) are also plain Lua tables created at
registration. Mutating them changes only the local Lua copy, never the C++
data.

### 3.3 Proxies are not enumerable with `pairs`

A proxy stores its values in the hidden `__index` target, not in the proxy
table itself. Consequently:

- `pairs(proxy)` and `next(proxy)` see an empty table;
- `#proxy` is `0`;
- direct field access (`proxy.name`, `proxy[1]`) works through `__index`;
- `ipairs(proxy)` follows `__index` for numeric keys and therefore works for
  the 1-based `worlds`, `towns` and `passages` collections, but not for
  `items`/`mechs`, which have no numeric keys.

This applies to `vangers.content.data`, every collection and every named record in a
collection. Scripts MUST use the documented lookup functions, count functions
and numeric indexes instead of generic `pairs` iteration. Prefer explicit
counts and indexes even where `ipairs` happens to work:

```lua
for i = 1, vangers.content.data.town_count() do
	local town = vangers.content.data.towns[i]
	-- town.name, town.world, ...
end
```

`items` and `mechs` do not provide a numeric index, so there is no supported
way to enumerate every item or mech name from Lua. Pass known names from your
own configuration or use the count functions with an explicit name list.

### 3.4 Practical rule

Scripts MUST treat every table returned by `vangers.content.data` as immutable,
regardless of whether it is technically a proxy or a copy. Do not use
`rawset`, `setmetatable` or table mutation to change data records. Such tricks
can corrupt only the Lua-side proxy and confuse other scripts; they cannot
change C++ `.prm` data.

## 4. Counts

```lua
vangers.content.data.item_count()
vangers.content.data.mech_count()
vangers.content.data.world_count()
vangers.content.data.town_count()
vangers.content.data.passage_count()
```

Each returns an integer count of loaded records.

## 5. Lookup functions

### 5.1 `vangers.content.data.item(key)`

- `key` string: exact item name.
- `key` integer: first item whose legacy `type` equals the value.
- Missing: returns `nil`.
- Other argument types raise a Lua error.

Numeric lookup is best-effort only. Item `type` is a legacy class shared by
several item names, so a numeric lookup can return an arbitrary first match.
Use names for all gameplay and persistence.

### 5.2 `vangers.content.data.mech(key)`

- `key` string: exact mech name.
- `key` integer: first mech whose legacy `type` equals the value.
- Missing: returns `nil`.

Mech `type` is also a legacy class and is not unique across categories. Use
names.

### 5.3 `vangers.content.data.world(name)`

- `name` string: exact world name.
- Missing: returns `nil`.
- Numeric input is not a class lookup; use `vangers.content.data.worlds[index]` for the
  1-based table.

### 5.4 `vangers.content.data.town(name)`

- `name` string: exact escave or spot name.
- Missing: returns `nil`.
- Use `vangers.content.data.towns[index]` for the 1-based table.

### 5.5 `vangers.content.data.passage(from_world, to_world)`

- Both arguments are world names.
- Returns the first directed passage from `from_world` to `to_world`.
- Missing: returns `nil`.
- The reverse passage is not implied.

### 5.6 `vangers.content.data.price(town, item)`

- Returns `{ buy = ..., sell = ... }` or `nil`.
- These are base prices from `price.prm`, not the live shop's final prices.
  Final live prices can include trade coefficients, demand doubling and bunch
  stage effects.
- `nil` means the pair has no explicit price record.

## 6. Collection tables

### 6.1 `vangers.content.data.items`

Keyed by item name. No numeric index is provided. Each value has the item
record shape below. The collection and its records are proxies; use direct
field access, not generic iteration.

```lua
local gun = vangers.content.data.items.MACHOTINE_GUN_LIGHT
```

### 6.2 `vangers.content.data.mechs`

Keyed by mech name. No numeric index is provided. The collection and its
records are proxies.

```lua
local mech = vangers.content.data.mechs.OxidizeMonk
```

### 6.3 `vangers.content.data.worlds`

Has both name keys and 1-based numeric keys. Use `world_count()` with numeric
indexes for ordered iteration.

```lua
local fostral = vangers.content.data.worlds.Fostral
local first = vangers.content.data.worlds[1]
```

### 6.4 `vangers.content.data.towns`

Has both name keys and 1-based numeric keys. Use `town_count()` with numeric
indexes for ordered iteration. The numeric order is the load order: escaves
first, then spots, as present in the `.prm` files.

### 6.5 `vangers.content.data.passages`

Has both `passage.name` keys and 1-based numeric keys. Use
`passage_count()` with numeric indexes for ordered iteration. Name keys come
from the passage record; use `passage(from, to)` when the record name is
unknown.

### 6.6 `vangers.content.data.prices`

Nested by town and item name. The town and item levels are proxies, so use
known names and lookups rather than `pairs`.

```lua
local price = vangers.content.data.prices.Podish.MACHOTINE_GUN_LIGHT
-- price.buy, price.sell
```

Missing pairs are absent; reading them yields `nil`.

## 7. Record schemas

All numeric fields are Lua integers. All string fields are Lua strings; a
missing optional string is represented by an empty string, not `nil`, when the
record is present.

### 7.1 Item record

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | stable item name |
| `type` | integer | legacy item class, not a unique id |
| `status` | integer | live `uvs` item status `1..8`, or `-1` for legacy records without one |
| `steeler_full` | integer | legacy steler value for a full stack |
| `steeler_empty` | integer | legacy steler value for an empty stack |
| `size` | integer | legacy slot size class (normally `0..3`) |
| `count` | integer | legacy supply/count value; not current shop stock |
| `param1` | integer | default first instance parameter |
| `param2` | integer | default second instance parameter |

`count` is the value from `item.prm`. It can be negative or zero for special
items. The headless shop uses `max(1, count)` as an initial finite stock, but
the data API itself does not interpret it as stock.

### 7.2 Mech record

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | stable mech name |
| `type` | integer | legacy mech class, not a unique id |
| `price` | integer | base purchase price |
| `sell_price` | integer | base sale price |
| `box` | array of 4 integers | 1-based legacy slot capacities |
| `max_speed` | integer | maximum speed stat |
| `max_armor` | integer | maximum armor |
| `max_energy` | integer | maximum energy |
| `delta_energy` | integer | energy delta |
| `drop_energy` | integer | dropped energy |
| `drop_time` | integer | drop time |
| `max_fire` | integer | fire stat |
| `max_water` | integer | water stat |
| `max_oxigen` | integer | oxygen stat |
| `max_fly` | integer | flight stat |
| `max_damage` | integer | damage stat |
| `max_teleport` | integer | teleport stat |
| `category` | integer | `0` main, `1` ruffa, `2` constructor |

`box[1]..box[4]` correspond to item size classes. The live capacity rule lets
free space in smaller slots spill into larger slots; see
[`live-api.md`](live-api.md#61-add_item).

### 7.3 World record

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | world name |
| `x_power` | integer | X size power |
| `y_power` | integer | Y size power |
| `x_size` | integer | `1 << x_power` |
| `y_size` | integer | `1 << y_power` |

### 7.4 Town record

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | escave or spot name |
| `world` | string | owning world name |
| `kind` | integer | `0` escave, `1` spot |
| `kind_name` | string | `"escave"` or `"spot"` |
| `x` | integer | X position |
| `y` | integer | Y position |
| `treasure` | string | treasure name or empty string |
| `bios` | string | escave bios text or empty string |
| `cycle_count` | integer | number of bunch cycles, `0` if unknown |
| `cycle_names` | array of strings | 1-based cycle names |
| `trades` | array of tables | `{ item = ..., target_town = ... }` |
| `demands` | array of strings | items another town delivers here |

`trades` corresponds to the legacy `Ptrade` list: goods this town sells into
another town. `demands` corresponds to the linked `Pgood` list: goods delivered
to this town. These lists drive trade coefficients and demand pricing.

`cycle_names` length is normally `cycle_count`; scripts SHOULD use
`#cycle_names` for iteration and treat `cycle_count` as metadata.

### 7.5 Passage record

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | legacy passage record name |
| `from_world` | string | source world |
| `to_world` | string | destination world |
| `x` | integer | entry X in the destination world |
| `y` | integer | entry Y in the destination world |

Passages are directed. `vangers.content.data.passage("Fostral", "Glorx")` does not
imply that `("Glorx", "Fostral")` exists.

### 7.6 Price record

| Field | Type | Meaning |
| --- | --- | --- |
| `buy` | integer | base purchase price |
| `sell` | integer | base sale price |

Price records do not contain stock, stage or final shop price. For live final
prices use `vangers.world.shop()`; for headless transactions use
`vangers.world.buy/sell`.

## 8. Examples

### Safe lookup

```lua
local function item_size(name, fallback)
	local item = vangers.content.data.item(name)
	if not item then
		return fallback
	end
	return item.size
end

local size = item_size("RUBBOX", 0)
```

### Iterate towns in stable order

```lua
for i = 1, vangers.content.data.town_count() do
	local town = vangers.content.data.towns[i]
	vangers.log(i, town.name, town.world, town.kind_name)
end
```

Do not use `pairs(vangers.content.data.towns)`: a proxy has no enumerable keys, so
`pairs` sees an empty table. Numeric indexes are the supported iteration path.

### Read trade lists

```lua
local town = vangers.content.data.town("Podish")
if town then
	for i = 1, #town.trades do
		local trade = town.trades[i]
		vangers.log(trade.item, "->", trade.target_town)
	end
	for i = 1, #town.demands do
		vangers.log("demand", town.demands[i])
	end
end
```

### Build a derived index from known names

Because `items` and `mechs` are not enumerable, a host script that needs an
index must start from its own name list:

```lua
local names = {
	"RUBBOX",
	"MACHOTINE_GUN_LIGHT",
	"PHLEGMA",
}

local by_size = {}
for _, name in ipairs(names) do
	local item = vangers.content.data.item(name)
	if item then
		by_size[name] = item.size
	end
end
```

## 9. Error behavior

- Missing records return `nil`.
- A non-string/non-number argument to `item` or `mech`, or a non-coercible
  argument to another lookup, raises a Lua error.
- Accessing `vangers.content.data` when the module is not registered raises
  `attempt to index a nil value`; feature-detect with `if vangers.content.data then`.
- Writing through a proxy raises `vangers.content.data is read-only`.
- A data load failure is a host initialization failure, not a Lua `nil` result.

## 10. Not exposed

- current shop stock, final prices, bunch stage or live shop lists;
- actor inventories, credits, positions, armor or mech instances;
- world generation, treasure contents, tabutasks, sensors, dialogs or UI data;
- mutable C++ records or pointers;
- save-game data or script state.

Use `vangers.world` for both the headless and live world adapters.
