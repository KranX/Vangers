# Чеклист конкретных задач по чистке C++

Статус: **working checklist**. Детализация
[incremental-cleanup-plan.md](incremental-cleanup-plan.md) до задач уровня
«файл → изменение → проверка».

Правила ведения:

- Один пункт = один небольшой коммит/PR (или серия строго механических
  коммитов), без изменения поведения, протокола, сохранений и `mod-api`.
- Бюджеты в `scripts/architecture/legacy_budget.toml` только уменьшаются;
  снижение бюджета входит в тот же коммит, что и удаление нарушения.
- Пункт отмечается `[x]` только после зелёной сборки, `ctest` и профильных
  тестов (shadow/replay/save/mod-api для затронутой области).
- Если изменение ломает replay/desync/golden/save-тест — оно откатывается
  или дробится мельче; поведение не «подгоняется» под новый код.
- Точные числа baseline и текущие остатки берутся из отчёта
  `architecture_guard`, а не из этого документа. Числа ниже — снимок на
  момент составления плана (коммит `2bb21d8a`).

## Definition of Done для любого пункта

- [ ] Сборка проходит на доступных платформах (минимум Windows/MSVC и Linux).
- [ ] `ctest --test-dir <build> --output-on-failure` зелёный.
- [ ] Для затронутой области зелёные профильные тесты: `network_*` и
  `script_*shadow*`/`script_*replay*`/`script_*save*` для сети/симуляции;
  `ui_*` и `script_ui_*` для UI; `save`/`mod_api_ci` при изменении
  сериализации/модовых контрактов.
- [ ] `architecture_guard` зелёный, бюджет соответствующего нарушения
  уменьшен (или нарушение перенесено в явно запланированный остаток).
- [ ] В коммите нет новых `extern`/глобальных определений и новых
  запрещённых include-рёбер.
- [ ] Изменение не меняет wire-протокол, формат сохранений и `mod-api`.

## Быстрый старт: первые коммиты

- [x] 1. Добавить `tests/architecture_guard_test.cpp`,
  `scripts/architecture/legacy_budget.toml` и ctest-цели (CLEAN-01).
- [x] 2. Зафиксировать baseline и бюджеты 0 для `core`/`script`/`settings`
  (CLEAN-02, CLEAN-10).
- [x] 3. Убрать глобальный `network_object_store` (CLEAN-21.1).
- [ ] 4. Убрать прямые `script/*` include из `network.cpp`,
  `network_game_mode_runtime.cpp`, `network_game_settings.cpp` (CLEAN-11).
- [x] 5. Ввести `NetworkState`/фасад и мигрировать `terra/vmap.cpp`,
  `iscreen/iscr_fnc.cpp`, `actint/*` (CLEAN-21.2–21.3).
- [x] 6. Мигрировать `NetworkON` в `units/*`, затем `uvs/*`; удалить
  `extern` из `network.h` (CLEAN-21.3).
- [x] 7. Начать `AppState`: `GameQuantReturnValue`, `IsMainMenu`, `RTO_*`,
  `Quit`/`Dead`/`Pause` (CLEAN-22.1).

---

## 0. Рамка, baseline и guard (CLEAN-00..02)

### CLEAN-00. План и ссылки

- [x] Написать `docs/spec/architecture/incremental-cleanup-plan.md`.
- [x] Добавить ссылку в `docs/spec/architecture/plan.md` и
  `docs/spec/README.md`.
- [x] Добавить ссылку на этот чеклист в `docs/spec/README.md` и
  `docs/spec/architecture/plan.md`.
- [x] Зафиксировать в шапке плана commit/date baseline после CLEAN-02.

### CLEAN-01. `architecture_guard_test`

- [x] Создать `tests/architecture_guard_test.cpp` по образцу
  `tests/ui_content_guard_test.cpp` (toml11 + `std::filesystem`, без новых
  внешних зависимостей).
- [x] Реализовать режимы запуска:
  - [x] `includes` — сканировать `src/**/*.{cpp,h,hpp}`, разрешать include
    относительно каталога файла, `src/`, `lib/xtool`, `lib/xgraph`,
    `lib/xsound`; определять компонент-источник и компонент-цель.
  - [x] `externs` — считать `extern`-переменные по каталогам (не путать с
    `extern "C" {` и `extern`-функциями; учитывать многострочные
    объявления).
  - [x] `globals` — эвристика верхнеуровневых определений переменных в
    `.cpp`/`.h` (исключать `static`, `constexpr`, `inline const`, функции,
    классы, typedef/using).
  - [x] `clean-targets` — отдельно проверять `src/core`, `src/script`,
    `src/settings`: 0 include `global.h`/`common.h`/`runtime.h`/legacy-
    каталогов.
  - [x] `budget` — сравнивать фактические значения с
    `scripts/architecture/legacy_budget.toml`; падать при превышении и
    печатать `файл:строка`, ребро/символ, факт и бюджет.
- [x] Создать `scripts/architecture/legacy_budget.toml` (формат `version = 1`,
  `[include_budgets]`, `[extern_budgets]`, `[global_budgets]`).
