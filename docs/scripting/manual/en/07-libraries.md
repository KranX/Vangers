# 07. Shipped Lua modules and the decision bridge

This chapter documents the modules shipped in `scripts/`. They are the default
gameplay logic used by the live bridge and the headless harness. They are not a
stable third-party API: the C++ decision bridge calls specific functions, and
the modules can change with the game rules.

## 1. How the modules are used

The live bridge loads `scripts/live/modules.toml` after `live/init.lua`. The plan
loads shared hosts, content/text helpers, rule modules, universe/AI/dialog/session
modules, UI modules, player/net intents and the scalar decision bridge.

C++ calls a small set of functions through `vangers.live.decisions.*`. A missing
function, a Lua error or a malformed return value falls back to the C++ rule and
increments `DecisionFailures()`. The bridge is scalar-only: numbers, booleans and
strings.

```text
C++ rule function
  -> core::GameplayDecisions hook
  -> vangers.live.decisions.<name>
  -> vangers.rules.* / universe.* / dialogs.*
  -> scalar return or C++ fallback
```

The modules can also be called directly from your own scripts. Treat their
functions as pure helpers unless a comment says otherwise; they should not mutate
global game state.

## 2. Core modules

### 2.1 `core/events`

Installs `vangers.events.catalog`, a declarative payload schema for host events.

| Function | Description |
| --- | --- |
| `vangers.events.validate(name, payload)` | `true` or `nil, error`; required fields and types |
| `vangers.events.is_known(name)` | whether the catalog knows the event |
| `vangers.events.describe(name)` | schema description |

The catalog covers `command.result`, `command.rejected`, `trade.bought/sold`,
`mech.bought/sold`, `shop.item_restocked`, `shop.mech_restocked`.

### 2.2 `core/commands`

Installs `vangers.commands`, a validated batch queue over a host command table.
See chapter 02 for the full API.

### 2.3 `core/save_schema`

Installs `vangers.save.schema/migrate/set_versioned/version/get_versioned` on top
of `vangers.save`. See chapter 02.

### 2.4 `core/domains`

Installs `vangers.domains` with `new`, `register`, `coverage` and the default
registry of 24 rule/universe/dialog/AI modules.

### 2.5 `core/diagnostics`

Installs `profile`, `report`, `counter`, `metric`, `trace`, `deprecated`,
`console`, `snapshot`, `reset` on `vangers.diagnostics`. See chapter 01.

## 3. Data modules

### 3.1 `data/content`

Installs `vangers.content`. Validates and registers Lua content packs, delegates
type sections to `vangers.content.types.register` and items to
`vangers.content.data.define_item`. See chapter 03.

### 3.2 `data/text`

Installs `vangers.content.text`. Catalogs, placeholders, language selection and merging.
See chapter 03.

### 3.3 `data/toml`

Installs `vangers.content.toml`. A small deterministic TOML subset for layouts and Lua
content. See chapter 03.

### 3.4 `data/world_messages`

A mirror of the `game.lst` `NumMessage` block used by `ui/panels/world_messages`.
It supplies type/time/color/en/ru lines. C++ still owns `aiMessageData` and
selection. Regenerate it when the legacy `NumMessage` block changes.

## 4. Rule modules

### 4.1 `rules/armor`

| Function | Description |
| --- | --- |
| `alarm_threshold(max_armor)` | alarm threshold |
| `is_low(armor, max_armor)` | low-armor predicate |
| `repair(armor, max_armor, step)` | repair step |
| `repair_gluek(armor, max_armor)` | gluek repair |

### 4.2 `rules/bullets`

Combat bullet impact plans:

| Function | Description |
| --- | --- |
| `impact(event_id, show_id, context)` | impact event plan |
| `plan_bullet_impulse(impulse_mode, crater_show, power)` | impulse plan |
| `plan_jump_ball_quant(visible, power, delta_power)` | jump-ball quant |
| `plan_jump_ball_touch(beebonation, control_mode)` | jump-ball touch |
| `plan_bullet_vanger_touch(...)` | vanger touch plan |
| `jump_ball_impact(control_mode)` | jump-ball impact |
| `palladium_impulse(radius, distance)` | palladium impulse |

