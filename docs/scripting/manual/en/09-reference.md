# 09. Reference

This chapter is the quick lookup: limits, formats, environment variables, event
and command tables, type categories and the host API index.

## 1. Runtime identity

| Item | Value |
| --- | --- |
| Lua | 5.4.8 (PUC-Rio) |
| Host API | `vangers.api_version == 1` |
| Informational version | `vangers.version == "0.1.0"` |
| Script values | `VSS1` v1 |
| Runtime state | `VTS1` v1 |
| RNG state | `VRS1` v1 |
| Replay metadata | `VRM1` v1 |
| Headless world | `VANGERS_HEADLESS 5` (loads 1–5) |
| Headless bundle | `VHLS1` v1 |
| Live save blob | `VLS1` v1/v2 |
| Live save footer | `VSP1` v1 |
| Type-aware header | `VSH1` v1 |
| Scripted objects | `VSO2` (accepts `VSO1`) |
| Scripted multi-category | `VSM1` |
| Physical engine state | `VPH1` wrapping `VSE1` v2 (accepts v1) |

## 2. Environment variables and flags

| Variable/flag | Values | Meaning |
| --- | --- | --- |
| `--scripting` | `off`, `shadow`, `on` | live scripting mode, default `on` |
| `VANGERS_SCRIPTING_MODE` | `off`, `shadow`, `on` | same as the flag, default `on` |
| `VANGERS_LIVE_SCRIPTING` | any non-empty | legacy `on` switch when mode is unset |
| `--script-domain` | comma list | command/module domains |
| `VANGERS_SCRIPTING_DOMAINS` | comma list | same |
| `VANGERS_LIVE_SCRIPT_ROOT` | path | script root override; auto-detected by default |
| `VANGERS_LIVE_DATA_ROOT` | path | `.prm` data root override; auto-detected by default |
| `--ext-types` | `on`, `off` | publish types and load packs, default `on` |
| `VANGERS_EXT_TYPES` | `on`, `off` | same, default `on` |
| `--ui-renderer` | `on`, `off` | layout renderer |
| `VANGERS_UI_RENDERER` | `on`, `off` | same |
| `VANGERS_TEST_HEADLESS` | `1` | hidden UI harness |
| `SDL_AUDIODRIVER` | `dummy` | no audio in tests |

Command-line flags override environment variables.

## 3. Limits

### 3.1 Lua runtime

| Limit | Value |
| --- | --- |
| VM memory | 64 MiB |
| Instructions per protected call | 10,000,000 |
| Instruction check interval | 1,000 |
| String in `vangers.save` | 16 MiB |
| Save table entries | 100,000 |
| Save nesting depth | 32 |
| Event name | string; no fixed cap |
| Named timer/subscription id | 1..64 bytes, no NUL |
| FX queue | 64 requests |
| Audio queue | 32 requests |
| FX applied per live tick | 16 |
| Audio applied per live tick | 8 |

### 3.2 Live bridge

| Limit | Value |
| --- | --- |
| Pending commands per tick | 64 |
| Item/mech name | 64 bytes |
| Item count | 1..100 |
| Stage | 0..15 |
| Resource value | 0..1,000,000 |
| Move coordinates | -1,000,000..1,000,000 |
| Shop stock per name after restock | 1,000 |
| Trade total | 2,000,000,000 |
| Credits | 0..2,000,000,000 |
| Rejected command logs | 20 per process |

### 3.3 Mods and content