- [x] Зарегистрировать в `tests/CMakeLists.txt` рядом с
  `ui_content_guard_test`:
  - [x] `ADD_EXECUTABLE(architecture_guard_test ...)`;
  - [x] `TARGET_COMPILE_DEFINITIONS(... TEST_SRC_DIR="${PROJECT_SOURCE_DIR}/src"
    TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts")`;
  - [x] `TARGET_LINK_LIBRARIES(... toml11::toml11)`;
  - [x] `ADD_TEST(NAME architecture_includes COMMAND architecture_guard_test
    includes)`;
  - [x] `ADD_TEST(NAME architecture_externs ... externs)`;
  - [x] `ADD_TEST(NAME architecture_globals ... globals)`;
  - [x] `ADD_TEST(NAME architecture_clean_targets ... clean-targets)`.
- [x] Проверить, что CI-workflow запускает `ctest` и новые тесты попадают в
  прогон; если нет — добавить целевой шаг.
- [ ] Добавить в guard защиту от увеличения бюджета: изменение allowlist
  вверх должно явно требовать отдельного режима/ревью и не проходить как
  обычное обновление.
- [x] Тест-проверка: временно добавить `extern int test_bad;` и
  `#include "actint/actint.h"` в `src/core/` — guard должен упасть; убрать.

### CLEAN-02. Baseline

- [x] Прогнать guard и сгенерировать стартовый отчёт по текущему дереву.
- [x] Записать в `scripts/architecture/legacy_budget.toml` исходные бюджеты
  (ориентир — таблицы §2.2 плана):
  - [x] `extern_budgets`: `units=226`, `actint=176`, `iscreen=158`,
    `src-root=131`, `3d=125`, `uvs=83`, `terra=63`, `ui=59`,
    `particle=25`, `sound=8`, `dast=7`.
  - [x] `include_budgets` (основные рёбра): `units->src-root=59`,
    `units->3d=40`, `units->particle=39`, `units->terra=24`,
    `units->uvs=12`, `units->actint=9`, `units->script=1`;
    `ui->actint=55`, `ui->iscreen=25`, `ui->script=4`;
    `uvs->units=18`, `uvs->actint=8`, `uvs->script=4`;
    `actint->ui=18`, `actint->iscreen=18`;
    `iscreen->actint=19`, `iscreen->ui=3`;
    `3d->units=6`, `3d->terra=6`;
    `particle->units=2`, `terra->3d=7`.
  - [x] `clean-targets`: `core=0`, `script=0`, `settings=0`.
- [x] Записать в план дату/коммит baseline и команду запуска guard-отчёта.
- [x] Убедиться, что `ctest` с новыми тестами зелёный на чистом дереве.

**Gate этапа:** guard работает в CI, baseline зафиксирован, намеренное новое
нарушение валит сборку/тест.

---

## 1. Чистые островки и script-мост (CLEAN-10..12)

### CLEAN-10. Защита `core`/`script`/`settings`

- [x] Убедиться, что `architecture_clean_targets` проверяет не только
  include, но и отсутствие локальных `extern` на legacy-символы в
  `src/core`, `src/script`, `src/settings`.
- [x] Проверить новые заголовки в этих библиотеках: не тянут `global.h`,
  `common.h`, `runtime.h`, legacy-типы.
- [x] Зафиксировать в `scripts/architecture/legacy_budget.toml` бюджеты 0
  для всех трёх целей (неявный 0 для отсутствующих записей).

### CLEAN-11. Единственная дверь в script

- [ ] Определить публичный контракт моста:
  `src/legacy/live_bridge_api.h` (или явно оформить существующий
  `src/uvs/live_bridge.h` как публичный API) с callback/структурами без
  включения `script/*` в вызывающий код.
- [ ] Убрать прямые `#include "script/..."` из не-bridge файлов:
  - [ ] `src/network.cpp:22` — `script/game_mode.h`;
  - [ ] `src/network.cpp:39` — `script/live_session.h`;
  - [ ] `src/network_game_mode_runtime.cpp:3` — `script/game_mode.h`;
  - [ ] `src/network_game_settings.cpp:4` — `script/game_mode.h`;
  - [ ] `src/road.cpp:83` — `script/live_session.h`;
  - [ ] `src/units/hobj.cpp:17` — `../script/game_mode.h`;
  - [ ] `src/ui/ui_renderer.cpp:24` — `script/live_session.h`;
  - [ ] разобрать `script/ui_model.h` в `src/ui/acs_content.h:4`,
    `src/ui/layout_source.h:4`, `src/ui/layout_source.cpp:3`,
    `src/ui/ui_renderer.h:4`: либо вынести нейтральные DTO в разрешённый
    value-заголовок, либо провести через мост.
- [ ] Переместить реализацию `LiveGameModeBridge` из `src/network.cpp` в
  адаптер (`src/legacy/` или существующий bridge-слой) и вызывать её через
  callbacks.