### 4.3 `rules/clock`

`advance(counter, sec, min, hour, day)` advances the game clock counters.

### 4.4 `rules/devices`

Device/door/engine plans:

| Function | Description |
| --- | --- |
| `plan_sensor_randomize(roll6)` | sensor random roll |
| `plan_sensor_luck(tiristor, luck, roll, ai_cut_luck, door_open)` | sensor luck |
| `oxygen_checkpoint_ready(...)` | oxygen checkpoint |
| `armor_sensor_restore_needed(...)` | armor sensor |
| `check_preconditions(state)` | device attach preconditions |
| `check_install(state)` | install decision |
| `detach_plan(kind, active, automat, below_safe_cap)` | detach plan |
| `trap_triggers(distance, radius)` | trap trigger |
| `trap_impulse(distance, radius, base_impulse)` | trap impulse |
| `cyclic_delay(legacy_delay, time_coefficient)` | cyclic delay |
| `door_can_open(mode, lock_flags)` | door open predicate |
| `door_can_close(mode, lock_flags)` | door close predicate |
| `tiristor_can_open(...)` | tiristor predicate |
| `tiristor_tick(...)` | tiristor tick |
| `door_tick(...)` | door tick |
| `impulse_escave_tick(...)` | escave impulse |
| `impulse_spot_tick(...)` | spot impulse |
| `sign_play_tick(...)` | sign playback |
| `cyclic_tick(...)` | cyclic tick |
| `tick_elevator(...)` | elevator tick |
| `tick_escave(...)` | escave tick |

### 4.5 `rules/economy`

Mech trade, luck, rating, goods and quest economy:

`mech_trade_price`, `clamp_mech_trade_price`, `luck_win`, `luck_loss`,
`tabutask_luck`, `advance_rating`, `home_arrival_bonus`,
`home_arrival_updates_list`, `home_arrival_sells`, `ranger_home_outcome`,
`visit_dominance`, `goods_bonus`, `goods_bonus_ready`, `harvest_place`,
`luck_roll`, `rubbox_eligible`, `treasure_stolen`,
`treasure_delivery_rewarded`, `spot_treasure_deliverable`, `theft_dominance`,
`delivery_dominance`, `arrest_succeeds`, `thief_source_eligible`,
`plan_sell_treasure`, `choose_sell_move_source`, `game_reward`,
`passenger_sale_revenge`.

### 4.6 `rules/effects`

Combat effect plans and request builders:

| Function | Description |
| --- | --- |
| `plan_destroy_media(water, has_deform, has_explosion, has_fireball, has_crater)` | medium split |
| `plan_destroy_effect(phase, destroy_class, ground_contact)` | destruction phase |
| `request(kind, name, options)` | build a validated `vangers.fx` request |
| `collect_destroy_requests(plan, position)` | collect requests |
| `audio_request(name, distance)` | build an audio request |

### 4.7 `rules/energy`

`oxygen_add`, `oxygen_use`, `apply_damage`, `regen`.

### 4.8 `rules/items`

Item/weapon/device rules. The module is large; the most useful groups:

- stowage/selection: `stowage`, `tick_timer`, `select_weapon`,
  `halve_scale`, `weapon_rate`, `select_stocked_slot`;
- gun state: `all_guns_empty`, `can_start_gun_fire`, `select_gun_target_source`,
  `plan_gun_tape_count`, `plan_gun_slot_tick`, `decide_gun_ammo`,
  `plan_gun_device_timer`, `plan_gun_device_out`;
- special weapons: `can_terminator_fire`, `plan_terminator_ammo_out`,
  `plan_beebbanoza_shot`, `plan_mole_sensor`, `plan_mole_trail`;
- inventory grants: `inventory_grant_allowed`, `inventory_grants_radar`,
  `inventory_grants_copte`;
