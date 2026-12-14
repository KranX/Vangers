# 07. Поставляемые Lua-модули и мост решений

Эта глава описывает модули из `scripts/`. Это штатная геймплейная логика,
используемая live-мостом и headless-harness. Это не стабильный сторонний API:
C++ мост решений вызывает конкретные функции, и модули могут меняться вместе с
правилами игры.

## 1. Как используются модули

Live-мост загружает `scripts/live/modules.toml` после `live/init.lua`. План
загружает общие host-модули, контент/текст, правила, вселенную/AI/диалоги/
сессию, UI, интенты игрока/сети и скалярный мост решений.

C++ вызывает небольшой набор функций через `vangers.live.decisions.*`.
Отсутствующая функция, ошибка Lua или кривой возврат откатываются к C++-
правилу и увеличивают `DecisionFailures()`. Мост скалярный: числа, boolean и
строки.

```text
C++ rule function
  -> core::GameplayDecisions hook
  -> vangers.live.decisions.<name>
  -> vangers.rules.* / universe.* / dialogs.*
  -> scalar return или C++ fallback
```

Модули можно вызывать и напрямую из своих скриптов. Считайте их функции
чистыми, если комментарий не говорит иначе; они не должны менять глобальное
состояние игры.

## 2. Core-модули

### 2.1 `core/events`

Устанавливает `vangers.events.catalog` — декларативную схему payload для
событий хоста.

| Функция | Описание |
| --- | --- |
| `vangers.events.validate(name, payload)` | `true` или `nil, error`; обязательные поля и типы |
| `vangers.events.is_known(name)` | знает ли каталог событие |
| `vangers.events.describe(name)` | описание схемы |

Каталог покрывает `command.result`, `command.rejected`, `trade.bought/sold`,
`mech.bought/sold`, `shop.item_restocked`, `shop.mech_restocked`.

### 2.2 `core/commands`

Устанавливает `vangers.commands` — проверяемую пакетную очередь поверх
таблицы команд хоста. Полное API — в главе 02.

### 2.3 `core/save_schema`

Устанавливает `vangers.save.schema/migrate/set_versioned/version/get_versioned`
поверх `vangers.save`. См. главу 02.

### 2.4 `core/domains`

Устанавливает `vangers.domains` с `new`, `register`, `coverage` и стандартным
реестром из 24 модулей правил/вселенной/диалогов/AI.

### 2.5 `core/diagnostics`

Устанавливает `profile`, `report`, `counter`, `metric`, `trace`, `deprecated`,
`console`, `snapshot`, `reset` на `vangers.diagnostics`. См. главу 01.

## 3. Модули данных

### 3.1 `data/content`

Устанавливает `vangers.content`. Проверяет и регистрирует Lua content-паки,
делегирует секции типов в `vangers.content.types.register`, а предметы — в
`vangers.content.data.define_item`. См. главу 03.

### 3.2 `data/text`

Устанавливает `vangers.content.text`. Каталоги, подстановки, выбор языка и слияние.
См. главу 03.

### 3.3 `data/toml`

Устанавливает `vangers.content.toml`. Небольшое детерминированное подмножество TOML для
layout-ов и Lua-контента. См. главу 03.

### 3.4 `data/world_messages`

Зеркало блока `NumMessage` из `game.lst`, используемое
`ui/panels/world_messages`. Поставляет строки type/time/color/en/ru. C++ всё
ещё владеет `aiMessageData` и выбором. Перегенерируйте модуль при изменении
legacy-блока `NumMessage`.

## 4. Модули правил

### 4.1 `rules/armor`

| Функция | Описание |
| --- | --- |
| `alarm_threshold(max_armor)` | порог тревоги |
| `is_low(armor, max_armor)` | предикат низкой брони |
| `repair(armor, max_armor, step)` | шаг ремонта |
| `repair_gluek(armor, max_armor)` | ремонт gluek |

### 4.2 `rules/bullets`

Планы попаданий снарядов:

| Функция | Описание |
| --- | --- |
| `impact(event_id, show_id, context)` | план события попадания |
| `plan_bullet_impulse(impulse_mode, crater_show, power)` | план импульса |
| `plan_jump_ball_quant(visible, power, delta_power)` | quant jump-ball |
| `plan_jump_ball_touch(beebonation, control_mode)` | касание jump-ball |
| `plan_bullet_vanger_touch(...)` | план касания венгера |
| `jump_ball_impact(control_mode)` | удар jump-ball |
| `palladium_impulse(radius, distance)` | импульс палладия |

### 4.3 `rules/clock`

`advance(counter, sec, min, hour, day)` двигает счётчики игровых часов.

### 4.4 `rules/devices`

