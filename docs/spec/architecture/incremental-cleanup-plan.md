# План постепенной чистки C++ от глобалов и нарушений границ

Статус: **design plan / отдельный практический план**. Baseline бюджетов:
коммит `d0dd0d9f` (2026-12-19); отчёт guard'а:
`architecture_guard_test report`.

Этот документ — не замена [plan.md](plan.md) и не требование немедленно
переписать игру на новую архитектуру. Его задача уже и приземлённее: **убрать
лапшу из существующего C++-кода без полного рефакторинга** — остановить рост
глобальных переменных и межкаталожных include-связей, сделать нарушения
измеримыми, инкапсулировать существующее состояние за фасадами и постепенно
сделать границы явными. Поведение игры, wire-протокол, формат сохранений и
`mod-api` при этом не меняются.

Целевая архитектура из [plan.md](plan.md) и [classes.md](classes.md) остаётся
ориентиром на будущее; этот план даёт «санитарные» швы, на которые её можно
будет нанизывать позже, но не заставляет переносить код в `World`/`GameMode`
прямо сейчас.

---

## 1. Цель и границы работ

### 1.1. Цель

Сделать так, чтобы:

1. Новый код не мог добавить новый `extern`, новую глобальную переменную или
   запрещённый include.
2. Существующие глобалы были собраны в явные контексты/фасады, а не
   размазаны по `road.cpp`, `hobj.cpp`, `univang.cpp`, `network.cpp` и
   заголовкам.
3. Ключевые направления зависимостей были явными и проверялись CI:
   `core`/`script`/`settings` остаются чистыми; `units`/`uvs`/`ui`/`actint`/
   `iscreen`/`3d`/`terra`/`particle`/`network` постепенно перестают тянуть
   друг друга напрямую.
4. Каждое изменение было маленьким, механическим и проверяемым
   существующими тестами, без большого переписывания.

### 1.2. Что НЕ входит в этот план

- Полный перенос игровой логики в новый `game`-фреймворк из [plan.md](plan.md).
- Переписывание рендера, террейна, UI или рендер-пайплайна.
- Массовое переименование legacy-функций и структур.
- Изменение игровых правил, баланса, сети, формата сохранений и `mod-api`.
- Попытка разорвать все циклы сразу: сначала фиксируем baseline и границы,
  затем убираем нарушения по приоритету.
- Введение новых глобальных синглтонов «на время» (единственное временное
  исключение — один явный `LegacyRuntime` в `src/legacy/`, см. §4; его
  нельзя использовать новым модулям, и он не должен расти).

### 1.3. Критерий успеха

- В CI работает `architecture_guard`, который падает на новые `extern`/
  глобальные определения и запрещённые include-направления.
- Allowlist нарушений существует и **только уменьшается**.
- `vangers_core`, `vangers_script`, `vangers_settings` имеют ноль legacy-
  include и защищены guard'ом.
- `network_object_store` больше не глобальный объект; критичные глобалы
  (`NetworkON`, станции, состояние мира/игрока, состояние приложения,
  диспетчеры) доступны через контексты/фасады, а не через россыпь `extern`.
- `units`/`uvs` не включают напрямую `script/*`, `actint/*`, `iscreen/*`,
  `ui/*` (кроме разрешённых фасадов), а `network` не тянет `script`/`uvs`/
  `units` напрямую — по мере прохождения этапов.
- Все существующие проверки (`ctest`, `mod_api_ci`, golden-тесты модов,
  shadow/replay, save-тесты) зелёные на каждом этапе.

---

## 2. Фактическая картина в текущем коде

Ниже — результаты черновой инвентаризации, снятой с текущего дерева. Точные
канонические числа должен фиксировать guard-скрипт (см. §3): важно не
значение само по себе, а то, что оно становится измеримым бюджетом.

### 2.1. Что уже устроено хорошо

- **`vangers_core`** — отдельная статическая библиотека: её файлы включают
  только собственные заголовки, `core/*` и стандартную библиотеку. Нет
  `global.h`, `actint`, `units`, `uvs`, `network`, `script`, `3d` и т. п.
- **`vangers_script`** — отдельная статическая библиотека: она включает
  только свои файлы, `core/*` и внешние `lua`/`toml11`. Нет `uvs`, `units`,
  `actint`, `iscreen`, `ui`, `network`, `global.h`. Это уже готовый
  архитектурный островок, который нужно просто защитить guard'ом.
- **`vangers_settings`** — отдельная небольшая библиотека, изолированная от
  legacy-каталогов (только свои файлы + зависимости).
- **Script-bridge уже вынесен из `vangers_script`**: файлы
  `uvs/live_bridge.cpp`, `uvs/live_commands.cpp`, `uvs/live_*.cpp`,
  `units/live_intents.cpp`, `units/scripted_world_object.*` компилируются в
  основной executable `vangers`, а не в `vangers_script`. Это естественный
  адаптерный слой, который нужно оформить явнее и не пускать в него новую
  логику.
- **Есть готовый образец бюджетного guard'а**: `ui_content_guard_test`
  (`tests/ui_content_guard_test.cpp`, `scripts/ui/legacy_budget.toml`,
  тесты `ui_screen_ownership`, `ui_legacy_budget`,
  `ui_no_duplicate_definitions`) и `mod_api_ci.cmake` в CI. Тот же принцип
  («бюджет может только уменьшаться») можно применить ко всей связности.
- Большой набор shadow/replay/save/network/mod-тестов уже есть и должен
  использоваться как страховка при каждом механическом переносе.

### 2.2. Где сейчас больно

Основная масса legacy-кода собирается в один executable `vangers` без
внутренних границ: `units`, `uvs`, `ui`, `actint`, `iscreen`, `3d`, `terra`,
`particle`, `sound`, `network`, `road.cpp` компилируются вместе и видят
глобалы и заголовки друг друга.

Черновая оценка по текущему дереву (число строк `extern <type> ...;` по
каталогам, без `extern "C" {`):

| Каталог | `extern`-объявлений | Комментарий |
| --- | ---: | --- |
| `units` | 226 | `hobj.h/.cpp`, `mechos.h/.cpp`, `sensor.h/.cpp`, `effect.h` — диспетчеры, сенсоры, рендер-флаги, игровые массивы |
| `actint` | 176 | UI-диспетчеры, глобальные массивы/флаги, `NetworkON`, `CurrentWorld` |
| `iscreen` | 158 | экранные/шрифтовые/чатовые глобалы |
| `src` (корень) | 131 | `road.cpp`, `network.h`, `runtime.h`, `common.h`, `global.h` |
| `3d` | 125 | `3dgraph.h` — десятки состояний рендера/камеры/матриц |
| `uvs` | 83 | `univang.h/.cpp` — мир, игрок, таблицы, результаты |
| `terra` | 63 | карта/террейн |
| `ui` | 59 | UI-данные/флаги |
| `particle` | 25 | частицы/свет/деформация |
| `sound` | 8 | звук |
| `dast` | 7 | геометрия/полигоны |

Наиболее показательные символы и их разброс:

