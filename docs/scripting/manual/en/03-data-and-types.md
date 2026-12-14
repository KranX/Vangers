# 03. Gameplay data, types and Lua content

This chapter covers the read-only `.prm` bridge (`vangers.content.data`), the sealed
type catalog (`vangers.content.types`) and the Lua content registry used by mods.

## 1. `vangers.content.data`

`vangers.content.data` is a read-only, name-keyed view of the legacy `.prm` gameplay
data. It is registered by the host when `GameData` has been loaded:

- the live bridge registers it when `VANGERS_LIVE_DATA_ROOT` names a non-empty
  directory, or when it auto-detects the game data directory;
- the headless tools register it after `GameData::LoadDirectory()`;
- a bare `ScriptEngine` has no `vangers.content.data` until a host adds it.

The C++ `GameData` object remains the source of truth. Lua receives copied
values and read-only proxies, never `uvs*` pointers or mutable C++ containers.

### 1.1 Sources

`GameData::LoadDirectory(directory)` reads:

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

Load order: items, mechs, worlds, escaves, spots, trade linking, bunches,
passages, prices. Missing optional files produce empty town/cycle/passage tables.
Invalid records fail the whole load.

`price.prm` may mention a town that is not present in `escaves.prm` or
`spots.prm`. Such a name appears under `vangers.content.data.prices` but not under
`vangers.content.data.towns`. The headless universe creates placeholder towns for
price-only names; the data bridge does not invent town records.

Data is copied at load time. Changing files on disk does not update an existing
`vangers.content.data` table; reload the data and create a fresh VM or re-register the
module under host control.

### 1.2 Read-only semantics

There are two kinds of Lua tables:

**Proxy tables.** The top-level `vangers.content.data`, the collections (`items`,
`mechs`, `worlds`, `towns`, `passages`, `prices`) and the named records inside
them are Lua proxies with:

- `__index` pointing at the real values;
- `__newindex` raising `vangers.content.data is read-only`;
- `__len` preserving `#records` and `ipairs`.

```lua
local ok, err = pcall(function()
	vangers.content.data.items.RUBBOX.size = 99
end)
-- ok == false, err mentions "vangers.content.data is read-only"
```

**Plain copy tables.** The lookup functions (`item`, `mech`, `world`, `town`,
`passage`, `price`) build a fresh plain Lua table for each call. These copies
are not proxies:

```lua
local item = vangers.content.data.item("RUBBOX")
item.size = 99          -- allowed; only the local copy changes
assert(vangers.content.data.item("RUBBOX").size ~= 99)
```

Nested arrays inside collection records (`mech.box`, `town.cycle_names`,
`town.trades`, `town.demands`) are also plain Lua tables. Mutating them changes
only the local copy.

### 1.3 Proxies are not enumerable with `pairs`

A proxy stores its values in the hidden `__index` target, not in the proxy table
itself. Consequently:

- `pairs(proxy)` and `next(proxy)` see an empty table;
- `#proxy` is `0` for the top-level proxy, but `__len` works for collections;
- direct field access (`proxy.name`, `proxy[1]`) works through `__index`;
- `ipairs(proxy)` follows `__index` for numeric keys and therefore works for
  the 1-based `worlds`, `towns` and `passages` collections, but not for
  `items`/`mechs`, which have no numeric keys.

This applies to `vangers.content.data`, every collection and every named record.
Scripts must use the documented lookup functions, count functions and numeric
indexes instead of generic `pairs` iteration.

```lua
for i = 1, vangers.content.data.town_count() do
	local town = vangers.content.data.towns[i]
	vangers.log(town.name, town.world)
end
```

`items` and `mechs` do not provide a numeric index, so there is no supported way
to enumerate every item or mech name from Lua. Pass known names from your own
configuration or use explicit name lists.

### 1.4 Counts

```lua
vangers.content.data.item_count()
vangers.content.data.mech_count()
vangers.content.data.world_count()
vangers.content.data.town_count()
vangers.content.data.passage_count()
```

Each returns an integer count of loaded records.

### 1.5 Lookup functions

#### `vangers.content.data.item(key)`

- string: exact item name;
- integer: first item whose legacy `type` equals the value;
- missing: `nil`;
- other types raise an error.

Numeric lookup is best-effort only. Item `type` is a legacy class shared by
several item names, so a numeric lookup can return an arbitrary first match. Use
names for gameplay and persistence.

#### `vangers.content.data.mech(key)`

- string: exact mech name;
- integer: first mech whose legacy `type` equals the value;
- missing: `nil`.

Mech `type` is also a legacy class and is not unique across categories. Use
names.

#### `vangers.content.data.world(name)`

- exact world name; missing returns `nil`;
- numeric input is not a class lookup; use `vangers.content.data.worlds[index]` for the
  1-based table.