Планы устройств/дверей/движков:

| Функция | Описание |
| --- | --- |
| `plan_sensor_randomize(roll6)` | случайный бросок сенсора |
| `plan_sensor_luck(tiristor, luck, roll, ai_cut_luck, door_open)` | удача сенсора |
| `oxygen_checkpoint_ready(...)` | кислородный чекпоинт |
| `armor_sensor_restore_needed(...)` | сенсор брони |
| `check_preconditions(state)` | предусловия прикрепления |
| `check_install(state)` | решение установки |
| `detach_plan(kind, active, automat, below_safe_cap)` | план открепления |
| `trap_triggers(distance, radius)` | триггер ловушки |
| `trap_impulse(distance, radius, base_impulse)` | импульс ловушки |
| `cyclic_delay(legacy_delay, time_coefficient)` | задержка цикла |
| `door_can_open(mode, lock_flags)` | предикат открытия |
| `door_can_close(mode, lock_flags)` | предикат закрытия |
| `tiristor_can_open(...)` | предикат тиристора |
| `tiristor_tick(...)` | тик тиристора |
| `door_tick(...)` | тик двери |
| `impulse_escave_tick(...)` | импульс эскейва |
| `impulse_spot_tick(...)` | импульс спота |
| `sign_play_tick(...)` | проигрывание знака |
| `cyclic_tick(...)` | тик цикла |
| `tick_elevator(...)` | тик лифта |
| `tick_escave(...)` | тик эскейва |

### 4.5 `rules/economy`

Торговля мехами, удача, рейтинг, товары и экономика квестов:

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

Планы эффектов боя и построители запросов:

| Функция | Описание |
| --- | --- |
| `plan_destroy_media(water, has_deform, has_explosion, has_fireball, has_crater)` | разбиение среды |
| `plan_destroy_effect(phase, destroy_class, ground_contact)` | фаза разрушения |
| `request(kind, name, options)` | собрать проверенный запрос `vangers.fx` |
| `collect_destroy_requests(plan, position)` | собрать запросы |
| `audio_request(name, distance)` | собрать аудио-запрос |

### 4.7 `rules/energy`

`oxygen_add`, `oxygen_use`, `apply_damage`, `regen`.

### 4.8 `rules/items`

Правила предметов/оружия/устройств. Модуль большой; основные группы:

- укладка/выбор: `stowage`, `tick_timer`, `select_weapon`,
  `halve_scale`, `weapon_rate`, `select_stocked_slot`;
- состояние оружия: `all_guns_empty`, `can_start_gun_fire`,
  `select_gun_target_source`, `plan_gun_tape_count`, `plan_gun_slot_tick`,
  `decide_gun_ammo`, `plan_gun_device_timer`, `plan_gun_device_out`;
- спецоружие: `can_terminator_fire`, `plan_terminator_ammo_out`,
  `plan_beebbanoza_shot`, `plan_mole_sensor`, `plan_mole_trail`;
- выдача инвентаря: `inventory_grant_allowed`, `inventory_grants_radar`,
  `inventory_grants_copte`;
- устройства/эффекты: `plan_hypnotise_device`, `plan_function_active_motion`,
  `plan_function_active_mechanics`, `plan_function_expiry`,
  `device_archimedean`, `device_modulation_for_passenger`,
  `device_creates_artefact_target`;
- статус/энергия: `pack_shell_status`, `plan_energy_regen`, `should_use_gluek`,
  `weapon_attack_range`, `beeb_body_color_from_mechos`.

### 4.9 `rules/legacy`

Адаптеры порядка вызовов legacy `RND()`: `start_mech_offset`,
`passenger_reset`, `fly_farmer_param`, `crypt_item_index` и связанные хелперы.
Используйте их, когда портированный домен должен потребить ту же случайную
последовательность, что оригинальный C++.

### 4.10 `rules/lifecycle`

Планы подбора/стека/выброса/использования (cooldown, charge, energy):
`plan`, `can_pickup`, `can_stack`, `drop_plan`, `use_plan` и связанные.

### 4.11 `rules/mechs`

`durability(mech_id)` — правило прочности меха.

### 4.12 `rules/trade`

| Функция | Описание |
| --- | --- |
| `buy_price(town, item_name)` | базовая цена покупки |
| `sell_price(town, item_name)` | базовая цена продажи |
| `total(town, item_name, count)` | суммарная базовая цена |
| `can_buy(balance, town, item_name, count)` | доступность |
| `live_item_stock(shop, name)` | подготовленный запас |
| `live_stage(shop)` | подготовленная стадия |
| `live_coef(shop, price_word)` | коэффициент |
| `live_item_total(shop, count)` | live-сумма |
| `live_can_buy(balance, shop, count)` | live-доступность |
| `live_mech_net(shop)` | net-цена меха |
| `price_word(high, low)` | `(high << 16) + low` |
| `stock_quantity(random_offset)` | `8 + random_offset` |
| `coef(price_word, stage)` | торговый коэффициент |
| `sell_price_coef(base_sell_price, coef)` | цена продажи |