| Символ | Где определяется | Сколько мест упоминает | Проблема |
| --- | --- | ---: | --- |
| `CurrentWorld` | `road.cpp` | ~455 | объявлен во многих заголовках (`network.h`, `uvs/univang.h`, `units/hobj.h`, ...), используется почти везде |
| `NetworkON` | `network.cpp` | ~264 | знание о сети размазано по `uvs`, `units`, `actint`, `terra`, `sound` |
| `Gamer` | `uvs/univang.cpp` | ~206 | глобальный указатель на игрока в `units`/`uvs`/`ui` |
| `GlobalStationID` / `LocalStationID` | `units/hobj.cpp` | 46+ | сетевая идентичность определена в `units`, а не в сетевом слое |
| `network_object_store` | `network_object_store.cpp` | ~23 | глобальный объект хранилища репликации вместо внедряемого |
| `Quit`, `Dead`, `GameQuantReturnValue` | `road.cpp` | много | состояние приложения/цикла доступно из юнитов и рендера |
| `GameD`, `ActD`, `EffD`, `ModelD`, `InsectD`, `CompasObj` | `units/hobj.cpp`, `units/mechos.h` | много | глобальные диспетчеры действий/эффектов/моделей |
| `WorldPalData`, `palbuf*`, `RNDVAL`, `frame`, `DepthShow` | `road.cpp`/`common.h`/`3d` | много | рендер/палитра/ГПСЧ смешаны с игровым состоянием |

Межкаталочные `#include` (число включений заголовков других каталогов `src`,
без учёта собственных и `core`):

| Откуда | Всего | Куда (основные направления) |
| --- | ---: | --- |
| `units` | 217 | `src-root` 59, `3d` 40, `particle` 39, `terra` 24, `uvs` 12, `actint` 9, `dast` 8, `sound` 8, `iscreen` 2, `script` 1 |
| `ui` | 123 | `actint` 55, `src-root` 28, `iscreen` 25, `settings` 7, `script` 4, `sound` 2, `uvs` 1 |
| `uvs` | 78 | `units` 18, `src-root` 15, `3d` 8, `actint` 8, `script` 4, `terra` 1, `sound` 1 |
| `actint` | 62 | `ui` 18, `iscreen` 18, `src-root` 10, `uvs` 7, `settings` 3, `units` 3, `sound` 2 |
| `iscreen` | 59 | `src-root` 22, `actint` 19, `settings` 9, `sound` 4, `ui` 3, `terra` 1, `uvs` 1 |
| `3d` | 30 | `src-root` 11, `terra` 6, `units` 6, `sound` 2, `iscreen` 1, `dast` 1, `uvs` 1, `actint` 1 |
| `terra` | 18 | `src-root` 11, `3d` 7 |

Явные циклы/нарушения, которые видны сразу:

- `ui <-> actint` (`ui -> actint` 55, `actint -> ui` 18),
  `actint <-> iscreen` (`actint -> iscreen` 18, `iscreen -> actint` 19),
  `ui <-> iscreen` (`ui -> iscreen` 25, `iscreen -> ui` 3).
- `3d -> units` (6), `3d -> actint/iscreen/uvs` (по 1), `particle -> units` (2),
  `terra -> 3d` (7) — низкоуровневые слои знают о верхних или друг о друге.
- `network.cpp` включает `script/game_mode.h`, `script/live_session.h`,
  `uvs/live_bridge.h`, `terra/vmap.h`, `sound/hsound.h`, `3d/3d_math.h`,
  `xgraph.h`; `network_object_world.cpp` включает
  `units/scripted_world_object.h` и глобальный `network_object_store`.
- `units/scripted_world_object.cpp` тянет почти весь legacy (3d, actint,
  network, terra, particle, uvs, units).
- `units`/`uvs` напрямую включают заголовки UI/рендера/скриптов, хотя
  значительная часть этих включений нужна только ради побочных эффектов
  (звук, свет, деформация, сообщения/подсказки, отрисовка).

---

## 3. Правила границ и автоматический guard

### 3.1. Целевая матрица направлений

Сначала фиксируем желаемое направление, даже если текущие нарушения временно
разрешены allowlist'ом:

| Компонент | Может зависеть от | Не должен зависеть от |
| --- | --- | --- |
| `core` | std | всего остального `src`, особенно `global.h`, `legacy` |
| `script` | `script`, `core`, Lua/toml | `uvs`, `units`, `actint`, `iscreen`, `ui`, `3d`, `terra`, `particle`, `network`, `global.h` |
| `settings` | `settings`, std/SDL/toml | legacy-каталогов и `global.h` |
| `net`/`network` | свои файлы, `core`, transport/socket, `settings`; временно — адаптеры | `units`, `uvs`, `actint`, `iscreen`, `ui`, `3d`, `terra`, `particle`, `script` напрямую |
| `engine`-часть (`3d`, `terra`, `particle`, `sound`, `video`, `dast`) | свои файлы, std, `base`-типы | `units`, `uvs`, `actint`, `iscreen`, `ui`, `network`, `script`; обратные `3d <-> terra` допустимы только как явно разрешённые engine-связи или через общие value-заголовки |
| `legacy gameplay` (`units`, `uvs`) | `core`, `legacy`-фасады, значения/типы из разрешённых заголовков | напрямую `actint`, `iscreen`, `ui`, `3d`, `particle`, `terra`, `sound`, `network`, `script` (только через фасады/адаптеры) |
| `legacy presentation` (`ui`, `actint`, `iscreen`) | направление `ui -> actint -> iscreen`, `settings`, engine-фасады | обратные include `iscreen -> actint/ui`, `actint -> ui`; `units`/`uvs`/`network` напрямую |
| `app` (`road.cpp`, `src/app/*`) | всё через фасады/контексты; единственное место сборки legacy | новая игровая логика в `road.cpp` |

`base`-заголовки/значения (ID, математика, простые структуры) могут
выделяться в отдельные нейтральные заголовки, если тип нужен нескольким
слоям; переносить туда legacy-зависимости нельзя.

### 3.2. Правила для нового кода

1. **Никаких новых `extern`-переменных.** Новые функции/классы получают
   зависимости параметрами/конструктором. Временный фасад допустим только в
   `src/legacy/`, и он не должен добавлять новых имён в allowlist.
2. **Никаких новых глобальных определений переменных** вне `src/legacy/` и
   без записи в allowlist. `static`/анонимный namespace в `.cpp` допустимы;
   `constexpr`/`inline` константы в заголовках допустимы.
3. **Никаких новых запрещённых include-направлений** по матрице §3.1.
   Existing нарушения разрешены только через allowlist и только с
   уменьшающимся бюджетом.
4. **Новые файлы** в `core`, `script`, `settings` не включают `global.h`,
   `common.h` и legacy-заголовки. Новые файлы в `units`/`uvs`/`ui`/etc. не
   добавляют новые межкаталожные include без явного архитектурного решения.
5. **Один PR/коммит — один кластер или один механический шаг.** Не смешивать
   перенос глобалов с изменением правил/поведения/формата.
6. **Любой фасад/адаптер лежит в `src/legacy/`** (или в существующем
   `live_bridge`-слое) и явно помечен как временный; новый код не включает
   legacy-заголовки напрямую.

### 3.3. `architecture_guard`

Добавить `tests/architecture_guard_test.cpp` (по образцу
`tests/ui_content_guard_test.cpp`, используя уже подключённый `toml11` и
`std::filesystem`) и зарегистрировать ctest-цели `architecture_guard_*`.
Почему C++-тест, а не отдельный скрипт: он автоматически попадёт во все
платформенные `ctest`-прогоны, не потребует нового runtime-инструмента в CI и
сможет читать существующий формат budget-TOML.

Guard должен уметь:

1. Просканировать `src/**/*.{cpp,h,hpp}`.
2. Разрешать `#include` относительно `src`, `lib/xtool`, `lib/xgraph`,
   `lib/xsound`, каталога файла и определять каталог-цель.
3. Проверять запрещённые рёбра `from-component -> to-component` по матрице
   §3.1 и сравнивать с allowlist-бюджетами (число включений или конкретные
   пары «файл/заголовок»).