| Limit | Value |
| --- | --- |
| Mod directories scanned | 256 |
| Manifest size | 256 KiB |
| Content file size | 16 MiB |
| Definitions per pack | 4,096 |
| Content/dependency paths | 64 |
| Manifest string | 64 bytes |
| Type name | 96 bytes |
| Type namespace/leaf | 64 bytes each |
| Type version | 32-bit, at least 1 |
| Behavior module name | 96 bytes |
| Behavior registry | 64 types |
| Scripted store per category | 256 objects |
| Scripted volumes (sensor+engine) | 64 |
| Model/template name | 64 bytes |
| Item/mech name | 64 bytes |
| Message lines | 8 |
| Tabutask arrays | 16 |
| World additions per pack | 16 |
| World `x_power`/`y_power` | 1..16 |
| Town/passage coordinates | 0..1,000,000 |
| Replicated entity types per game | 256 |
| Live replicated entities per game | 4,096 |
| Entity state fields | 64 |
| Entity schema fields | 64 |
| Entity type/field name | 96 bytes |
| Entity text field | 256 bytes |
| Queued network creates/updates/deletes | 32 each per tick |
| Network entity events per tick | 256 |
| Typed game config fields | 64 |

## 4. Event catalog

| Event | Payload | When |
| --- | --- | --- |
| `entity_created` | `id`, `type`, `version`, `owner`, `world`, `revision` | replicated create or world snapshot |
| `entity_updated` | `id`, `type`, `version`, `owner`, `world`, `revision` | replicated update |
| `entity_removed` | `id`, `type`, `version`, `owner`, `world`, `revision` | replicated delete |
| `pre_tick` | `kind`, `tick` | after network entity events, before `entity.tick` |
| `entity.tick` | `kind`, `tick`, `entity.index`, `entity.generation` | per actor |
| `world.tick` | `kind`, `tick` | after entity events |
| `post_tick` | `kind`, `tick` | before commands apply |
| `command.result` | command fields + `applied`, `error`, optional `id` | after apply |
| `command.rejected` | same as `command.result` for a rejected command | after apply |
| `trade.bought` / `trade.sold` | `type`, `actor_id`, `item`, `count`, `applied`, `error` | accepted trade |
| `mech.bought` / `mech.sold` | `type`, `actor_id`, `mech`, `applied`, `error` | accepted mech trade |
| `shop.item_restocked` | `type`, `actor_id`, `item`, `count`, `applied`, `error` | accepted restock |
| `shop.mech_restocked` | `type`, `actor_id`, `mech`, `count`, `applied`, `error` | accepted restock |
| `input.key` | `scancode`, `name`, `down`, `is_repeat` | buffered key transition before `pre_tick` |

`core/events` validates these schemas.

## 5. Command domains

| Domain | Commands |
| --- | --- |
| `items` | `add_item`, `remove_item`, `drop_item`, `attach_device`, `detach_device`, `use_item`, `fire_weapon`, `reload_weapon`, `set_weapon_mode` |
| `trade` | `buy`, `sell`, `buy_mech`, `sell_mech`, `restock_item`, `assort_item`, `restock_mech`, `set_stage` |
| `movement` | `move`, `enter_town`, `travel`, `teleport` |
| `universe` | `universe_enter_town`, `universe_travel` |
| `resources` | `set_energy`, `set_oxygen` |
| `objects` | `spawn_object`, `despawn_object`, `spawn_scripted`, `despawn_scripted` |
| `effects` | `spawn_effect`, `despawn_effect` |

## 6. Type categories

| Slug | Section | Scripted behavior | Physical driver |
| --- | --- | --- | --- |
| `object` | `[[objects]]` | yes | `game.lst` model optional |
| `effect` | `[[effects]]` | yes | particle `effect_id` optional |
| `bullet` | `[[bullets]]` | yes | base bullet `template` optional |
| `sensor` | `[[sensors]]` | yes | touch volume |
| `engine` | `[[engines]]` | yes | touch volume or rich engine/elevator |
| `device` | `[[devices]]` | yes | base device `template` optional; `model` can override the dropped proxy |
| `world` | `[[worlds]]` | no | replace/add world |
| `town` | `[[towns]]` | no | replace/add town |
| `passage` | `[[passages]]` | no | directed link |
| `bunch` | `[[bunches]]` | no | metadata only currently |
| `mech` | `[[mechs]]` | no | data-only mech |
| `item` | `[[items]]` | no | data-only item |
| `tabutask` | `[[tabutasks]]` | hooks | offer metadata |
| `music` | `[[music]]` | no | `.ogg` track |
| `sound` | `[[sounds]]` | no | `.wav` effect |
| `message` | `[[messages]]` | no | world/AI message |
| `model` | — | no | base metadata only |