- [ ] В guard'е разрешить `script/*` только bridge-файлам; бюджет
  `network->script`, `units->script` и `ui->script` снижать по мере
  переноса.
- [ ] Прогнать `network_game_mode_runtime_test`, `network_game_settings_test`,
  `script_game_mode_test`, `script_live_*` и `mod_api_ci`.

### CLEAN-12. Бюджет bridge-файлов

- [ ] Зафиксировать список bridge-файлов как единственное исключение:
  `src/uvs/live_bridge.cpp`, `src/uvs/live_commands.cpp`,
  `src/uvs/live_orders.cpp`, `src/uvs/live_content.cpp`,
  `src/uvs/live_*.cpp`, `src/units/live_intents.cpp`,
  `src/units/scripted_world_object.{h,cpp}`.
- [ ] Начать с `src/units/scripted_world_object.cpp`: по одному убирать
  legacy-include (3d, actint, network, terra, particle, uvs, units), заменяя
  их на value-типы/фасады; каждый шаг — отдельный коммит с уменьшением
  бюджета.
- [ ] Проверить, что новые файлы не попадают в bridge-исключение
  автоматически.

**Gate этапа:** `vangers_core`, `vangers_script`, `vangers_settings` — 0;
прямых script-include вне bridge нет; бюджеты уменьшены.

---

## 2. Инкапсуляция глобалов (CLEAN-20..24)

### CLEAN-20. Каркас `src/legacy/`

- [x] Создать `src/legacy/legacy_state.h` и `src/legacy/legacy_state.cpp`
  (контексты/аксессоры из §4.1 плана).
- [x] Добавить новые файлы в `src/CMakeLists.txt` (`vangers_SRCS`).
- [x] Создать переходные аксессоры (`*_state()`/`inline`-ссылки в
  `legacy_state.h`, временно до появления полноценных фасадов).
- [ ] Правило для ревью: новый код не включает `legacy_state.h` целиком и не
  использует `LegacyRuntime` напрямую — только узкие фасады (зафиксировать
  в review-правилах/CI).

### CLEAN-21. `network_object_store` и сетевые глобалы

#### 21.1. `network_object_store` → явная зависимость

- [x] Удалить `extern NetworkObjectStore network_object_store;` из
  `src/network_object_store.h`.
- [x] Удалить глобальное определение из `src/network_object_store.cpp`.
- [x] Ввести `src/network_session_context.h` (или встроить в существующий
  контекст сессии) с полем `NetworkObjectStore objects;`.
- [x] Передать `NetworkObjectStore&`/`const NetworkObjectStore&` в функции
  `src/network.cpp`, которые сейчас используют глобал (18 обращений):
  - [x] `Find`/`Snapshot`/`All` wrappers (район строк 1553–1589);
  - [x] запросы прогресса/режимов (район 1711, 1732, 2270, 2360, 2436);
  - [x] обработка `OBJECT_CREATED`/`OBJECT_REMOVED`/snapshot (район
    3879–3937);
  - [x] сбросы состояния (район 4058, 4080, 4243).
- [x] В `src/network_object_world.cpp` принимать store параметром.
- [ ] Перенести создание/обновление `ScriptedWorldObject` в
  presentation-адаптер (см. CLEAN-31).
- [x] Обновить `tests/network_object_store_test.cpp` при необходимости;
  прогнать `network_object_store_test`, `network_protocol_test`,
  `network_game_mode_runtime_test`.
- [x] Убрать запись `network_object_store` из `extern`-бюджета (остаток 0).

#### 21.2. `LegacyNetworkState` и фасад

- [x] Добавить в `NetworkState` поля: `on`, `global_station`, `local_station`,
  `local_net_environment`, `rnd`.
- [x] Вынести определения `my_player_body`, `my_player_data`, `players_list`,
  `main_socket`, `my_server_data`, `object_ID_offsets`, `stuff_ID_offsets` в
  `src/legacy/legacy_network_state.cpp` за узкие аксессоры
  (`legacy::my_player_body()`, `main_socket()`, ...); extern-объявления
  удалены из `network.h`, `hobj.cpp` больше не определяет offset.
- [x] Вынести оставшиеся сетевые поля `global_time`, `events_in`, `events_out`
  через аксессоры (`net_global_time()`, `events_in()`, `events_out()`).
- [x] Вынести определения:
  - [x] `NetworkON`, `NetRnd` из `src/network.cpp`;
  - [x] `LocalNetEnvironment`, `LocalStationID`, `GlobalStationID` из
    `src/units/hobj.cpp`;
  - [x] сетевые глобалы `my_player_body`/`my_player_data`/`players_list`/
    `my_server_data`/`main_socket`/`object_ID_offsets`/`stuff_ID_offsets`
    из `src/network.cpp`/`network.h`/`src/units/hobj.cpp`.
- [ ] Ввести узкий фасад с функциями
  (`network_active()`, `set_network_active()`, ...), возвращающий/меняющий
  только нужные поля; сейчас используются переходные `inline`-аксессоры
  `network_on()`, `global_station()`, `local_station()`,
  `local_net_environment()`, `net_rnd()`.