4. Считать `extern`-объявления (без `extern "C" {`) и глобальные определения
   переменных по эвристикам (верхнеуровневые объявления в `.cpp`/`.h`,
   исключая `static`, `constexpr`, `inline const`, функции/классы) и
   сравнивать с бюджетом по каталогам/файлам/именам.
5. Проверять, что `core`, `script`, `settings` не включают legacy-заголовки
   и `global.h` — для них бюджет должен быть **0** сразу.
6. Давать понятный отчёт: `файл:строка`, направление, символ, текущее
   значение бюджета и подсказку, что бюджет можно снизить.
7. Не позволять увеличивать бюджет в CI. Изменение allowlist — только
   отдельным осознанным коммитом с уменьшением или объяснением (для
   временных исключений — отдельный review). В идеале — режим
   `--update-budget` только для человека, но CI проверяет, что новые бюджеты
   не больше старых.

Файл allowlist: `scripts/architecture/legacy_budget.toml` (рядом с
`scripts/ui/legacy_budget.toml`), формат:

```toml
version = 1

[include_budgets]
"units->actint" = 9
"units->script" = 1
"ui->actint" = 55
# ...

[extern_budgets]
"units" = 226
"uvs" = 83
# ...

[global_budgets]
# при необходимости — по файлам/именам
```

При первом включении guard фиксирует текущие числа как бюджет; каждое
удаление нарушения снижает бюджет. Для новых файлов/каталогов бюджет по
умолчанию 0.

---

## 4. Как инкапсулировать глобалы без переписывания

### 4.1. Один временный `LegacyRuntime`

Вместо сотен разбросанных `extern` вводим **один** объект-контекст в
`src/legacy/` (имя рабочее: `LegacyRuntime` / `LegacyContexts`). Это не
новый архитектурный слой и не место для новой логики — только контейнер
существующего состояния на переходный период. Доступ к нему — через узкие
функции/ссылки (`legacy::world_state()`, `legacy::network_state()`,
`legacy::app_state()`, ...), а не через «весь runtime целиком» в новом коде.

Предлагаемые группы владения:

| Контекст | Что переносим | Примеры символов |
| --- | --- | --- |
| `LegacyAppState` | состояние цикла/приложения | `Quit`, `Dead`, `Pause`, `Redraw`, `IsMainMenu`, `GameQuantReturnValue`, `RTO_*`, `GAME_TIME_COEFF`, `GameOverTrigger`, `TimerMode` |
| `LegacyWorldState` | мир, игроки, циклы, таблицы | `CurrentWorld`, `WorldTable`, `ConTimer`, `Gamer`, `GamerResult`, `uvsCurrentCycle`, `uvsBunchNumber`, `BaseWorldCount`, `uvsMechosTable`, `uvsItemTable`, `MAX_ITEM_TYPE`, `MAX_MECHOS_TYPE`, `GMechos`, `GItem`, `GGamer`, `GGamerMechos`, `GTreasureItem`, `uvsKronActive`, `uvsCurrentWorldUnable`, `VangerLuck`, `aiCutLuck`, `aiCutDominance` |
| `LegacyNetworkState` | сетевые флаги/состояние сессии | `NetworkON`, `GlobalStationID`, `LocalStationID`, `LocalNetEnvironment`, `NetGlobalTime`, `NetRnd`, `my_player_body`, `my_player_data`, `players_list`, `events_in`, `events_out`, `main_socket`, `server_data`, `z_*`, `object_ID_offsets`, `stuff_ID_offsets` |
| `LegacyRenderState` | палитры, камера, флаги рендера | `WorldPalData`, `WorldPalNum`, `WorldPalCurrent`, `palbuf*`, `DepthShow`, `AdvancedView`, `ColorShow`, `XSIDE`/`YSIDE`/`XSIZE`/`YSIZE`, camera_* |
| `LegacyAudioState` / `LegacyInputState` / `LegacyUiState` | звук, ввод, UI-диспетчеры | `iScrOpt`, `acsScrD`, `aScrDisp`, `iChatON`, `iMouse*`, `aci*` флаги, `aScrDisp` |
| `LegacyDispatchers` | глобальные диспетчеры | `GameD`, `ActD`, `EffD`, `ModelD`, `InsectD`, `CompasObj`, `PalCD`, `Track`-глобалы |
| `LegacyRng` | детерминированный ГПСЧ | `RNDVAL`, `realRNDVAL` (поток должен остаться с тем же начальным состоянием/последовательностью, иначе сломаются replay/desync-тесты) |

`network_object_store` — отдельный случай: его не прячем в `LegacyNetworkState`,
а **выводим из глобального состояния** и передаём как зависимость
(`NetworkObjectStore&` / `NetworkSessionContext`). Это один из первых
безопасных шагов, потому что ссылок мало (~23) и есть отдельный
`network_object_store_test`.

### 4.2. Механический рецепт переноса символа/кластера

Для каждого кластера (например, «сетевые флаги»):

1. Добавить поле в соответствующий `Legacy*State` и контекстную функцию
   доступа; определение перенести из старого `.cpp` в
   `src/legacy/legacy_state.cpp`.
2. На первом шаге можно оставить в `legacy/compat.h` временный совместимый
   алиас/ссылку или inline-аксессор для несмигрированных мест, но **новые
   include не должны добавлять `extern`**. Для высокофан-аутных символов
   (`CurrentWorld`, `NetworkON`, `Gamer`) допустим временный
   `inline`-аксессор или ссылка с тем же именем в одном переходном
   заголовке; он удаляется сразу после миграции всех потребителей.
3. Заменить `extern`-объявления в заголовках на include фасада/аксессор;
   мигрировать потребителей пакетами по каталогам (например, сначала
   `units/sensor.cpp`, потом `units/mechos.cpp`, потом `uvs/*`).
4. Собрать проект на всех доступных платформах, прогнать ctest/shadow/replay/
   mod-api/save-тесты.
5. Удалить старый `extern`, совместимый алиас и запись из allowlist; бюджет
   уменьшить в том же коммите.

Правило: **не переносить символ, пока не готовы его потребители и тесты**.
Если символ используется сотни раз (как `CurrentWorld`), не делать
«большой взмах» — вводить контекст и мигрировать по одному каталогу, оставляя
совместимый мост, пока счётчик потребителей не станет нулевым.

### 4.3. Что переносить первым

Приоритет по соотношению «польза / риск / число ссылок»:

1. `network_object_store` → внедряемая зависимость (мало ссылок, есть тест,
   сразу удаляется глобальный синглтон).
2. `NetworkON` + `GlobalStationID`/`LocalStationID` + `NetGlobalTime`/
   `NetRnd`/`my_player_body`/`players_list` → `LegacyNetworkState`/фасад;
   убрать знание о сети из `units`/`uvs`/`actint`/`terra`/`sound` через
   `NetworkFacade`.
3. Состояние приложения (`Quit`, `Dead`, `GameQuantReturnValue`, `Pause`,
   `Redraw`, `IsMainMenu`, `RTO_*`) → `LegacyAppState`; `road.cpp` перестаёт
   быть складом глобальных определений.
4. `Global` мир/игрок (`CurrentWorld`, `Gamer`, `GamerResult`, `WorldTable`,
   `ConTimer`, таблицы типов) → `LegacyWorldState`; начать с менее
   связанных (`GamerResult`, таблицы/счётчики), затем `CurrentWorld`/`Gamer`
   пакетами по каталогам.
5. `RNDVAL` → `LegacyRng` (с сохранением точной последовательности и
   replay-тестами), палитры/камера → `LegacyRenderState`.