## 7. Save containers

### 7.1 `VSS1`

```text
"VSS1" + u32 version + serialized root table
```

Tags: `N`, `B`, `I`, `D`, `S`, `T`, `E`.

### 7.2 `VTS1`

```text
"VTS1" + u32 version + u64 base_tick
+ u32 timer_count + records
+ u32 subscription_count + records
```

### 7.3 `VRS1`

Sorted modern/legacy stream names with 32-bit states.

### 7.4 `VRM1`

```text
"VRM1" + u32 version + u32 api_version + u64 source_hash + u64 tick
```

### 7.5 `VLS1`

```text
"VLS1" + u32 version (1 or 2) + u32 size + payload
```

Payload contains `VSS1`, `VRS1`, `VTS1`, `VRM1`, shop snapshot, scripted stores,
optional `VSM1`, optional `VPH1`, optional `VSH1`.

### 7.6 `VSP1`

```text
"VSP1" + u32 version + u64 sim_hash + u64 content_hash
+ u32 pack_count + u32 pack_hash
```

Fixed footer appended after the live blob when the type registry is sealed.

### 7.7 `VSO2`

Line-based scripted object snapshot:

```text
VSO2
<count>
<id> <version> "<type>" "<name>" <x> <y> <z>
```

`VSO1` has no version field and is accepted on load.

### 7.8 `VSE1`

Engine state:

```text
"VSE1" + u32 version (1 or 2) + u32 count + records
```

Version 2 adds the driver byte (`0` engine, `1` elevator) and elevator state.
Version 1 engine-only saves load.

### 7.9 `VPH1`

```text
"VPH1" + u32 size + VSE1 payload
```

### 7.10 `VSH1`

```text
"VSH1" + u32 version + u64 sim_hash + u64 content_hash
+ u32 pack_count + string records
```

### 7.11 `VHLS1` (headless)

```text
"VHLS1" + u32 version + sections
```

Sections: `VANGERS_HEADLESS`, `VSS1`, `VRS1`, `VTS1`, `VRM1`.

## 8. Host API index

### Core

```text
vangers.api_version
vangers.version
vangers.log(...)
vangers.diagnostics.stats()
vangers.diagnostics.eval(chunk)
vangers.require(name)
```

### Events/timers

```text
vangers.events.on(name, callback[, id])
vangers.events.clear([name])
vangers.timer.after(delay, callback[, name])
vangers.timer.every(delay, callback[, name])
vangers.timer.cancel(id)
```

### RNG

```text
vangers.rng.int(name, limit)
vangers.rng.float(name)
vangers.rng.seed(name, seed)
vangers.rng.get_state(name)
vangers.rng.set_state(name, value)
vangers.rng.stream(name)
vangers.rng.legacy_int(name, limit)
vangers.rng.legacy_float(name)
vangers.rng.legacy_get_state(name)
vangers.rng.legacy_set_state(name, value)
vangers.rng.legacy(name)
```

### Save

```text
vangers.save.set(key, value)
vangers.save.get(key)
vangers.save.clear()
vangers.save.schema(name, version)
vangers.save.migrate(name, from_version, fn)
vangers.save.set_versioned(key, version, value)
vangers.save.version(key)
vangers.save.get_versioned(key, target, fallback)
```

### FX/audio

```text
vangers.fx.request(kind, name, options)
vangers.fx.pending()
vangers.fx.clear()
vangers.audio.request(name[, distance])
vangers.audio.play_music(name)
vangers.audio.pending()
vangers.audio.clear()
```