- [x] Удалить дубли `extern` из `src/network.h` и других заголовков после
  миграции потребителей (`NetworkON`, `NetRnd`, станции).

#### 21.3. Миграция потребителей `NetworkON`/станций (пакетами)

- [x] `src/terra/vmap.cpp` — `NetworkON` → аксессор.
- [x] `src/iscreen/iscr_fnc.cpp` — `NetworkON`/станции → аксессор.
- [x] `src/actint/`: `aci_scr.cpp`, `actint.cpp`, `ascr_fnc.cpp` → аксессор.
- [x] `src/units/`: `hobj.cpp`, `items.cpp`, `mechos.cpp`, `moveland.cpp`,
  `sensor.cpp` → аксессор; `GlobalStationID` в `mechos.cpp` заменён
  аксессором.
- [x] `src/uvs/`: `diagen.cpp`, `univang.cpp`, `live_commands.cpp`,
  `live_orders.cpp` → аксессор.
- [x] `src/iscreen/i_chat.cpp` — `GlobalStationID` → аксессор.
- [x] `src/road.cpp` и `src/network.cpp` — перевести на
  `network_state()`/аксессор; удалить старые определения и `extern`.
- [x] После каждого каталога уменьшать `extern_budgets` и
  `include_budgets`; следить, чтобы `units`/`uvs`/`actint`/`terra`/
  `sound`/`iscreen` не получали новых зависимостей от `network.h`.

### CLEAN-22. Состояние приложения и мира

#### 22.1. `LegacyAppState` и RTO

- [x] Перенести в `AppState` определения из `src/road.cpp`:
  `Quit`, `Dead`, `Pause`, `Redraw`, `FirstDraw`, `GameOverTrigger`,
  `GameQuantReturnValue`, `IsMainMenu`, `RTO_GAME_QUANT_TIMER`,
  `GAME_TIME_COEFF`, `TimerMode`.
- [x] Убрать глобальный `IsMainMenu` из логики `BaseRTO::SetNext`
  (`src/runtime.h`) — использовать `legacy::is_main_menu()`.
- [x] `GameQuantRTO::Quant` в `src/road.cpp` перевести на
  `game_quant_return_value()`; `gqObj` оставить в wiring/контексте.
- [x] Мигрировать потребителей `Quit`/`Dead`/`Pause`/`Redraw`/
  `GameQuantReturnValue`/`GameOverTrigger`/`TimerMode` по каталогам
  (`units`, `uvs`, `actint`, `iscreen`, `terra`, `sound`, `road.cpp`),
  проверяя `script_combat_replay_test`, `script_replay_test`, save-тесты.
- [x] Удалить дублирующие `extern` из `runtime.h`/`common.h`/`road.cpp`.
- [ ] Зафиксировать: `road.cpp` больше не склад глобальных определений.

#### 22.2. `LegacyWorldState`

- [x] Перенести в `WorldState`: `GamerResult`, `WorldTable`, `ConTimer` (доступ
  через `legacy::gamer_result()`, `legacy::world_table()`,
  `legacy::con_timer()`).
- [x] Перенести в `WorldState` флаги/счётчики мира:
  `uvsCurrentCycle`, `uvsBunchNumber`, `uvsKronActive`,
  `uvsCurrentWorldUnable`, `uvsGamerWaitGame`, `uvsRandomWorld`,
  `uvsUnikumeMechos`, `uvsQuantity`, `uvsNetworkChangeWorld`, `GamePoint`,
  `aiCutLuck`, `aiCutDominance`.
- [x] Перенести в `WorldState` таблицы/указатели типов из §4.1 плана
  (`BaseWorldCount`, `uvsMechosTable`, `uvsItemTable`, `MAX_ITEM_TYPE`,
  `MAX_MECHOS_TYPE`, `GMechos`, `GItem`, `GGamer`, `GGamerMechos`,
  `GTreasureItem`); мёртвое `extern VangerLuck` удалено. Тестовые заглушки
  `uvs_live_*` используют публичные аксессоры.
- [x] Добавить узкие аксессоры `legacy::current_world()`,
  `legacy::gamer()`, `legacy::gamer_result()`, `legacy::world_table()`,
  `legacy::con_timer()`.
- [x] Удалить старые определения/дубли `extern` для
  `CurrentWorld`/`Gamer`/`GamerResult`/`WorldTable`/`ConTimer`:
  `network.h`, `uvs/univang.h`, `units/hobj.h`, `actint/actint.cpp`,
  `terra/vmap.cpp`, `sound/sound.cpp`, `units/hobj.cpp`,
  `uvs/univang.cpp`, `uvs/diagen.cpp`, `actint/ascr_fnc.cpp`;
  `lib/xgraph/xside.cpp` использует `getCurWorldId()`-мост.