6. Диспетчеры (`ActD`, `ModelD`, `GameD`, `EffD`, `InsectD`, `CompasObj`) →
   `LegacyDispatchers`/фасады; после этого — швы для вызовов из `units`/
   `uvs` (см. этап 3).

---

## 5. Этапы работ

### Этап 0 — рамка, baseline и guard (`CLEAN-00..02`)

- [ ] **CLEAN-00. Зафиксировать план и матрицу границ.** Связать этот
  документ из [plan.md](plan.md) и `docs/spec/README.md`; зафиксировать, что
  он не меняет поведение/протокол/`mod-api`.
- [ ] **CLEAN-01. Реализовать `architecture_guard`.** Добавить
  `tests/architecture_guard_test.cpp` + `scripts/architecture/legacy_budget.toml`;
  зарегистрировать ctest-цели (по образцу `ui_content_guard_test`):
  `architecture_includes`, `architecture_externs`,
  `architecture_clean_targets` (и при необходимости общий
  `architecture_guard`). Добавить запуск в существующие CI-прогоны через
  `ctest`; проверить на Linux/macOS/Windows.
- [ ] **CLEAN-02. Зафиксировать baseline.** Сгенерировать отчёт guard'а по
  текущему дереву (include-пары, `extern`-бюджеты, глобальные определения,
  `global.h`), сохранить бюджеты в allowlist; зафиксировать в этом документе
  дату/коммит baseline. Для `core`, `script`, `settings` выставить бюджет 0
  (сейчас нарушений нет).

**Gate:** сборка и все существующие тесты зелёные; intentional новое
нарушение (в тестовой ветке) валит guard; allowlist не позволяет увеличить
бюджет.

### Этап 1 — защитить чистые островки и script-мост (`CLEAN-10..12`)

- [ ] **CLEAN-10. Защитить `core`/`script`/`settings`.** Guard запрещает им
  включать legacy-заголовки и `global.h`; добавить проверку в
  `architecture_clean_targets` (0 нарушений). Зафиксировать, что новые
  заголовки в этих библиотеках не тянут legacy-типы.
- [ ] **CLEAN-11. Оформить script-bridge как единственную дверь.** Явно
  определить адаптерный слой (`src/legacy/live_bridge_api.h` или
  существующий `uvs/live_bridge.h` как публичный контракт): `network.cpp`,
  `units/*`, `uvs/*`, `ui/*` не включают `script/live_session.h`,
  `script/game_mode.h`, `script/live_save.h` и т.п. напрямую — только
  функции-мосты. Убрать прямые script-include из `network.cpp` (строки
  `script/game_mode.h`, `script/live_session.h`) и другие места, кроме самих
  bridge-файлов.
- [ ] **CLEAN-12. Зафиксировать бюджет bridge-файлов.** Файлы
  `uvs/live_bridge.cpp`, `uvs/live_commands.cpp`, `uvs/live_*.cpp`,
  `units/live_intents.cpp`, `units/scripted_world_object.*` — единственные,
  кому разрешено соединять `script` и legacy; их собственные legacy-include
  тоже постепенно сокращать (начать с `scripted_world_object.cpp`, который
  сейчас тянет почти весь legacy).

**Gate:** `vangers_core`, `vangers_script`, `vangers_settings` — 0
legacy-include; вне bridge-файлов нет новых script/legacy смешений; guard
показывает уменьшение бюджета.

### Этап 2 — инкапсуляция глобалов (`CLEAN-20..24`)

- [ ] **CLEAN-20. Ввести `src/legacy/LegacyRuntime`.** Пустой каркас
  контекстов/аксессоров из §4.1, без переноса поведения; правило: новый код
  не использует `LegacyRuntime` напрямую, только узкие фасады.
- [ ] **CLEAN-21. `network_object_store` и сетевые глобалы.**
  - убрать `extern NetworkObjectStore network_object_store` из
    `network_object_store.h`; передавать `NetworkObjectStore&` в функции
    `network.cpp`/`network_object_world.cpp`/`network_protocol` (или
    сетевой сессии) через явный контекст;
  - перенести `NetworkON`, `GlobalStationID`, `LocalStationID`,
    `LocalNetEnvironment`, `NetGlobalTime`, `NetRnd`, `my_player_body`,
    `my_player_data`, `players_list`, `events_in/out`, `main_socket`,
    `server_data`, смещения ID и т.п. в `LegacyNetworkState`/`NetworkFacade`;
  - заменить прямые проверки `if (NetworkON)` в `uvs`, `units`, `actint`,
    `terra`, `sound` на вызовы фасада/контекста; бюджет `extern` для
    `network.h` и потребителей уменьшить.
- [ ] **CLEAN-22. Состояние приложения и мира.**
  - вынести `Quit`, `Dead`, `Pause`, `Redraw`, `IsMainMenu`,
    `GameQuantReturnValue`, `RTO_*`, `GAME_TIME_COEFF`, `GameOverTrigger`,
    `TimerMode` в `LegacyAppState`;
  - вынести `CurrentWorld`, `WorldTable`, `ConTimer`, `Gamer`, `GamerResult`,
    таблицы/счётчики/флаги мира и игрока в `LegacyWorldState`;
  - начать с символов с малым числом потребителей; для `CurrentWorld`/`Gamer`
    использовать переходный аксессор и мигрировать по каталогам; убрать
    дублирующие `extern`-объявления из `network.h`, `uvs/univang.h`,
    `units/hobj.h` и т. п.
- [ ] **CLEAN-23. Рендер/ГПСЧ/UI-состояние.**
  - `WorldPalData`, `palbuf*`, `DepthShow`, `AdvancedView`, `ColorShow`,
    камера/размеры экрана → `LegacyRenderState`;
  - `RNDVAL`/`realRNDVAL` → `LegacyRng` с сохранением точной
    детерминированной последовательности (проверить replay/desync и
    golden-тесты);
  - UI/input-флаги (`iScrOpt`, `acsScrD`, `aScrDisp`, `iChat*`, мышь/ввод)
    → `LegacyUiState`/`LegacyInputState`;
  - диспетчеры `GameD`, `ActD`, `EffD`, `ModelD`, `InsectD`, `CompasObj`,
    `PalCD` → `LegacyDispatchers`/аксессоры.
- [ ] **CLEAN-24. Навести порядок в определениях.** Все оставшиеся
  legacy-глобалы (если они ещё не перенесены) имеют одно каноническое
  определение в `src/legacy/legacy_state.cpp`; в `road.cpp`, `hobj.cpp`,
  `univang.cpp`, `network.cpp` больше нет россыпи глобальных определений;
  `extern`-заголовки заменены узкими фасадами. Обновить бюджет guard'а.

**Gate:** новые `extern`/глобальные определения невозможны; ключевые
кластеры доступны через контексты/фасады; `network_object_store` не
глобальный; все тесты/replay/save/mod-api зелёные; бюджеты `extern` заметно
снижены относительно baseline.

### Этап 3 — границы и швы без переноса логики (`CLEAN-30..33`)

Здесь не переносим правила боя/экономики/квестов в новый `game`-фреймворк, а
только отделяем побочные эффекты и чужие слои через фасады. Реализация
фасадов остаётся legacy и вызывает существующие функции (`EffD`, `MapD`,
`SOUND_*`, `ActD`, UI-функции и т. д.), но **вызывающий код перестаёт
включать чужие заголовки и знать о глобалах**.