- devices/effects: `plan_hypnotise_device`, `plan_function_active_motion`,
  `plan_function_active_mechanics`, `plan_function_expiry`,
  `device_archimedean`, `device_modulation_for_passenger`,
  `device_creates_artefact_target`;
- status/energy: `pack_shell_status`, `plan_energy_regen`, `should_use_gluek`,
  `weapon_attack_range`, `beeb_body_color_from_mechos`.

### 4.9 `rules/legacy`

Legacy `RND()` call-order adapters: `start_mech_offset`, `passenger_reset`,
`fly_farmer_param`, `crypt_item_index`, plus related helpers. Use these when a
ported domain must consume the same random sequence as the original C++.

### 4.10 `rules/lifecycle`

Slot-fit, pickup/stack, drop and use plans (cooldown, charge, energy). It
provides `plan`, `can_pickup`, `can_stack`, `drop_plan`, `use_plan` and related
helpers.

### 4.11 `rules/mechs`

`durability(mech_id)` — mech durability parity rule.

### 4.12 `rules/trade`

| Function | Description |
| --- | --- |
| `buy_price(town, item_name)` | base buy price |
| `sell_price(town, item_name)` | base sell price |
| `total(town, item_name, count)` | total base price |
| `can_buy(balance, town, item_name, count)` | affordability |
| `live_item_stock(shop, name)` | prepared stock |
| `live_stage(shop)` | prepared stage |
| `live_coef(shop, price_word)` | coefficient |
| `live_item_total(shop, count)` | live total |
| `live_can_buy(balance, shop, count)` | live affordability |
| `live_mech_net(shop)` | mech net price |
| `price_word(high, low)` | `(high << 16) + low` |
| `stock_quantity(random_offset)` | `8 + random_offset` |
| `coef(price_word, stage)` | trade coefficient |
| `sell_price_coef(base_sell_price, coef)` | sale price |

### 4.13 `rules/weapons`

`scale_damage`, `bullet`, `collision`, `allert`, `select_nearest_target`,
`plan_water_destroy`, `water_destroy_crater`, `plan_vanger_collision`,
`plan_insect_type`, `plan_insect_touch`.

## 5. Universe modules

### 5.1 `universe/bunch`

Bunch cycle, stage and cult-game logic. Key functions:

`tick`, `next_stage`, `previous_stage`, `cirt_decay`, `score_cirt`,
`can_start_game`, `next_game_stage`, `real_hunter`, `add_cirt`,
`cult_town_matches`, `game_soon_matches`, `validate_dolly_indices`,
`plan_harvest_start`, `plan_race_start_branch`, `race_start_goods_count`,
`race_start_lottery_wins`, `plan_race_join`, `can_take_start_goods`,
`apply_cirt_gather`, `can_receive_cult_goods`, `plan_harvest_delivery`,
`plan_race_delivery`, `apply_cirt_delivery`, `game_exit_stage`,
`game_wait_end_stage`, `race_wait_ticks`, `plan_harvest_farmer_spawn`.

### 5.2 `universe/dolly`

Dolly (cult goods) helpers used by bunch logic.

### 5.3 `universe/fly_farmer`

Fly-farmer spawn/behavior decisions.

### 5.4 `universe/generation`

Initial item-world planner, crypt item selection with the legacy size retry loop,
shop restock gates and stock quantities. C++ `world_generation.*` uses the same
plans in `univang.cpp`.

### 5.5 `universe/quests`

Tabutask/quest state machine: `advance`, `can_accept`, `complete`, reward and
item counter helpers. The live decision bridge calls `advance`.

### 5.6 `universe/shop`

Shop preparation, stock, assortment and price helpers used by the live shop
panels and the scalar bridge.

### 5.7 `universe/state`

Explicit actor state machine: `flying`, `entering`, `docked`, `leaving`,
`in_passage`, `dead`, with `enter_town`, `arrive_town`, `leave_town`,
`enter_passage`, `arrive_passage`, `die`, `respawn`. Invalid transitions return
`nil, error`; `run` replays a sequence.