### Data/types

```text
vangers.data.item(key)
vangers.data.mech(key)
vangers.data.world(name)
vangers.data.town(name)
vangers.data.passage(from, to)
vangers.data.price(town, item)
vangers.data.item_count()
vangers.data.mech_count()
vangers.data.world_count()
vangers.data.town_count()
vangers.data.passage_count()
vangers.data.define_item(table)

vangers.types.get(category, name)
vangers.types.list(category)
vangers.types.exists(category, name)
vangers.types.count(category)
vangers.types.legacy_id(category, name)
vangers.types.sim_hash()
vangers.types.content_hash()
vangers.types.sealed()
vangers.types.categories()
vangers.types.register(table)
```

### Live

```text
vangers.game.get(id)
vangers.game.actors()
vangers.game.find(filter)
vangers.game.player()
vangers.game.neighbors(id, radius)
vangers.game.tick()
vangers.game.reload()
vangers.game.state_hash()
vangers.game.shop()

vangers.worlds.list()
vangers.worlds.passages([from])
vangers.worlds.route(from, to)
vangers.worlds.main_town(world)

vangers.game.command.*
vangers.game.command.results()

vangers.net.entities(filter)
vangers.net.get(id)
vangers.net.create(request)
vangers.net.update(request)
vangers.net.delete(id)
vangers.net.station()
vangers.net.world()
vangers.net.map_size()

vangers.mode.register(name, handlers)
vangers.mode.finish(reason)
vangers.mode.set_compass(x, y, world)
vangers.mode.set_spawn(x, y)
vangers.mode.message(text)
vangers.mode.config(name)
vangers.mode.context()
```

### Tabutask

```text
vangers.tabutask.on(event, work, fn)
vangers.tabutask.condition(work, fn)
vangers.tabutask.active()
```

### Headless

```text
vangers.sim.get(index, generation)
vangers.sim.entities()
vangers.sim.neighbors(index, generation, radius)
vangers.sim.move(index, generation, x, y)
vangers.sim.damage(index, generation, amount)
vangers.sim.add_item(index, generation, item, count)
vangers.sim.enter_town(index, generation, town)
vangers.sim.travel(index, generation, world)
vangers.sim.buy(index, generation, town, item, count)
vangers.sim.sell(index, generation, item, count)
vangers.sim.buy_mech(index, generation, town, mech)
vangers.sim.sell_mech(index, generation, mech)
vangers.sim.order_move(index, generation, x, y)
vangers.sim.order_enter_town(index, generation, town)
vangers.sim.order_travel(index, generation, world)
vangers.sim.set_stage(town, stage)
vangers.sim.stock(town, item)
vangers.sim.mech_stock(town, mech)
```

### Content/text/toml

```text
vangers.content.from_toml(source)
vangers.content.validate(pack)
vangers.content.register(pack)
vangers.content.find(kind, name)
vangers.content.list(kind)
vangers.content.count(kind)
vangers.content.clear()

vangers.text.validate(strings)
vangers.text.new(language, strings, fallback)
vangers.text.from_toml(source, default_language)
vangers.text.has(catalog, key)
vangers.text.get(catalog, key, variables)
vangers.text.format(catalog, key, variables)
vangers.text.require(catalog, key, variables)
vangers.text.merge(base, overlay)
vangers.text.select(catalog, language, catalogs)
vangers.text.phrase(catalog, key, variables, allow_key)

vangers.toml.parse(text)
```

### UI

```text
vangers.ui.new(screen)
vangers.ui.can_transition(from, to)
vangers.ui.push/pop/replace/current
vangers.ui.apply(state, action, payload)

vangers.ui.renderer.start(name)
vangers.ui.renderer.model(name)
vangers.ui.renderer.current()
vangers.ui.renderer.set_language(code)
vangers.ui.renderer.language()
vangers.ui.renderer.text(key)
vangers.ui.renderer.activate(name, action, payload)
vangers.ui.renderer.focus_order(name)
vangers.ui.renderer.next_focus(name, current_id, delta)
vangers.ui.renderer.hit_test(name, x, y)
```