- [x] Мигрировать `CurrentWorld` пакетами по каталогам (начинать с файлов
  с меньшим числом использований):
  - [x] `src/sound/sound.cpp`, `src/terra/vmap.cpp`;
  - [x] `src/actint/actint.cpp`, `src/actint/ascr_fnc.cpp`,
    `src/iscreen/iscr_fnc.cpp`;
  - [x] `src/units/effect.cpp`, `src/units/items.cpp`,
    `src/units/moveland.cpp`, `src/units/sensor.cpp`,
    `src/units/hobj.cpp`/`hobj.h`, `src/units/mechos.cpp`,
    `src/units/scripted_world_object.cpp`;
  - [x] `src/uvs/univang.cpp`/`univang.h`, `src/uvs/live_bridge.cpp`,
    `src/uvs/live_commands.cpp`, `src/uvs/live_orders.cpp`;
  - [x] `src/network.cpp`/`network.h`, `src/road.cpp`, оставшиеся файлы из
    guard-отчёта.
- [x] Мигрировать `Gamer` пакетами:
  - [x] `src/actint/ascr_fnc.cpp`;
  - [x] `src/units/hobj.cpp`, `src/units/mechos.cpp`, `src/units/sensor.cpp`;
  - [x] `src/uvs/univang.cpp`, `src/uvs/live_bridge.cpp`,
    `src/uvs/live_commands.cpp`, `src/uvs/live_orders.cpp`.
- [x] Мигрировать `GamerResult`, `WorldTable` и `ConTimer` пакетами
  (`actint`, `units`, `uvs`, `road.cpp`) и снизить бюджеты.
- [x] После обнуления потребителей удалить старые определения/аксессоры
  для `CurrentWorld`/`Gamer`/`GamerResult`/`WorldTable`/`ConTimer` и снизить
  бюджеты.
- [x] Прогнать shadow/replay/desync/save-тесты и сверить поведение
  (`script_world_shadow_test`, `script_combat_shadow_test`,
  `script_live_replay_test`, `script_net_desync_test` и др.) — в полном
  `ctest` зелёные.

### CLEAN-23. Рендер, ГПСЧ, UI и диспетчеры

- [x] `LegacyRenderState`: перенести `XSIDE`, `YSIDE`, `XSIZE`, `YSIZE`,
  `DepthShow`, `ColorShow`/`SkipShow`, `AdvancedView`, `WorldPalData`,
  `WorldPalNum`, `WorldPalCurrent`; заменить extern-объявления на
  аксессоры.
- [x] `LegacyRenderState`: перенести `palbuf`, `palbufA/C/Org/Int/Black/Src`
  в `RenderState` и заменить extern-объявления аксессорами.
- [x] `LegacyRenderState`: перенести camera-переменные (`ViewX/Y/Z`,
  `TurnAngle`, `SlopeAngle`, `ScreenCX/CY`, `ScaleMap*`, `preViewY`,
  `camera_*`, `stop_camera`) в `CameraState`; standalone `surmap` переведён на
  те же аксессоры.
- [ ] `LegacyRenderState`: перенести оставшиеся рендер-флаги.
- [x] `LegacyRng`: вынести `RNDVAL`, `realRNDVAL`;
  сохранить начальное состояние и **точную** последовательность; покрыть
  `core_rng_test` и replay/desync-тестами (зелёные).
- [x] `LegacyUiState`/`LegacyInputState`: перенести `iScrOpt`, `acsScrD`,
  `aScrDisp`, `iChatON`, `iMouse*` в `UiState`/`InputState` и заменить
  extern-объявления аксессорами.
- [x] `LegacyUiState`/`LegacyInputState`: перенести UI-флаги
  `iScreenOffs`/`iScreenOffsDelta`/`iScreenTargetOffs`, `iScreenLastInput`,
  `iScreenChat`, `iScreenActive`, `iFirstInit`, `iFrameFlag`, `iCurMultiGame`,
  `iEvLineID` в `UiState` и заменить extern-объявления аксессорами.
- [x] `LegacyUiState`/`LegacyInputState`: перенести `iScrDisp` и `iMovedObj`
  в `UiState` (`iscreen_dispatcher()`, `moved_object()`).
- [x] `LegacyAudioState`: перенести audio-флаги `SoundFlag`, `SoundVolumeCD`,
  `SoundVolumePanning`, `MusicON`, `EffectInUse`/`EffectInUsePriory`,
  `sndBackgroundMax`/`sndStepMax`/`sndScratchMax`, `EngineNoise`,
  `BackgroundSound`, `MuteLog`, `KeepON`, `aciAutoRun` в `AudioState`;
  локальные счётчики `lastSoundFlag`/`EffectInFrequence`/`activeWTRACK`
  сделать `static`, мёртвый `NumBackgroundsEff` удалён.
- [x] `LegacyUiState`: перенести состояние чата (`iChatExit`, `iChatSkip`,
  `iChatFilter`/`iChatFilterID`, `iChatMUTE`, `iChatBackLog`,
  `iChatCursorFlag`/`iChatCursorTimer`) в `UiState`; файловые цвета и
  объекты чата в `i_chat.cpp` сделать `static`, extern из `i_chat.h` удалён.