#### `vangers.content.data.town(name)`

- exact escave or spot name; missing returns `nil`;
- use `vangers.content.data.towns[index]` for the 1-based table.

#### `vangers.content.data.passage(from_world, to_world)`

- both arguments are world names;
- returns the first directed passage from `from_world` to `to_world`;
- missing returns `nil`;
- the reverse passage is not implied.

#### `vangers.content.data.price(town, item)`

- returns `{ buy = ..., sell = ... }` or `nil`;
- these are base prices from `price.prm`, not final live shop prices;
- final live prices can include trade coefficients, demand doubling and bunch
  stage effects.

### 1.6 Collection tables

| Collection | Keys | Notes |
| --- | --- | --- |
| `items` | item names | no numeric index; proxies |
| `mechs` | mech names | no numeric index; proxies |
| `worlds` | names and 1-based indexes | use `world_count()` for ordered iteration |
| `towns` | names and 1-based indexes | escaves first, then spots |
| `passages` | names and 1-based indexes | use `passage(from, to)` when the name is unknown |
| `prices` | town name -> item name | nested proxies |

### 1.7 Record schemas

All numeric fields are Lua integers. All string fields are Lua strings; a
missing optional string is an empty string, not `nil`, when the record exists.

#### Item record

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
items. The headless shop uses `max(1, count)` as initial finite stock, but the
data API does not interpret it as stock.

#### Mech record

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
free space in smaller slots spill into larger slots.

#### World record

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | world name |
| `x_power` | integer | X size power |
| `y_power` | integer | Y size power |
| `x_size` | integer | `1 << x_power` |
| `y_size` | integer | `1 << y_power` |

#### Town record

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

`cycle_names` length is normally `cycle_count`; use `#cycle_names` for
iteration and treat `cycle_count` as metadata.

#### Passage record

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | legacy passage record name |
| `from_world` | string | source world |
| `to_world` | string | destination world |
| `x` | integer | entry X in the destination world |
| `y` | integer | entry Y in the destination world |

Passages are directed. `passage("Fostral", "Glorx")` does not imply that
`("Glorx", "Fostral")` exists.

#### Price record

| Field | Type | Meaning |
| --- | --- | --- |
| `buy` | integer | base purchase price |
| `sell` | integer | base sale price |

Price records do not contain stock, stage or final shop price. For live final
prices use `vangers.world.shop()`; for headless transactions use
`vangers.world.buy/sell`.

### 1.8 Error behavior

- Missing records return `nil`.
- A non-string/non-number argument to `item` or `mech`, or a non-coercible
  argument to another lookup, raises a Lua error.
- Accessing `vangers.content.data` when the module is not registered raises
  `attempt to index a nil value`; feature-detect with `if vangers.content.data then`.
- Writing through a proxy raises `vangers.content.data is read-only`.
- A data load failure is a host initialization failure, not a Lua `nil` result.

### 1.9 Not exposed

- current shop stock, final prices, bunch stage or live shop lists;
- actor inventories, credits, positions, armor or mech instances;
- world generation, treasure contents, tabutasks, sensors, dialogs or UI data;
- mutable C++ records or pointers;
- save-game data or script state.

Use `vangers.world` for both the headless and live world adapters.

## 2. `vangers.content.types`

`vangers.content.types` is the read-only sealed type catalog. It exists when ext types
are enabled (the default) and a data root was loaded; `--ext-types=off` (or
`VANGERS_EXT_TYPES=off`) disables it.

```lua
assert(vangers.content.types.sealed() == true)
assert(vangers.content.types.exists("item", "TEST_GUN"))

local record = vangers.content.types.get("item", "TEST_GUN")
print(record.name, record.legacy_id, record.runtime_id)

for _, item in ipairs(vangers.content.types.list("item")) do
	print(item.name, item.source)
end

print(vangers.content.types.sim_hash(), vangers.content.types.content_hash())
```

### 2.1 Categories

| Slug | Meaning |
| --- | --- |
| `object` | rendered or headless world object |
| `effect` | particle/effect alias or lua effect |
| `bullet` | projectile family |
| `sensor` | touch volume |
| `engine` | door/cyclic/elevator driver |
| `world` | world slot/replacement/addition |
| `town` | escave/spot replacement/addition |
| `passage` | directed world link |
| `bunch` | town cycle/bunch definition |
| `mech` | vehicle type |
| `item` | inventory item type |
| `device` | attachable device type |
| `tabutask` | task work/offer |
| `music` | music track |
| `sound` | sound effect |
| `message` | world/AI message |
| `model` | base model metadata (read-only) |

`vangers.content.types.categories()` returns the list of names. Category lookup accepts
singular and plural forms (`item` and `items`).