### 5.8 `universe/vanger`

Vanger AI/order decisions: `event_decision`, `plan_emu_quant`,
`plan_escave_exit`, `plan_spot_exit`, `can_shift_orders`, plus target/route
helpers. The live decision bridge calls `event_decision`, `plan_emu_quant`,
`plan_escave_exit`, `plan_spot_exit`, `can_shift_orders`.

### 5.9 `universe/world`

World graph and route helpers.

### 5.10 `universe/world_items`

Item-world placement: `resolve_count`, `at_escave`.

## 6. AI modules

### 6.1 `ai/profile`

AI behavior profiles (aggression, caution, trade, etc.).

### 6.2 `ai/reaction`

Chooses `ignore`, `attack`, `pursue`, `flee`, `trade` or `call_guards` from
damage, health, ammo, trade and guard inputs.

### 6.3 `ai/guard`

Selects `idle`, `alert`, `engage` or `return_home` and propagates attacker alerts
to nearby guards. Sensors, navigation, weapons and RNG stay in C++.

### 6.4 `ai/universe`

Deterministic destination policy for sleeping NPCs: `choose`,
`killer_eligible`, `caravan_cargo`.

## 7. Dialog modules

### 7.1 `dialogs/condition`

Dialog condition evaluation.

### 7.2 `dialogs/diagen`

Dialog phrase selection and special phrase handling. The live bridge calls
`select_special_phrase`.

### 7.3 `dialogs/session`

Validates dialog event order and keeps a copied history: `new`, `start`, `phrase`,
`answer`, `command`, `finish`. `command(..., true)` ends the session. Rendering
and text data remain C++.

## 8. Session, player and network

### 8.1 `session/state`

Session state machine: `plan`, `apply`, `new`, `run`, states and actions. See
chapter 02.

### 8.2 `player/commands`

Validates live `move`, `enter_town`, `travel`, `universe_*`, device, weapon and
item commands, then dispatches to `vangers.world.command` or a test host. Host
methods that are not implemented return `nil, "host command is not implemented"`.

### 8.3 `player/input`

Local input intents: `move`, `turn`, `fire`, `use`, `interact`, `jump`, `brake`,
`target`; 16-entry validated queue.

### 8.4 `net/actions`

High-level network intents: `chat`, `respawn`, `request_sync`, `team`; 16-entry
queue. Transport stays in C++.

### 8.5 `net/validate`

`command`, `event` and `batch` validators reusing `core/commands` and
`core/events`; suitable for a server-side validator.

## 9. UI modules

### 9.1 `ui/state`

Screen stack and transition table: `new`, `can_transition`, `push`, `pop`,
`replace`, `current`, `apply`.

### 9.2 `ui/screen`

`screen.new/validate/apply`; each `scripts/ui/screens/<name>.lua` returns a
validated action table.

### 9.3 `ui/flow`

Shop stock/credit and quest accept/complete plans.

### 9.4 `ui/snapshot`

Deterministic textual references for headless UI scenario tests.

### 9.5 `ui/layout`

TOML layout parser/validator: `parse`, `validate`, `load`, `focus_order`,
`next_focus`, `find`, `hit_test`, `describe`.

### 9.6 `ui/renderer`

C++ bridge model: `start`, `model`, `current`, `set_language`, `language`,
`text`, `activate`, `focus_order`, `next_focus`, `hit_test`; navigation and
command tables.

### 9.7 `ui/text`

UI catalog with `en`/`ru` tables and key parity. `select` switches language.

### 9.8 `ui/panels/*`

Headless content builders for native panels:

| Module | Content |
| --- | --- |
| `parameters` | escave PARAMETERS rows |
| `shop_price` | shop PricePanel rows |
| `shop_info` | shop InfoPanel rows |
| `shop_list` | shop list rows |
| `inventory_info` | inventory item InfoPanel |
| `dialog_answers` | dialog answer menu |
| `inventory_pickup` | pickup toggle actions |
| `time_info` | day/time InfoPanel |
| `world_messages` | world AI message lines |