- [x] `LegacyUiState`: перенести экранные флаги/указатели `EventFlag`,
  `CurEvComm`, `iAbortGameFlag`/`iAbortGameMode`, `iLayoutEscaveInputHook`,
  `iVideoPath`/`iVideoPathDefault`, `HFntTable`, `iNumFonts`,
  `iScrFontTable`, `iBoundsLog`, `iCurHall`, `actIntLog` в `UiState`;
  extern-объявления удалены из `iscreen.h` и исходников.
- [x] `LegacyUiState`: перенести разряды кредитов `aciCurCredits00..07`
  в `UiState::credits` (`legacy::credits()`), убрать `extern`-простыню из
  `credits.h` и дублирующие определения.
- [x] `LegacyUiState`: перенести HUD/инвентарное состояние из `item_api.h`:
  `aciCurEnergy`/`aciMaxEnergy`, `aciCurArmor`/`aciMaxArmor`,
  `aciPickupItems`/`aciPickupDevices`, `aciRacingFlag`,
  `aciCurRaceType`/`aciCurRaceInfo`, `aciGamerColor`,
  `aci_curLocationName`, `GameOverID`/`GameOverText`, `iShopItem`;
  extern-объявления из `item_api.h` и дубли определений удалены.
- [x] `LegacyUiState`: перенести HUD-счётчики `aciCurLuck`/`aciPrevLuck`,
  `aciCurDominance`/`aciPrevDominance`, `aciTextEndFlag`,
  `aciCurDvcResource`/`aciMaxDvcResource`, `aciCurJumpCount`/`aciMaxJumpCount`/
  `aciPrevJumpCount`, `aciCurJumpImpulse`/`aciMaxJumpImpulse`,
  `aci_SecondMatrixID`, `aciCurMechosID`; локальные счётчики `actint.cpp`
  (`aciCurLoad`/`aciMaxLoad`, `aciCurFrame`, `aciCurTime`,
  `aciCurWpnResource`/`aciMaxWpnResource`, `aci_curLocationID`) сделать `static`.
- [x] `LegacyUiState`: перенести состояние отрисовки ActInt (`aCellSize`,
  `iCellSize`, `aci_CellSize`, `aCellFrame`, `aciNumColSchemes`,
  `aciColSchemeLen`, `aciColorSchemes`, `aciCurColorScheme`, `actIntPal`,
  `aciKeyboardLocked`, `aciMouseFlagL`/`aciMouseFlagR`, `idOS`) в `UiState`;
  extern-объявления из `ui/*`, `actint/*`, `iscreen/*`, `units/*` удалены.
- [x] `LegacyUiState`: перенести диспетчер ActInt ML `aciML_D` в
  `UiState::ml_dispatcher`; extern из `mlstruct.h` и определение из
  `actintml.cpp` удалены.
- [ ] `LegacyUiState`/`LegacyInputState`: перенести оставшиеся UI-флаги
  из `actint`/`iscreen`/`ui`.
- [x] `LegacyDispatchers`: перенести `GameD`, `ModelD`, `ActD`, `EffD`,
  `InsectD`, `PalCD`, `CompasObj` в `src/legacy/legacy_dispatchers.cpp` за
  узкие аксессоры (`game_dispatcher()`, `model_dispatcher()`,
  `action_dispatcher()`, `effect_dispatcher()`, `insect_dispatcher()`,
  `pal_constructor()`, `compas_object()`).
- [x] Убрать старые определения/extern-объявления из `hobj.cpp`/`hobj.h`/
  `mechos.cpp`/`mechos.h`/`effect.h`; аксессоры используются как
  совместимый переходный слой.
- [x] Прогнать все shadow/replay/UI-тесты и снизить `extern`-бюджеты
  `actint`, `iscreen`, `ui`, `units`, `src-root`.

### CLEAN-24. Канонические определения

- [ ] Все оставшиеся legacy-глобалы имеют единственное определение в
  `src/legacy/legacy_state.cpp`.
- [ ] В `src/road.cpp`, `src/units/hobj.cpp`, `src/uvs/univang.cpp`,
  `src/network.cpp` не осталось россыпи глобальных определений.
- [ ] Заголовки с `extern`-простынями (`global.h`, `common.h`, `runtime.h`,
  `network.h`, `hobj.h`, `univang.h`, `mechos.h`) содержат только типы/
  фасады/константы.
- [ ] Обновить бюджеты guard'а и зафиксировать прогресс в плане.

**Gate этапа:** `network_object_store` не глобальный; ключевые кластеры
доступны через контексты/фасады; новые `extern`/глобалы невозможны;
`extern`-бюджеты заметно ниже baseline; тесты зелёные.

---

## 3. Границы и швы без переноса логики (CLEAN-30..33)

### CLEAN-30. Фасады effects/audio/ui/engine для `units`/`uvs`