### 2.2 Functions

| Function | Returns | Description |
| --- | --- | --- |
| `get(category, name)` | record or `nil` | exact canonical or legacy name lookup |
| `list(category)` | array of records | sorted catalog order |
| `exists(category, name)` | boolean | presence check |
| `count(category)` | integer | number of records |
| `legacy_id(category, name)` | integer or `nil` | legacy id for base records |
| `sim_hash()` | integer | simulation-affecting catalog hash |
| `content_hash()` | integer | full content hash |
| `sealed()` | boolean | whether the registry is sealed |
| `categories()` | array of strings | category slugs |
| `register(table)` | `true` or error | register a new type before sealing |

### 2.3 Record fields

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | canonical `namespace:category/name` |
| `category` | string | category slug |
| `source` | string | `"base"` or the mod namespace |
| `runtime_id` | integer | stable runtime id |
| `legacy_id` | integer | present for base records only |
| `version` | integer | type version, at least 1 |
| `model` | string | optional model/mobile-location name |
| `template` | string | optional base bullet/device template |
| `radius` | integer | sensor/engine touch radius (non-base only) |
| `height` | integer | sensor/engine touch height (non-base only) |
| `sim_hash` | integer | per-record simulation hash |
| `content_hash` | integer | per-record content hash |

### 2.4 Naming

- Canonical names are `namespace:category/name`.
- Base records use the reserved `base` namespace, e.g.
  `base:item/RUBBOX`, `base:mech/Sandoll`, `base:world/Fostral`.
- New records may use the short form `mod:name`; the category is expanded from
  the pack section or `register` category.
- Namespace and leaf are limited to 64 bytes each; the full name is at most 96
  bytes.
- Allowed characters: alphanumeric, `_`, `-`, `.`; the leaf may contain dots.
- `base`, `vangers` and `system` namespaces are reserved.
- Mod types cannot claim `legacy_id`.
- Base runtime ids match legacy ids; new runtime ids start at `0x10000` and are
  assigned deterministically after sorting by canonical name.

### 2.5 Registration constraints

`vangers.content.types.register` accepts a table:

```lua
local ok, err = vangers.content.types.register({
	category = "item",
	name = "example:corn",
	version = 1,
})
```

It rejects:

- non-table input;
- unknown categories;
- missing/non-string names;
- non-integer or out-of-range versions;
- `legacy_id` for mod types;
- unsafe model/template names;
- unknown base bullet templates;
- sensor/engine radius outside `1..512`;
- sensor/engine height outside `1..2048`;
- duplicate names;
- registration after sealing.

`vangers.content.register` is the higher-level wrapper; it validates a whole
pack and registers type sections plus data-only items.

## 3. `vangers.content` (Lua content registry)

`vangers.api.require("data/content")` installs `vangers.content`. It is a
migration-side replacement for editing `.prm`/`.inc` files: packs are plain Lua
tables, validation is deterministic, and the registry is read-only from
gameplay scripts.

### 3.1 Kinds

```lua
vangers.content.kind = {
	item = "items",
	mech = "mechs",
	world = "worlds",
	town = "towns",
	quest = "quests",
	screen = "screens",
	object = "objects",
	effect = "effects",
	bullet = "bullets",
	sensor = "sensors",
	engine = "engines",
	passage = "passages",
	bunch = "bunches",
	device = "devices",
	tabutask = "tabutasks",
	music = "music",
	sound = "sounds",
	message = "messages",
}
```

### 3.2 Functions

| Function | Description |
| --- | --- |
| `from_toml(source)` | parse a TOML pack string with `vangers.content.toml` |
| `validate(pack)` | return `true` or `nil, error` |
| `register(pack)` | validate, register type sections and define items; return `true` or `nil, error` |
| `find(kind, name)` | copy of one registered entry or `nil` |
| `list(kind)` | sorted copies of entries |
| `count(kind)` | number of entries |
| `clear()` | clear the Lua registry |

### 3.3 Validation rules

- Unknown top-level sections fail.
- Names are 1..64 bytes and unique per section.
- Item `type` is `0..65535`; `size` is `0..3`; `count` is `0..4096`;
  `steeler_*` are `-1..65535`; `param*` are integers.
- Mech `type` is `0..4096`; `price`/`sell_price` non-negative; `box` has exactly
  four non-negative integers; `max_armor`, `max_energy`, `max_speed` are
  non-negative; `category` is `0..2`.
- World `x_power`/`y_power` are `4..20` (Lua validator; the C++ pack loader
  accepts `1..16`).
- Town `world` is a non-empty string; `kind` is `escave` or `spot`; `x`/`y` are
  integers.
- Quest `title` is a string, `stages` is a non-empty array of strings,
  `reward_credits` is non-negative.