C++ still draws the panels and converts UTF-8 to CP866.

## 10. Other modules

### 10.1 `legacy/actint`

Converts `legacy_script_import` tables into named data, dispatches named
screen/dialog events and rejects numeric callback codes.

### 10.2 `live/decisions`

The scalar bridge called by C++. Functions:

`vanger_event`, `bunch_tick`, `can_receive_cult_goods`, `advance_tabu_task`,
`bullet_damage`, `collision_damage`, `mech_trade_price`,
`clamp_mech_trade_price`, `dialog_special_phrase`, `emu_quant`, `escave_exit`,
`spot_exit`, `can_shift_vanger_orders`, `main_menu`.

Each returns primitives; C++ falls back on missing/error/unknown values.

### 10.3 `live/text`

`vangers.live.text.add(catalog)` and `vangers.live.text.load(path)` serve
`.text` blobs through `core::TextBridge`.

### 10.4 Headless modules

`headless/scenario`, `headless/replay`, `headless/auto_rng`, `headless/ai`,
`headless/runtime_timer` are test/tool scenarios, not part of the live plan.

## 11. Calling shipped modules safely

- Treat rule functions as pure unless documented otherwise.
- Do not replace `vangers.rules.*` tables that C++ calls; extend them with new
  names.
- Check `vangers.api.version` and feature-detect optional modules.
- Keep inputs integer where the module asserts `math.type(value) == "integer"`.
- Do not assume `pairs()` order in rule tables.
- When overriding a decision, return the exact scalar shape the bridge expects;
  otherwise C++ falls back.
- A missing/erroring decision function is not fatal; it increments
  `DecisionFailures()` and uses the C++ rule.

## 12. Complete rules index

The following functions are exported by the shipped rule modules. Signatures are
`function(args)`; see the source for argument ranges and return shapes.