- [ ] **CLEAN-30. Фасады effects/audio/ui для `units`/`uvs`.**
  Определить узкие заголовки в `src/legacy/` (или в существующем
  `units/uvsapi.h` как публичном контракте):
  - `EffectsFacade`: звук/свет/деформация/частицы/сообщения о прогрессе;
  - `UiFacade`: подсказки, строки, запросы экранов/меню/чата;
  - `ScriptFacade`: вызовы live-скриптов (через bridge, см. CLEAN-11);
  - `EngineFacade`/`TerrainFacade`/`PhysicsQuery`: запросы к террейну/3D,
    нужные симуляции, без включения `3d/terra/particle` напрямую.
  Заменить прямые вызовы/включения в `units`/`uvs` по одному файлу
  (начать с `units/effect.cpp`, `units/hobj.cpp`, `units/items.cpp`,
  `units/mechos.cpp`, `uvs/univang.cpp`). Каждый шаг — отдельный коммит с
  тестами; бюджеты `units->actint/particle/sound/script` и `uvs->actint/
  script` уменьшаются.
- [ ] **CLEAN-31. Сетевой шов.** `network.*` перестаёт включать `script/*`
  и `uvs/live_bridge.h` напрямую (через зарегистрированные callbacks/
  `LiveBridge` API); `NetworkON`/станции/время не читаются из `units`/`uvs`
  напрямую — только через `NetworkFacade`; `network_object_world` вынести в
  presentation-адаптер (он рисует `ScriptedWorldObject`, а не является
  сетевой логикой) и убрать из `net` зависимость на `units`.
  В перспективе `network.cpp` не должен включать `units`, `uvs`, `actint`,
  `iscreen`, `ui`, `3d`, `terra`; разрешённые исключения — только через
  адаптеры.
- [ ] **CLEAN-32. UI-циклы `ui`/`actint`/`iscreen`.** Вынести общие типы/
  константы/интерфейсы в нейтральные заголовки (`ui/ui_types.h` или
  подобный), установить направление `ui -> actint -> iscreen`, убрать
  обратные включения (`actint -> ui`, `iscreen -> actint/ui`) через
  forward declarations и callback-регистрацию. Это более рискованный и
  объёмный шаг: делать после CLEAN-30/31, маленькими PR с бюджетом по
  заголовкам (`ui -> actint` и т. д. уменьшается, обратные рёбра идут к 0).
- [ ] **CLEAN-33. Низкоуровневые циклы `3d`/`terra`/`particle`/`dast`.**
  Убрать `3d -> units/actint/iscreen/uvs`, `particle -> units`, лишние
  `3d <-> terra`: общие типы вынести в value-заголовки, запросы к игре
  заменить колбэками/фасадами. Цель — engine-каталоги не знают о gameplay/UI.

**Gate:** новые файлы не добавляют запрещённых рёбер; `units`/`uvs` не
включают напрямую UI/script/network/particle/sound (кроме разрешённых
фасадов); `network` не включает `units`/`uvs` напрямую; обратные рёбра
UI-цикла отсутствуют или существенно сокращены; allowlist уменьшен.

### Этап 4 — закрепление (`CLEAN-40..42`)

- [ ] **CLEAN-40. Удалить переходные мосты.** Когда счётчик потребителей
  старого `extern`/аксессора/совместимого include равен нулю — удалить
  совместимый слой, старый заголовок/объявление и соответствующую запись
  allowlist. Запретить `LegacyRuntime` в новых файлах (кроме явно
  разрешённых legacy-файлов/адаптеров).
- [ ] **CLEAN-41. Физические цели (по готовности).** После того как
  каталог/слой не имеет обратных запрещённых рёбер и глобальных зависимостей,
  вынести его в отдельную CMake-цель (`vangers_legacy_engine`,
  `vangers_legacy_ui`, `vangers_legacy_bridge` и т. п.) и запретить
  include её заголовков из «верхних» целей. Не форсировать разбиение
  раньше, чем границы очищены: цель — границы, а не косметические библиотеки.
- [ ] **CLEAN-42. Документация и дисциплина.** Обновить
  `docs/spec/architecture/`, `docs/spec/README.md` и, при необходимости,
  `AGENTS.md`/contributor notes: новые `extern`/глобалы/межкаталожные include
  запрещены; изменения allowlist — только с уменьшением; архитектурный
  guard обязателен в CI.

**Gate:** allowlist пуст или содержит только явно запланированный остаток с
уменьшающимися бюджетами; `ctest` (включая guard), `mod_api_ci`,
golden-тесты, replay/desync и save-совместимость зелёные; новые нарушения
невозможны.

---

## 6. Порядок первых практических шагов

Если начинать завтра, я бы взял такой порядок небольших изменений:

1. **Guard + baseline.** Добавить `architecture_guard_test` и
   `scripts/architecture/legacy_budget.toml`; зафиксировать `core`/`script`/
   `settings` как чистые (бюджет 0). Это сразу останавливает рост лапши.
2. **`network_object_store` без глобала.** Заменить `extern NetworkObjectStore
   network_object_store` на зависимость/контекст в `network.cpp`,
   `network_object_store.cpp`, `network_object_world.cpp`; проверить
   `network_object_store_test`, `network_protocol_test`,
   `network_game_mode_runtime_test`.
3. **Script-шов.** Убрать прямые `#include "script/..."` из `network.cpp` и
   других не-bridge файлов; оставить только `uvs/live_bridge.h`/facade.
4. **`LegacyNetworkState`.** Перенести `NetworkON`, `GlobalStationID`,
   `LocalStationID`, `NetGlobalTime`, `NetRnd`, `my_player_body`,
   `players_list`, `events_in/out`; заменить потребителей в `units`/`uvs`/
   `actint`/`terra`/`sound` на узкий фасад.
5. **`LegacyAppState`.** Вынести `Quit`, `Dead`, `GameQuantReturnValue`,
   `Pause`, `Redraw`, `IsMainMenu`, `RTO_*` из `road.cpp` в контекст;
   `road.cpp` оставить как wiring/entry point, новые глобалы туда не
   добавлять.
6. **Первый вертикальный срез очистки `units`/`uvs`:** начать с
   `units/effect.cpp` → `EffectsFacade`, затем `units/items.cpp`/
   `units/hobj.cpp` — убрать прямые include `particle`/`sound`/`actint`/
   `script` по одному файлу, уменьшая бюджет.

Каждый пункт — отдельный коммит/PR с зелёными тестами; при любом
расхождении в replay/desync/golden тестах шаг откатывается или дробится
мельче.

---

## 7. Примеры: текущий код → как будет перенесён

Примеры ниже намеренно расположены **в обратном порядке** относительно
этапов/приоритетов из §5–6: от более рискованных и поздних шагов к первым
безопасным изменениям. Так видно, что даже в конце цепочки изменения остаются
механическими и не требуют полного переписывания.

### 7.1. UI-циклы `ui ↔ actint ↔ iscreen` (CLEAN-32, поздний шаг)

**Сейчас.** `ui` включает `actint`:

```cpp
// src/ui/actint_bitmap_source.cpp
#include "actint/actint.h"
// src/ui/actint_button_source.cpp
#include "actint/actint.h"
#include "actint/layout.h"
```

Но `actint` тоже включает `ui`:

```cpp
// src/actint/actint.cpp
#include "../ui/actint_menu_draw.h"
#include "../ui/actint_panel_draw.h"
#include "../ui/actint_widget_draw.h"

// src/actint/ascr_fnc.cpp
#include "../ui/acs_source_screens.h"
#include "../ui/actint_bitmap_source.h"
#include "../ui/actint_button_source.h"
// ... ещё десяток ui-заголовков
```

И `iscreen` включает `actint`:

```cpp
// src/iscreen/iscreen.cpp
#include "../actint/a_consts.h"
#include "../actint/aci_scr.h"
#include "../actint/actint.h"
#include "../actint/item_api.h"
#include "../actint/mlstruct.h"

// src/iscreen/iscr_fnc.cpp
#include "../actint/a_consts.h"
#include "../actint/actint.h"
#include "../actint/item_api.h"
```