- [ ] Создать заголовки в `src/legacy/`:
  - [ ] `effects_facade.h` (`gameplay_fx.h`) — звук, свет, деформация,
    частицы, сообщения о прогрессе;
  - [ ] `ui_facade.h` (`gameplay_ui.h`) — подсказки, строки, запросы
    экранов/меню/чата, `aci*`-действия;
  - [ ] `script_facade.h` — вызовы live-скриптов только через bridge;
  - [ ] `engine_facade.h`/`terrain_facade.h` — запросы к террейну/3D для
    симуляции без включения `3d`/`terra`/`particle` напрямую.
- [ ] Реализовать legacy-адаптеры в `src/legacy/` (тонкие обёртки над
  `EffD`, `MapD`, `SOUND_*`, `ActD`, `aci*`), добавить в `vangers_SRCS`.
- [ ] `src/units/effect.cpp` и `src/units/effect.h`: убрать прямые include
  `particle/*`, `sound/hsound.h`, `actint/item_api.h`, `network.h`,
  `terra/*`, `uvs/univang.h`, `dast/poly3d.h` (кроме нужных value-типов),
  перейти на фасады.
- [ ] `src/units/items.cpp`: заменить вызовы
  `aciSendEvent2actint`, `SOUND_TAKE_ITEM`, `MapD.CreateLight`,
  `EffD.CreateDeform`, `SOUND_AMPUTATOR_SHOT`, `aciOpenWorldLink`,
  `aciPrepareWorldsMenu` на методы фасадов; убрать `particle`/`sound`/
  `actint`/`scripted_world_object.h` include.
- [ ] `src/units/hobj.cpp`: убрать прямые `particle`/`sound`/`actint`
  include, перевести побочные эффекты на фасады.
- [ ] `src/units/mechos.cpp` (+ `mechos.h`): убрать `particle`/`sound`/
  `actint` include; `AdvancedView` — через render state/фасад.
- [ ] `src/units/moveland.cpp`, `src/units/sensor.cpp`,
  `src/units/track.cpp`: убрать прямые include чужих слоёв.
- [ ] `src/uvs/`: `univang.cpp`, `diagen.cpp`, `live_commands.cpp`,
  `live_orders.cpp`, `live_bridge.cpp` — убрать `actint/*` include через
  `UiFacade`/bridge.
- [ ] Обновлять `include_budgets` после каждого файла:
  `units->particle=39`, `units->sound=8`, `units->actint=9`,
  `uvs->actint=8` и т. д. идут вниз.

### CLEAN-31. Сетевой шов

- [ ] Убрать из `src/network.cpp` include `3d/3d_math.h`,
  `sound/hsound.h`, `terra/vmap.h`, `xgraph.h`: перенести побочные эффекты
  в presentation-адаптер/callbacks.
- [ ] Перенести `LiveGameModeBridge` и вызовы `uvsLive*` из
  `src/network.cpp` в адаптер; сетевой слой общается через
  `legacy/live_bridge_api.h`/callbacks.
- [ ] Перенести `src/network_object_world.cpp` в presentation-адаптер
  (`src/presentation/network_object_presenter.*` или
  `src/legacy/network_object_presenter.*`): на вход получает
  `const NetworkObjectStore&` и `ScriptedWorldSink&`; в сетевом слое не
  остаётся `#include "units/scripted_world_object.h"`.
- [ ] Убрать зависимость `network` от `units`, `uvs`, `actint`, `iscreen`,
  `ui`: бюджеты `network->units`, `network->script` → 0.
- [ ] Проверить `network_*_test` и `script_live_network_test`.

### CLEAN-32. UI-циклы `ui`/`actint`/`iscreen`

- [ ] Вынести общие типы/константы в нейтральные заголовки
  (`src/actint/actint_types.h`, при необходимости `src/ui/ui_types.h`) из
  `a_consts.h`, `acsconst.h`, `mlconsts.h`, `mlstruct.h`, нужной части
  `item_api.h`; нейтральные заголовки не включают `ui`/`iscreen`.
- [ ] Разорвать `actint -> ui` (2 файла):
  - [ ] `src/actint/actint.cpp`;
  - [ ] `src/actint/ascr_fnc.cpp`;
  - [ ] ввести `ActIntViewHooks`/callback-таблицу и регистрацию из `src/ui`
    при инициализации; `actint->ui` бюджет 18 → 0.
- [ ] Разорвать `iscreen -> actint` (5 файлов):
  - [ ] `src/iscreen/i_chat.cpp`;
  - [ ] `src/iscreen/iextern.cpp`;
  - [ ] `src/iscreen/iml.cpp`;
  - [ ] `src/iscreen/iscr_fnc.cpp`;
  - [ ] `src/iscreen/iscreen.cpp`;
  - [ ] перевести на нейтральные типы/колбэки; `iscreen->actint` 19 → 0.
- [ ] Убрать `iscreen -> ui` в `src/iscreen/iscr_fnc.cpp` (бюджет 3 → 0).
- [ ] Сокращать разрешённое направление `ui -> actint` (55) и
  `ui -> iscreen` (25) по файлам: `acs_*`, `actint_*_source.cpp`,
  `actint_*_draw.cpp`, `iscreen_draw.cpp`, `ml_source.cpp`,
  `native_*`, `ui_content_ir.cpp`, `ui_renderer.cpp`.