```text
rules/armor:
  alarm_threshold(max_armor)
  is_low(armor, max_armor)
  repair(armor, max_armor, step)
  repair_gluek(armor, max_armor)

rules/bullets:
  impact(event_id, show_id, context)
  jump_ball_impact(control_mode)
  palladium_impulse(radius, distance)
  plan_bullet_impulse(impulse_mode, crater_show, power)
  plan_bullet_vanger_touch(...)
  plan_jump_ball_quant(visible, power, delta_power)
  plan_jump_ball_touch(beebonation, control_mode)

rules/clock:
  advance(counter, sec, min, hour, day)

rules/devices:
  armor_sensor_restore_needed(armor, max_armor)
  check_install(state)
  check_preconditions(state)
  cyclic_delay(legacy_delay, time_coefficient)
  cyclic_tick(...)
  detach_plan(kind, active, automat, below_safe_cap)
  door_can_close(mode, lock_flags)
  door_can_open(mode, lock_flags)
  door_tick(...)
  impulse_escave_tick(...)
  impulse_spot_tick(...)
  oxygen_checkpoint_ready(checkpoint_data, checkpoint_count)
  plan_sensor_luck(tiristor, luck, roll, ai_cut_luck, door_open)
  plan_sensor_randomize(roll6)
  sign_play_tick(...)
  tick_elevator(...)
  tick_escave(use_flag, door_processing, door_mode, last_open)
  tiristor_can_open(mode, lock_flags, touch_count)
  tiristor_tick(...)
  trap_impulse(distance, radius, base_impulse)
  trap_triggers(distance, radius)

rules/economy:
  advance_rating(rating, delta, is_raffa, shape)
  arrest_succeeds(has_escave_item, has_matching_item)
  choose_sell_move_source(...)
  clamp_mech_trade_price(buy, sell, dead_world)
  delivery_dominance(dominance)
  game_reward(game_kind, result)
  goods_bonus(total, bonus)
  goods_bonus_ready(total, bonus)
  harvest_place(scores, player_index, player_score)
  home_arrival_bonus(shape, has_goods)
  home_arrival_sells(shape, roll_true)
  home_arrival_updates_list(shape, roll_true)
  luck_loss(luck, amount)
  luck_roll(luck, add_luck, roll)
  luck_win(luck, total, first)
  mech_trade_price(...)
  passenger_sale_revenge(...)
  plan_sell_treasure(shop_locked, has_treasure)
  ranger_home_outcome(first_zero, second_zero)
  rubbox_eligible(rubbox_count, diagen_status, is_ogorod)
  spot_treasure_deliverable(item_present, is_nobool, is_pipka)
  tabutask_luck(luck, tabu_luck, bad)
  theft_dominance(dominance)
  thief_source_eligible(...)
  treasure_delivery_rewarded(item_state)
  treasure_stolen(item_state)
  visit_dominance(dominance)

rules/effects:
  audio_request(name, distance)
  collect_destroy_requests(plan, position)
  plan_destroy_effect(phase, destroy_class, ground_contact)
  plan_destroy_media(water, has_deform, has_explosion, has_fireball, has_crater)
  request(kind, name, options)

rules/energy:
  apply_damage(armor, energy, damage)
  oxygen_add(resource, maximum, quant, coeff)
  oxygen_use(resource, quant, coeff)
  regen(energy, maximum, delta, frame_normal)

rules/items:
  all_guns_empty(empty_slots, occupied_slots)
  beeb_body_color_from_mechos(color)
  can_start_gun_fire(ready, beebonation, external_draw)
  can_terminator_fire(ground_contact)
  decide_gun_ammo(ammo, primary_available, secondary_available)
  device_archimedean(kernoboo_or_pipetka)
  device_creates_artefact_target(protractor_family)
  device_modulation_for_passenger(passenger_good)
  halve_scale(original_scale_size)
  inventory_grant_allowed(raffa)
  inventory_grants_copte(roll_zero, item_here)
  inventory_grants_radar(killer, caravan, ranger, thief)
  pack_shell_status(energy, max_energy, armor, max_armor)
  plan_beebbanoza_shot(active_gamer, hot_bugs)
  plan_gun_device_out(timer_active, amputator, degradator)
  plan_gun_device_timer(expired, charged_device, empty_device)
  plan_gun_slot_tick(fire_status, wait_status, time, wait_time)
  plan_gun_tape_count(control_mode, tape_size)
  plan_hypnotise_device(amputator, degradator, expired)
  plan_mole_sensor(mole_on, last_mole, sensor_enable, enable_ticks, radius)
  plan_mole_trail(...)
  plan_terminator_ammo_out(ammo, has_spare)
  select_gun_target_source(active, locator_present, ai_target_present)
  select_stocked_slot(stocked, rolls)
  select_weapon(slot_size, candidates)
  should_use_gluek(armor, max_armor)
  stowage(item_id)
  tick_timer(time)
  weapon_attack_range(lifetime, frame_normal, speed)
  weapon_rate(power, wait_time)

rules/mechs:
  durability(mech_id)

rules/trade:
  buy_price(town, item_name)
  can_buy(balance, town, item_name, count)
  coef(price_word, stage)
  live_can_buy(balance, shop, count)
  live_coef(shop, price_word)
  live_item_stock(shop, name)
  live_item_total(shop, count)
  live_mech_net(shop)
  live_stage(shop)
  price_word(high, low)
  sell_price(town, item_name)
  sell_price_coef(base_sell_price, coef)
  stock_quantity(random_offset)
  total(town, item_name, count)

rules/weapons:
  allert(...)
  bullet(...)
  collision(armor, damage)
  plan_insect_touch(active, beeb_type, price)
  plan_insect_type(gold_roll, middle_roll)
  plan_vanger_collision(...)
  plan_water_destroy(phase)
  scale_damage(power, original_scale_size, scale_size)
  select_nearest_target(...)
  water_destroy_crater(ground_contact, roll15)
```