Получаются циклы `ui -> actint -> ui` и `actint -> iscreen -> actint`.

**Станет.** Целевое направление — `ui -> actint -> iscreen`, общие типы и
константы выносятся в нейтральные заголовки:

1. Общие константы/структуры (`a_consts.h`, `acsconst.h`, `mlconsts.h`,
   `mlstruct.h`, часть `item_api.h`) переезжают в `src/ui/ui_types.h` или
   `src/actint/actint_types.h`, который не включает ни `ui`, ни `iscreen`.
2. `actint` перестаёт включать `ui/*_draw.h` и `ui/*_source.h`: UI
   регистрирует callback-таблицу/фабрики при инициализации, а `actint`
   вызывает только нейтральный контракт:

```cpp
// было в actint/actint.cpp
#include "../ui/actint_menu_draw.h"
#include "../ui/actint_panel_draw.h"
// ... прямые вызовы UI-функций

// станет
struct ActIntViewHooks {
    void (*draw_menu)(/* ... */);
    void (*draw_panel)(/* ... */);
};

void RegisterActIntViewHooks(const ActIntViewHooks &hooks);
```

`ui` при инициализации регистрирует свои реализации, как и раньше
вызывающие свои функции; `actint` знает только `ActIntViewHooks`.
3. `iscreen` перестаёт включать `actint`: общие типы переезжают в
   `actint_types.h`/`iscreen_types.h`, а специфичные вызовы заменяются
   небольшими функциями/колбэками, которые регистрирует `actint`.
4. Бюджет guard'а: `actint->ui`, `iscreen->actint` и `iscreen->ui` идут к 0;
   `ui->actint` остаётся разрешённым направлением и тоже постепенно
   сокращается за счёт `ui_types.h`.

Это самый рискованный шаг, поэтому он идёт после CLEAN-30/31 и дробится на
маленькие PR по заголовкам/файлам.

### 7.2. `road.cpp`: состояние приложения и RTO-глобалы (CLEAN-22)

**Сейчас.** `src/road.cpp` — одновременно точка входа, игровой цикл и склад
глобальных переменных:

```cpp
int Quit = 1;
int Dead;
int GameQuantReturnValue = 0;
int XSIDE = 200;
int YSIDE = 170;
int XSIZE = 2 * XSIDE + 1;
int YSIZE = 2 * YSIDE + 1;
int DepthShow;
int PalIterLock = 0;
unsigned RNDVAL = 83;
unsigned realRNDVAL = 83;
int Geo = 0;
int Redraw = 1;
int Pause = 0;
int FirstDraw = 1;
```

`src/runtime.h`:

```cpp
EXTERN int RTO_GAME_QUANT_TIMER;
EXTERN double GAME_TIME_COEFF;
// ...
extern int IsMainMenu;

struct BaseRTO: XRuntimeObject {
    int flags;
    int NextID;
    void SetNext(int id) {
        NextID = id;
        IsMainMenu = id == RTO_MAIN_MENU_ID;
    }
    // ...
};

struct GameQuantRTO: BaseRTO {
    // ...
    int Quant(void) override;
};

EXTERN GameQuantRTO *gqObj;
```

`src/road.cpp` создаёт/пересоздаёт RTO и хранит глобальный `gqObj`:

```cpp
GameQuantRTO *gqObj = new GameQuantRTO(RTO_GAME_QUANT_TIMER);
// ...
int GameQuantRTO::Quant(void) {
    // ...
    ret = GameQuantReturnValue;
    GameQuantReturnValue = 0;
    return ret;
}
```

**Станет.** Состояние приложения выносится в `LegacyAppState`, доступное
через узкий контекст:

```cpp
// src/legacy/legacy_state.h
namespace vangers::legacy {

struct AppState {
    bool quit = true;
    bool dead = false;
    bool pause = false;
    bool redraw = true;
    bool is_main_menu = false;
    int pending_transition = 0; // бывший GameQuantReturnValue
    unsigned rnd_state = 83;    // бывший RNDVAL
    double game_time_coeff = 1.0;
    // ...
};

AppState &app_state();

}
```

```cpp
// road.cpp — становилось бы
int roadMain() {
    auto &app = legacy::app_state();
    while (app.quit) {
        // ...
        if (app.pending_transition != 0) {
            const int next = app.pending_transition;
            app.pending_transition = 0;
            // переход состояния
        }
    }
    return 0;
}
```

`BaseRTO::SetNext`/`GameQuantRTO` временно остаются обёрткой, но вместо
глобального `IsMainMenu` и `GameQuantReturnValue` работают с
`legacy::app_state()`. `road.cpp` постепенно превращается в тонкую точку
входа + wiring: никаких новых глобальных определений в нём не появляется, а
существующие уезжают в `src/legacy/legacy_state.cpp`. `runtime.h` со
временем перестаёт быть «складом extern’ов»: константы таймеров могут
остаться, а состояние — уйти в контекст.

### 7.3. Побочные эффекты в `units`: `EffD`, `MapD`, `SOUND_*`, `actint` (CLEAN-30)

**Сейчас.** `src/units/items.cpp` содержит прямые вызовы рендера, звука и UI:

```cpp
// units/items.cpp
aciSendEvent2actint(ACI_PUT_ITEM, &(p->ActIntBuffer));
SOUND_TAKE_ITEM(getDistX(ActD.Active->R_curr.x, p->R_curr.x));
MapD.CreateLight(R_curr.x, R_curr.y, 512, radius * 2, 63, LIGHT_TYPE::STATIC);
EffD.CreateDeform(R_curr, DEFORM_ALL, PASSING_WAVE_PROCESS);
SOUND_AMPUTATOR_SHOT(getDistX(ActD.Active->R_curr.x, Owner->R_curr.x));
aciOpenWorldLink(WORLD_HMOK, WORLD_HMOK);
aciPrepareWorldsMenu();
```

`src/units/effect.cpp` включает:

```cpp
#include "../global.h"
#include "../3d/3d_math.h"
#include "../3d/3dgraph.h"
#include "../3d/3dobject.h"
#include "../actint/item_api.h"
#include "../network.h"
#include "../terra/render.h"
#include "../terra/vmap.h"
#include "../terra/world.h"
#include "../particle/df.h"
#include "../particle/light.h"
#include "../particle/particle.h"
#include "../particle/partmap.h"
#include "../uvs/univang.h"
#include "../dast/poly3d.h"
#include "../sound/hsound.h"
```

То есть игровой юнит знает о террейне, частицах, звуке, UI и сети.

**Станет.** Вводятся узкие фасады в `src/legacy/`:

```cpp
// src/legacy/gameplay_fx.h
namespace vangers::legacy {

struct GameplayFx {
    virtual ~GameplayFx() = default;

    virtual void CreateLight(int x, int y, int z, int radius,
                             int intensity, LightKind kind) = 0;
    virtual void CreateDeform(const Vec3i &pos, DeformKind kind, int id) = 0;
    virtual void CreateParticle(const Vec3i &from, const Vec3i &to,
                                int show_type) = 0;

    virtual void PlayTakeItem(int distance) = 0;
    virtual void PlayWeaponShot(int weapon_id, int distance) = 0;
    virtual void PlayExplosion(int kind, int distance) = 0;
    // ...
};

GameplayFx &gameplay_fx();
}
```