- [ ] После каждого шага прогонять `ui_screen_ownership`,
  `ui_legacy_budget`, `ui_no_duplicate_definitions`,
  `ui_content_manifest`, `script_ui_*` и `script_ui_acs_parity_test`.

### CLEAN-33. Низкоуровневые циклы `3d`/`terra`/`particle`/`dast`

- [ ] `src/3d/dynamics.cpp`: убрать include `actint/item_api.h`,
  `units/{uvsapi,hobj,items,moveland,sensor,track}.h`, `uvs/univang.h`,
  `iscreen/controls.h`, `terra/{render,vmap,world}.h` через value-типы/
  колбэки/фасады.
- [ ] `src/3d/optimize.cpp`: убрать `terra/{render,vmap,world}.h` (или
  оформить явно разрешённое engine-ребро через value-заголовок).
- [ ] `src/particle/light.cpp`: убрать `units/effect.h`, `units/hobj.h`;
  нужные типы/колбэки вынести в нейтральный заголовок.
- [ ] `src/terra/`: `land.cpp`, `perpslop.cpp`, `slopskip.cpp`,
  `siderend.cpp`, `vmap.cpp` — заменить include `3d/3d_math.h`/
  `3d/3dgraph.h` на разрешённый math/value-заголовок (бюджет `terra->3d`
  7 → 0 или явно разрешённый минимум).
- [ ] В guard'е зафиксировать: `3d`/`particle`/`terra` не включают
  `units`/`actint`/`iscreen`/`uvs`/`network`/`script`/`ui`.

**Gate этапа:** новые файлы не добавляют запрещённых рёбер; `units`/`uvs`
не включают напрямую UI/script/network/particle/sound (кроме фасадов);
`network` не включает `units`/`uvs`; обратные рёбра UI-циклов — 0;
allowlist уменьшен.

---

## 4. Закрепление (CLEAN-40..42)

### CLEAN-40. Удаление переходных мостов

- [ ] Для каждого символа/алиаса проверить `rg` число потребителей = 0.
- [ ] Удалить старые `extern`/совместимые include/алиасы из
  `src/legacy/compat.h`.
- [ ] Удалить соответствующие записи из `legacy_budget.toml`.
- [ ] Запретить `LegacyRuntime`/`legacy_state.h` в новых файлах вне явно
  разрешённых legacy-файлов и адаптеров (правило guard'а + review).
- [ ] Удалить пустые/временные заголовки, если они больше не нужны.

### CLEAN-41. Физические CMake-цели (по готовности)

- [ ] После очистки обратных рёбер вынести engine-каталоги в
  `vangers_legacy_engine` (`3d`, `terra`, `particle`, `sound`, `video`,
  `dast` — по фактическому графу).
- [ ] Вынести UI-слой в `vangers_legacy_ui` (`ui`, `actint`, `iscreen`) с
  направлением `ui -> actint -> iscreen`.
- [ ] Вынести bridge-слой в `vangers_legacy_bridge`.
- [ ] Обновить `src/CMakeLists.txt`: перенести файлы из `vangers_SRCS` в
  новые цели, не дублировать исходники.
- [ ] Добавить в guard проверку, что верхние цели не включают заголовки
  нижних целей вопреки матрице.
- [ ] Не форсировать разбиение раньше, чем границы очищены.

### CLEAN-42. Документация и дисциплина

- [ ] Обновить `docs/spec/architecture/` (план, этот чеклист, счётчики
  прогресса).
- [ ] Обновить `docs/spec/README.md` и, при необходимости,
  `AGENTS.md`/contributor notes: новые `extern`/глобалы/межкаталочные
  include запрещены; изменение allowlist — только с уменьшением.
- [ ] Убедиться, что `architecture_guard` обязателен в CI и его падение
  блокирует merge.
- [ ] Финальный прогон: `ctest` (включая guard), `mod_api_ci`,
  golden-тесты модов, shadow/replay/desync, save-тесты.

**Финальный gate:** allowlist пуст или содержит только явно запланированный
остаток с уменьшающимися бюджетами; новые нарушения невозможны; поведение,
протокол, сохранения и `mod-api` не изменились.

---

## Прогресс по этапам

| Этап | Пункты | Статус |
| --- | --- | --- |
| 0. Рамка и guard | CLEAN-00..02 | готово, кроме CI-проверки роста бюджета |
| 1. Чистые островки и script | CLEAN-10..12 | CLEAN-10 готово; script-мост не начат |
| 2. Глобалы | CLEAN-20..24 | в работе: `network_object_store`, сетевые флаги, `AppState`, `WorldState`, `RenderState`/RNG, UI/input-состояние, диспетчеры; остались рендер-флаги, сетевые глобалы и канонические определения |
| 3. Границы и швы | CLEAN-30..33 | не начат |
| 4. Закрепление | CLEAN-40..42 | не начат |