- Screen `layout` is a string; `widgets` is an array when present.
- Type sections reject `legacy_id` and accept optional `version >= 1`.
- Numeric item/mech `type` duplicates are rejected even when names differ.
- Cross-references are checked only when both sides are present.

### 3.4 Registration behavior

- Type sections (`objects`, `effects`, `bullets`, `sensors`, `engines`,
  `passages`, `bunches`, `devices`, `tabutasks`, `music`, `sounds`, `messages`)
  call `vangers.content.types.register`; this requires ext types (on by default,
  `--ext-types=off` disables them).
- `items` call `vangers.content.data.define_item` in addition to type registration.
- `mechs`, `worlds`, `towns`, `quests`, `screens` are kept in the Lua registry;
  the live C++ content loader handles the TOML `[[mechs]]`/`[[worlds]]`/…
  sections separately.
- A failed entry returns `nil, error`; already-registered entries are not rolled
  back by the Lua wrapper. Validate before registering a large pack.

### 3.5 Example

```lua
vangers.api.require("data/content")

local ok, err = vangers.content.register({
	items = {
		{
			name = "example:corn",
			type = 500,
			status = 5,
			size = 1,
			count = 2,
			steeler_full = 4,
			steeler_empty = 2,
			param1 = 7,
			param2 = 9,
		},
	},
	objects = {
		{ name = "example:beacon", version = 1 },
	},
})

assert(ok, err)
local item = vangers.content.find("item", "example:corn")
```

For startup mods, prefer TOML content packs: they are transactional, support
worlds/towns/passages/shops and are loaded by the C++ validator.

## 4. `vangers.content.text` (localization catalogs)

`vangers.api.require("data/text")` installs `vangers.content.text`. Catalogs are plain Lua
tables keyed by stable names; the catalog owns language fallback and placeholder
validation. Pixel rendering stays in C++.

### 4.1 Catalog shape

```lua
local catalog = vangers.content.text.new("en", {
	greeting = "Hello, $(name)!",
	shop = { title = "Shop" },
}, {
	greeting = "Hello!",
})
```

A catalog has:

| Field | Meaning |
| --- | --- |
| `language` | language code, usually `en` or `ru` |
| `strings` | primary string table |
| `fallback` | optional fallback string table |

### 4.2 Functions

| Function | Description |
| --- | --- |
| `validate(strings)` | check that keys are non-empty strings and values are strings |
| `new(language, strings, fallback)` | create a catalog |
| `from_toml(source, default_language)` | parse `language`, `[strings]`, `[fallback]` |
| `has(catalog, key)` | whether the key exists in primary or fallback |
| `get(catalog, key, variables)` | value or `nil`; replaces placeholders |
| `format(catalog, key, variables)` | value or `nil, error` |
| `require(catalog, key, variables)` | value or raises an error |
| `merge(base, overlay)` | new catalog with overlay strings |
| `select(catalog, language, catalogs)` | choose a catalog by language |
| `phrase(catalog, key, variables, allow_key)` | text, key or `nil` |

Placeholders support `$(name)` and `{name}`. A missing placeholder raises an
error, so a typo is visible during tests instead of rendering a blank label.

### 4.3 TOML form

```toml
language = "en"

[strings]
title = "Vangers"
greeting = "Hello, $(name)!"

[fallback]
greeting = "Hello!"
```

`from_toml` requires `vangers.content.toml` (load `data/toml` first).

## 5. `vangers.content.toml` (Lua TOML subset)

`vangers.api.require("data/toml")` installs `vangers.content.toml`. This is a small,
deterministic parser for static content and UI layouts, **not** the full C++
TOML parser used for startup content packs.

Supported:

- comments (`#`), bare keys, `[sections]`, `[[array-of-tables]]`;
- quoted strings with `\n`, `\r`, `\t`, `\"`, `\\`;
- integers, booleans, arrays (including nested arrays);
- duplicate key detection.

Not supported:

- dates/times, floats, multiline strings, inline tables;
- dotted keys beyond the bare-key pattern;
- full TOML escaping.

`vangers.content.toml.parse(text)` returns a table or raises a descriptive error.

## 6. Practical rules

- Use names, not numeric `type` values, for persistent identity.
- Treat `vangers.content.data` as immutable even when a table is technically a copy.
- Use `ipairs` only for the numeric collections (`worlds`, `towns`,
  `passages`); use lookup functions for items/mechs/prices.
- Register new types before the registry is sealed. In the live bridge this
  means from `live/init.lua`, a plan module or a mod entry — not from a
  `world.tick` callback.
- Prefer TOML content packs for anything that must survive save/load and
  participate in shops/worlds/towns.
- Check `vangers.content.types.content_hash()`/`sim_hash()` when diagnosing a save that
  was created with a different pack set.