```cpp
// src/legacy/gameplay_ui.h
namespace vangers::legacy {

struct GameplayUi {
    virtual ~GameplayUi() = default;
    virtual void SendItemAction(int action, const ActIntBuffer &buffer) = 0;
    virtual void OpenWorldLink(int from_world, int to_world) = 0;
    virtual void PrepareWorldsMenu() = 0;
};

GameplayUi &gameplay_ui();
}
```

Legacy-реализация просто вызывает существующие глобалы — поведение не
меняется:

```cpp
// src/legacy/legacy_fx_adapter.h
class LegacyFxAdapter final : public GameplayFx {
public:
    void CreateDeform(const Vec3i &pos, DeformKind kind, int id) override {
        EffD.CreateDeform(pos, kind, id); // старый код как был
    }
    void PlayTakeItem(int distance) override {
        SOUND_TAKE_ITEM(distance);
    }
    // ...
};
```

`units` переходят на вызовы через фасад по одному файлу:

```cpp
// units/items.cpp — было
SOUND_TAKE_ITEM(getDistX(ActD.Active->R_curr.x, p->R_curr.x));
MapD.CreateLight(R_curr.x, R_curr.y, 512, radius * 2, 63, LIGHT_TYPE::STATIC);
EffD.CreateDeform(R_curr, DEFORM_ALL, PASSING_WAVE_PROCESS);

// стало
legacy::gameplay_fx().PlayTakeItem(
    getDistX(ActD.Active->R_curr.x, p->R_curr.x));
legacy::gameplay_fx().CreateLight(
    R_curr.x, R_curr.y, 512, radius * 2, 63, LightKind::Static);
legacy::gameplay_fx().CreateDeform(
    R_curr, DeformKind::All, PASSING_WAVE_PROCESS);
```

`units/items.cpp` и `units/effect.cpp` перестают включать `particle/*`,
`sound/hsound.h`, `actint/*`, `network.h` напрямую — только фасады и свои
типы. `units/effect.cpp` со временем будет включать `legacy/gameplay_fx.h`,
`units/*` и `core/*`, а `EffectDispatcher`/`MapD` останутся внутри
legacy-адаптера. Бюджеты `units->particle`, `units->sound`, `units->actint`,
`units->script` уменьшаются по мере замены файлов.

### 7.4. `network.cpp` и script/render-граница (CLEAN-11, CLEAN-31)

**Сейчас.** `src/network.cpp` включает и скрипты, и legacy-мост, и
рендер/террейн:

```cpp
#include "3d/3d_math.h"
#include "sound/hsound.h"

#include "network_object_store.h"
#include "network_game_mode_runtime.h"
#include "script/game_mode.h"
#include "terra/vmap.h"
#include "xgraph.h"

#ifdef VANGERS_SCRIPTING
#   include "script/live_session.h"
#   include "uvs/live_bridge.h"
#endif
```

И содержит классы/вызовы, которые не должны жить в сетевом слое:

```cpp
class LiveGameModeBridge final: public vangers::script::LiveModeSink {
    // ...
    uvsLiveShowWorldMessage(text.c_str());
    // ...
};

if (auto *session = uvsLiveScriptingSession()) {
    // ...
}
```

А `src/network_object_world.cpp` включает:

```cpp
#include "network.h"
#include "network_object_store.h"
#include "units/scripted_world_object.h"
```

и вызывает `ScriptedWorldSpawn(...)`/`ScriptedWorldDespawn(...)`, то есть
сеть сама создаёт и обновляет отрисовываемые объекты.

**Станет.**

1. `vangers_script` остаётся чистым — его guard фиксирует 0 legacy-include.
2. Единственная дверь из legacy в script — явный adapter API:

```cpp
// src/legacy/live_bridge_api.h
namespace vangers::legacy {

struct LiveBridgeHooks {
    bool (*session_active)();
    const content::GameModeDefinition *(*find_mode)(std::string_view name);
    void (*show_world_message)(const char *text);
    // ...
};

const LiveBridgeHooks &live_bridge_hooks();
}
```

3. `network.cpp` больше не знает типов `vangers::script::*`; он вызывает
   только `live_bridge_hooks()`/callbacks:

```cpp
// network.cpp — станет
if (auto *mode = legacy::live_bridge_hooks().find_mode(name)) {
    // работа с определением режима через нейтральный DTO/фасад
}
```

`LiveGameModeBridge` переносится в `app/legacy_bridge`/presentation-адаптер
и реализует callback-интерфейс; `network.cpp` перестаёт зависеть от
`script/live_session.h`, `script/game_mode.h`, `uvs/live_bridge.h`.

4. `network_object_world.cpp` переносится в presentation-адаптер (например,
   `presentation/network_object_presenter.*`): он получает
   `const NetworkObjectStore&` и `ScriptedWorldSink&`, а не глобальный
   store; `net` больше не знает про `units/scripted_world_object.h` и
   рендер.

Бюджеты guard'а: `network->script`, `network->units` уходят в 0;
`units/uvs -> script` остаётся только у bridge-файлов.

### 7.5. `CurrentWorld`, `Gamer`, `WorldTable`, `GamerResult` (CLEAN-22)

**Сейчас.** Определения лежат в `road.cpp` и `uvs/univang.cpp`, а объявления
`extern` — в разных заголовках:

```cpp
// road.cpp
int CurrentWorld = 0;

// uvs/univang.h
extern int CurrentWorld;
extern uvsWorld *WorldTable[WORLD_MAX];
extern uvsContimer ConTimer;

// units/hobj.h
extern int CurrentWorld;

// units/hobj.cpp
extern uvsVanger *Gamer;
extern int GameQuantReturnValue;

// uvs/univang.cpp
uvsVanger *Gamer;
uvsGamerResult GamerResult;
```

Использование в юнитах:

```cpp
// units/mechos.cpp
switch (CurrentWorld) {
case WORLD_FOSTRAL:
    FlyTaskFirstY = 14700;
    break;
// ...
}

if (CurrentWorld != WORLD_KHOX)
    AddOxigenResource();

if (CurrentWorld == WORLD_THREALL) {
    if (threall_lava_damage_tick())
        BulletCollision(Energy / 20, NULL);
}
```

Проблема: `units/mechos.cpp` не может работать без глобального мира/игрока,
а любое изменение хранения мира задевает сотни мест.

**Станет.** Один контекст мира и узкие аксессоры:

```cpp
// src/legacy/legacy_state.h
namespace vangers::legacy {

struct WorldState {
    int current_world = 0;
    uvsWorld *worlds[WORLD_MAX]{};
    uvsContimer timer{};
    uvsVanger *local_player = nullptr;
    uvsGamerResult result{};
    uvsMechosType **mech_types = nullptr;
    uvsItemType **item_types = nullptr;
    int max_item_types = 0;
    int max_mech_types = 0;
    // ...
};

WorldState &world_state();

}
```

```cpp
// transitional accessors для самых частых имён
namespace vangers::legacy {
int CurrentWorld();
uvsVanger *LocalPlayer();
}
```

Новый код (и постепенно старый) пишет так:

```cpp
// units/mechos.cpp — целевой вид
const int world = legacy::CurrentWorld();
if (world != WORLD_KHOX)
    AddOxigenResource();
```

Для высокофан-аутных `CurrentWorld` (~455 упоминаний) и `Gamer` (~206)
порядок такой:

1. Завести `WorldState` и перенести туда определения из
   `road.cpp`/`univang.cpp`.
2. Добавить переходный аксессор/ссылку с совместимым именем в
   `legacy/compat.h`.
3. Мигрировать потребителей по одному каталогу (`units`, `uvs`, `actint`,
   `terra`, `sound`, `ui`), проверяя сборку и replay/shadow-тесты.
4. Когда счётчик потребителей становится нулевым, удалить старый `extern` и
   временный алиас.