### Session/player/net/commands

```text
vangers.session.plan/apply/new/run
vangers.player.new_input/request/pending/clear
vangers.net.new/request/pending/clear
vangers.net.validate.command/event/batch
vangers.commands.new/validate/names
queue:push/add_item/.../flush/results/clear/clear_results/set_backend/size
```

## 9. Type name rules

- Canonical: `namespace:category/name`.
- Namespace/leaf: `A-Z a-z 0-9 _ - .`, 1..64 bytes.
- Leaf may contain dots; namespace may not.
- Full name at most 96 bytes.
- `base`, `vangers`, `system` namespaces reserved.
- Base records use `legacy_id`; mods must not.
- New runtime ids start at `0x10000`, sorted by canonical name.
- `version` is at least 1 and is stored in `VSO2` rows.
- Model/template names: 1..64 bytes, no `/`, `\`, `:`, `..`, NUL.
- Behavior module: 1..96 bytes, safe relative module path.

## 10. Mod manifest index

```toml
name = "example"
entry = "mods/example/init.lua"
api = 1
enabled = true
trusted = false
depends = ["shared"]
capabilities = ["content", "rules", "events", "timers", "audio", "object.spawn", "effect.spawn"]
content = ["content/types.toml"]
```

Content pack root:

```toml
api_version = 1
```

Sections:

```text
[[objects]] [[effects]] [[bullets]] [[sensors]] [[engines]]
[[worlds]] [[towns]] [[passages]] [[bunches]] [[mechs]] [[items]]
[[devices]] [[tabutasks]] [[music]] [[sounds]] [[messages]]
[[game_modes]]
```

A replicated object additionally declares `[[objects.state]]`. Multiplayer
manifest/type/config hashes and authority are described in
[chapter 10](10-multiplayer.md) and the
[network mods reference](../../network-mods.md).

## 11. Command result fields

```lua
{
	type, actor_id, item, mech, count,
	x, y, slot, category, target,
	applied, error,
}
```

The `command.result` event additionally carries `z` and, for a successful
scripted spawn, `id`; `vangers.game.command.results()` does not include them.

## 12. Glossary

| Term | Meaning |
| --- | --- |
| **actor** | a live `uvsVanger`; player or NPC |
| **live id** | process-local numeric actor id |
| **headless handle** | `(index, generation)` pair |
| **snapshot** | copied Lua table of current state |
| **command** | validated mutation queued for after the script phase |
| **type** | canonical record in the sealed registry |
| **content pack** | startup TOML definitions under `mods/<name>/content` |
| **behavior** | Lua module returning lifecycle hooks for a scripted type |
| **scripted driver** | C++ physical object driven by a behavior |
| **elevator** | engine mode attached to a town `EnterCenter` |
| **device** | attachable item/device with energy/cooldown/ammo |
| **tabutask** | legacy quest/task record and hooks |
| **decision bridge** | scalar C++ ↔ Lua rule fallback |
| **shadow mode** | scripts run, commands validated but not applied |
| **ext types** | default type-registry mode that publishes types and loads packs; `--ext-types=off` disables it |

## 13. Versioning policy

- `vangers.api_version` changes on breaking API changes.
- Additive functions/fields/events do not bump it.
- Removals, renamed functions, changed argument meaning or sync/async changes
  bump it.
- `vangers.version` is informational.
- Error strings are diagnostic, not a contract.
- Optional modules are absent, not stubbed.
- Saves carry catalog/pack hashes; changing the pack set changes the save
  contract.
- Scripted type versions are saved in `VSO2`; a changed version is accepted in
  recovery mode with a warning.