### 4.13 `rules/weapons`

`scale_damage`, `bullet`, `collision`, `allert`, `select_nearest_target`,
`plan_water_destroy`, `water_destroy_crater`, `plan_vanger_collision`,
`plan_insect_type`, `plan_insect_touch`.

## 5. Модули вселенной

### 5.1 `universe/bunch`

Логика циклов банча, стадий и культовых игр:

`tick`, `next_stage`, `previous_stage`, `cirt_decay`, `score_cirt`,
`can_start_game`, `next_game_stage`, `real_hunter`, `add_cirt`,
`cult_town_matches`, `game_soon_matches`, `validate_dolly_indices`,
`plan_harvest_start`, `plan_race_start_branch`, `race_start_goods_count`,
`race_start_lottery_wins`, `plan_race_join`, `can_take_start_goods`,
`apply_cirt_gather`, `can_receive_cult_goods`, `plan_harvest_delivery`,
`plan_race_delivery`, `apply_cirt_delivery`, `game_exit_stage`,
`game_wait_end_stage`, `race_wait_ticks`, `plan_harvest_farmer_spawn`.

### 5.2 `universe/dolly`

Хелперы культовых товаров (dolly), используемые логикой банча.

### 5.3 `universe/fly_farmer`

Решения спавна/поведения fly-farmer.

### 5.4 `universe/generation`

Планировщик начального мира предметов, выбор предмета крипта с legacy-циклом
повторов по размеру, гейты рестока магазина и количества запаса. C++
`world_generation.*` использует те же планы в `univang.cpp`.

### 5.5 `universe/quests`

Машина состояний табутасков/квестов: `advance`, `can_accept`, `complete`,
награды и счётчики предметов. Live-мост вызывает `advance`.

### 5.6 `universe/shop`

Подготовка магазина, запас, ассортимент и ценовые хелперы, используемые live-
панелями магазина и скалярным мостом.

### 5.7 `universe/state`

Явная машина состояний актёра: `flying`, `entering`, `docked`, `leaving`,
`in_passage`, `dead`, с `enter_town`, `arrive_town`, `leave_town`,
`enter_passage`, `arrive_passage`, `die`, `respawn`. Неверные переходы
возвращают `nil, error`; `run` проигрывает последовательность.

### 5.8 `universe/vanger`

Решения AI/приказов венгера: `event_decision`, `plan_emu_quant`,
`plan_escave_exit`, `plan_spot_exit`, `can_shift_orders` и хелперы целей/
маршрутов. Live-мост вызывает `event_decision`, `plan_emu_quant`,
`plan_escave_exit`, `plan_spot_exit`, `can_shift_orders`.

### 5.9 `universe/world`

Хелперы графа миров и маршрутов.

### 5.10 `universe/world_items`

Размещение предметов в мире: `resolve_count`, `at_escave`.

## 6. Модули AI

### 6.1 `ai/profile`

Профили поведения AI (агрессия, осторожность, торговля и т.д.).

### 6.2 `ai/reaction`

Выбирает `ignore`, `attack`, `pursue`, `flee`, `trade` или `call_guards` по
урону, здоровью, патронам, торговле и охране.

### 6.3 `ai/guard`

Выбирает `idle`, `alert`, `engage` или `return_home` и передаёт тревоги
ближайшим охранникам. Сенсоры, навигация, оружие и RNG остаются в C++.

### 6.4 `ai/universe`

Детерминированная политика целей для спящих NPC: `choose`,
`killer_eligible`, `caravan_cargo`.

## 7. Модули диалогов

### 7.1 `dialogs/condition`

Вычисление условий диалога.

### 7.2 `dialogs/diagen`

Выбор фраз диалога и специальных фраз. Live-мост вызывает
`select_special_phrase`.

### 7.3 `dialogs/session`

Проверяет порядок событий диалога и хранит копию истории: `new`, `start`,
`phrase`, `answer`, `command`, `finish`. `command(..., true)` завершает сессию.
Рендер и текстовые данные остаются в C++.

## 8. Сессия, игрок и сеть

### 8.1 `session/state`

Машина состояний сессии: `plan`, `apply`, `new`, `run`, состояния и действия.
См. главу 02.

### 8.2 `player/commands`