5. Убрать дублирующие `extern int CurrentWorld;` из `network.h`,
   `uvs/univang.h`, `units/hobj.h`, `actint/actint.cpp`, `terra/vmap.cpp`,
   `sound/sound.cpp`.

`WorldState` — временный контейнер существующего состояния, а не новая
игровая логика. Если позже начнётся миграция по [plan.md](plan.md), эти поля
станут входом для `World`/`GameState`, но сейчас задача — убрать россыпь
`extern`.

### 7.6. `NetworkON`, `GlobalStationID`, `LocalStationID` (CLEAN-21)

**Сейчас.** Определения и использования размазаны по слоям:

```cpp
// network.cpp
int NetworkON = 0;
NetRndType NetRnd;

// units/hobj.cpp
extern int NetworkON;
extern NetRndType NetRnd;
int LocalStationID;
int GlobalStationID;

if (NetworkON) {
    LocalNetEnvironment = LocalStationID | (CurrentWorld << 22);
}
if (NetworkON)
    NetworkWorldOpen();

// uvs/univang.cpp
extern int NetworkON;
// terra/vmap.cpp
extern int NetworkON;
if (NetworkON)
    KeepON = 0;
// actint/actint.cpp
extern int NetworkON;
```

Здесь `units`, `uvs`, `terra`, `sound`, `actint` знают о сетевом состоянии и
читают/пишут его напрямую.

**Станет.**

1. Вводится один контекст:

```cpp
// src/legacy/legacy_state.h
namespace vangers::legacy {

struct NetworkState {
    bool on = false;
    int global_station = 0;
    int local_station = 0;
    int local_net_environment = 0;
    unsigned int global_time = 0;
    NetRndType rnd{};
    // ... остальные сетевые поля
};

NetworkState &network_state();

}
```

```cpp
// src/legacy/legacy_state.cpp — единственное определение
namespace vangers::legacy {
NetworkState &network_state() {
    static NetworkState state;
    return state;
}
}
```

2. В transitional-период для старых мест допускается узкий фасад:

```cpp
// src/legacy/network_facade.h
namespace vangers::legacy {
bool NetworkActive();
int LocalStation();
void MarkNetworkActive(bool on);
}
```

3. Потребители переписываются без изменения смысла:

```cpp
// units/hobj.cpp — было
extern int NetworkON;
if (NetworkON) { ... }
NetworkON = 1;
LocalStationID = GlobalStationID << 26;

// стало
if (legacy::NetworkActive()) { ... }
legacy::MarkNetworkActive(true);
legacy::SetLocalStation(legacy::network_state().global_station << 26);
```

Для `NetworkON` (~264 упоминания) не делается большой одномоментный PR:
сначала появляется `NetworkState`/фасад и совместимый переходный алиас, затем
мигрируют пакетами по каталогам (`units/sensor.cpp` → `units/mechos.cpp` →
`uvs/*` → `terra/*` → `sound/*` → `actint/*`), после чего старый `extern` и
алиас удаляются. Бюджет `extern` в `actint`, `units`, `uvs`, `terra`, `sound`
уменьшается в каждом коммите.

### 7.7. Глобальный `network_object_store` (CLEAN-21, самый первый шаг)

**Сейчас.** `src/network_object_store.h`:

```cpp
namespace vangers::network {

class NetworkObjectStore {
    // ...
};

extern NetworkObjectStore network_object_store;

}
```

`src/network_object_store.cpp`:

```cpp
NetworkObjectStore network_object_store;
```

`src/network.cpp`:

```cpp
const vangers::network::NetworkObjectRecord *record =
    vangers::network::network_object_store.Find(request.id.ToU64());
// ...
vangers::network::network_object_store.ApplyParsedRecord(record);
vangers::network::network_object_store.ApplyRemoved(...);
```

`src/network_object_world.cpp`:

```cpp
#include "network.h"
#include "network_object_store.h"
#include "units/scripted_world_object.h"

const std::vector<NetworkObjectRecord> snapshot =
    network_object_store.Snapshot(static_cast<std::uint16_t>(world));
```

Проблема: глобальный синглтон нельзя подменить в тесте/сессии, а
`network_object_world.cpp` смешивает сеть и отрисовку.

**Станет.** Убираем `extern` и передаём store явно:

```cpp
// network_object_store.h — без extern
class NetworkObjectStore {
    // ...
};
```

```cpp
// network_session_context.h
namespace vangers::network {

struct NetworkSessionContext {
    NetworkObjectStore store;
    // ... остальные части состояния сессии
};

}
```

```cpp
// network.cpp / network_protocol.cpp — функции получают store
bool ApplyRecord(NetworkObjectStore &store, ...);
const NetworkObjectRecord *FindObject(const NetworkObjectStore &store,
                                      std::uint64_t id);
```

```cpp
// network_object_world.cpp → presentation-адаптер
void NetworkObjectWorldQuant(int world,
                             const vangers::network::NetworkObjectStore &store,
                             uvs::ScriptedWorldSink &sink) {
    const auto snapshot = store.Snapshot(static_cast<std::uint16_t>(world));
    // ...
    sink.Spawn(request);
}
```

Владелец `NetworkObjectStore` — `NetworkSessionContext`/сетевой контекст,
который создаётся в `road.cpp`/app и передаётся в сетевые функции. Ссылки
(~23) заменяются механически; `network_object_store_test` и
`network_protocol_test` проверяют, что поведение не изменилось. Запись
`"network_object_store"` исчезает из `extern`-бюджета guard'а.

---

## 8. Метрики прогресса

Guard должен печатать и/или принимать в бюджете:

1. **Include-рёбра:** количество межкаталожных включений по парам
   `from -> to`; цель — ноль для запрещённых направлений и уменьшение
   каждого allowlist-бюджета.
2. **`extern`-объявления:** количество по каталогам/файлам (и по уникальным
   именам, если guard умеет); цель — ноль новых и снижение существующих.
3. **Глобальные определения:** количество определений вне `src/legacy/`;
   цель — ноль.
4. **Чистые цели:** `core`, `script`, `settings` — ноль legacy-include
   (жёсткое требование).
5. **Зависимость от `global.h`:** число файлов/целей, включающих `global.h`;
   цель — не увеличивать, затем снижать до нуля для новых модулей.
6. **Размер `LegacyRuntime`:** не должен расти неконтролируемо; новые поля
   добавляются только при переносе существующего символа, с уменьшением
   бюджета `extern` в том же коммите.

Метрики фиксируются в `scripts/architecture/legacy_budget.toml` и
обсуждаются на ревью; CI сравнивает текущее дерево с бюджетом и
предлагает, какие числа можно понизить.

---

## 9. Страховка от поломок

- Все шаги — behavior-preserving: никаких изменений правил, RNG-вызовов,
  форматов и порядка побочных эффектов. Для `RNDVAL`/`LegacyRng` и
  диспетчеров это особенно важно: порядок вызовов и начальные значения
  должны остаться прежними.
- На каждом этапе обязательны: сборка затронутых целей, `ctest`,
  `mod_api_ci`, golden-тесты модов, shadow/replay-тесты (`script_*_shadow`,
  `script_*_replay`, `script_net_desync_test`), save-тесты и smoke-запуск
  приложения.
- Новые фасады/контексты не содержат игровой логики; если фасад начинает
  обрастать правилами — это сигнал вынести правило в отдельную задачу/срез
  по [plan.md](plan.md), а не тащить в `LegacyRuntime`.
- При сомнениях выбирается меньший шаг: один символ/один файл/один каталог
  потребителей. Лучше десять зелёных механических коммитов, чем один
  «большой рефакторинг».