Проверяет live-команды `move`, `enter_town`, `travel`, `universe_*`,
устройств, оружия и предметов, затем передаёт в `vangers.world.command` или
тестовый хост. Нереализованные методы хоста возвращают
`nil, "host command is not implemented"`.

### 8.3 `player/input`

Локальные интенты ввода: `move`, `turn`, `fire`, `use`, `interact`, `jump`,
`brake`, `target`; проверяемая очередь на 16 записей.

### 8.4 `net/actions`

Высокоуровневые сетевые интенты: `chat`, `respawn`, `request_sync`, `team`;
очередь на 16 записей. Транспорт остаётся в C++.

### 8.5 `net/validate`

Валидаторы `command`, `event` и `batch`, переиспользующие `core/commands` и
`core/events`; подходят для серверного валидатора.

## 9. UI-модули

### 9.1 `ui/state`

Стек экранов и таблица переходов: `new`, `can_transition`, `push`, `pop`,
`replace`, `current`, `apply`.

### 9.2 `ui/screen`

`screen.new/validate/apply`; каждый `scripts/ui/screens/<name>.lua` возвращает
проверенную таблицу действий.

### 9.3 `ui/flow`

Планы запаса/кредитов магазина и принятия/завершения квестов.

### 9.4 `ui/snapshot`

Детерминированные текстовые ссылки для headless-тестов UI-сценариев.

### 9.5 `ui/layout`

Парсер/валидатор TOML-layout-ов: `parse`, `validate`, `load`, `focus_order`,
`next_focus`, `find`, `hit_test`, `describe`.

### 9.6 `ui/renderer`

Мост к C++: `start`, `model`, `current`, `set_language`, `language`, `text`,
`activate`, `focus_order`, `next_focus`, `hit_test`; таблицы навигации и
команд.

### 9.7 `ui/text`

UI-каталог с таблицами `en`/`ru` и паритетом ключей. `select` переключает язык.

### 9.8 `ui/panels/*`

Headless-построители контента для нативных панелей:

| Модуль | Содержимое |
| --- | --- |
| `parameters` | строки PARAMETERS эскейва |
| `shop_price` | строки PricePanel магазина |
| `shop_info` | строки InfoPanel магазина |
| `shop_list` | строки списка магазина |
| `inventory_info` | InfoPanel предмета инвентаря |
| `dialog_answers` | меню ответов диалога |
| `inventory_pickup` | действия переключателей подбора |
| `time_info` | InfoPanel дня/времени |
| `world_messages` | строки AI-сообщений мира |

C++ по-прежнему рисует панели и конвертирует UTF-8 в CP866.

## 10. Прочие модули

### 10.1 `legacy/actint`

Преобразует таблицы `legacy_script_import` в именованные данные, диспетчеризует
именованные экранные/диалоговые события и отклоняет числовые коды callback-ов.

### 10.2 `live/decisions`

Скалярный мост, вызываемый C++. Функции:

`vanger_event`, `bunch_tick`, `can_receive_cult_goods`, `advance_tabu_task`,
`bullet_damage`, `collision_damage`, `mech_trade_price`,
`clamp_mech_trade_price`, `dialog_special_phrase`, `emu_quant`, `escave_exit`,
`spot_exit`, `can_shift_vanger_orders`, `main_menu`.

Каждая возвращает примитивы; C++ откатывается при отсутствии/ошибке/
неизвестном значении.

### 10.3 `live/text`

`vangers.live.text.add(catalog)` и `vangers.live.text.load(path)` отдают
`.text`-блобы через `core::TextBridge`.

### 10.4 Headless-модули

`headless/scenario`, `headless/replay`, `headless/auto_rng`, `headless/ai`,
`headless/runtime_timer` — тестовые/инструментальные сценарии, не часть live-
плана.

## 11. Безопасный вызов поставляемых модулей

- Считайте функции правил чистыми, если не сказано иначе.
- Не заменяйте таблицы `vangers.rules.*`, которые вызывает C++; расширяйте их
  новыми именами.
- Проверяйте `vangers.api.version` и наличие опциональных модулей.
- Передавайте целые там, где модуль проверяет
  `math.type(value) == "integer"`.
- Не полагайтесь на порядок `pairs()` в таблицах правил.
- При переопределении решения возвращайте точную скалярную форму, которую ждёт
  мост; иначе C++ откатится.
- Отсутствующая/упавшая функция решения не фатальна; она увеличивает
  `DecisionFailures()` и использует C++-правило.

## 12. Полный индекс правил

Ниже — функции, экспортируемые поставляемыми модулями правил. Сигнатуры —
`function(args)`; диапазоны аргументов и формы возврата смотрите в исходниках.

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
