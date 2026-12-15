# Целевая архитектура C++ и план миграции

Статус: **design plan**. Документ описывает целевое устройство C++-части
Vangers и порядок переноса кода из текущего legacy-ядра. Он дополняет:

- [schema.md](schema.md) — исходную четырёхслойную схему;
- [mod-api](../mod-api/README.md) — контракт Lua-модов и мультиплеера
  (ревизия 6);
- [`network-mod-architecture-plan.md`](../../network-mod-architecture-plan.md) —
  границу «C++ framework / моды владеют правилами»;
- [`scripting/spec/migration.md`](../../scripting/spec/migration.md) —
  миграцию игровых решений в Lua.

Эта программа не меняет поведение игры, формат `mod.toml`/`main.lua`,
`mod:init`/`mod:start`, wire-протокол и серверный relay. Её цель — сделать
C++-ядро явным, тестируемым и пригодным для дальнейшей разработки без
разрастания глобальных связей.

---

## 1. Цель

Сейчас C++-часть работает как один большой legacy-организм: игровая логика,
отрисовка, UI, сеть, сохранение и Lua-мост вызывают друг друга напрямую через
глобальные переменные и общие структуры. Из-за этого:

- изменение одной системы требует правок в `mechos.cpp`, `univang.cpp`,
  `hobj.cpp`, `network.cpp` и `live_bridge.cpp` одновременно;
- игровую логику почти нельзя запустить headless или протестировать изолированно;
- границы между «правилами», «состоянием», «представлением» и «транспортом»
  существуют только в документации, но не в коде;
- появляются параллельные реализации одних и тех же правил (новые правила в
  `src/core`, старые — в legacy-юнитах).

Целевая архитектура вводит явные слои и направленные зависимости:

1. **Представление и ввод** знает, *как показать* состояние и *как получить*
   ввод, но не владеет игровыми правилами.
2. **Игровая логика** владеет состоянием мира и правилами, работает без
   рендеринга, звука, UI, сокетов и Lua.
3. **Приложение** собирает слои вместе и управляет жизненным циклом сессии.
4. **Движок** даёт рендеринг, физику/коллайды, звук, ресурсы, ввод и транспорт.
5. **Контент, Lua и моды** поставляют данные и расширения через явные порты.
6. **Сеть и репликация** — адаптер между игровой логикой и relay/транспортом.

Критерий готовности архитектуры: новую игровую фичу можно реализовать в
`game/*` и покрыть headless-тестом, не трогая UI, сеть и legacy-структуры;
новый экран или сетевой адаптер не содержит игровых правил.

---

## 2. Текущее состояние: где связанность

| Проблема | Где проявляется | Следствие |
| --- | --- | --- |
| Игровой цикл и переходы состояний живут в RTO-диспетчере и глобалах | `road.cpp`, `runtime.h`, `GameQuantReturnValue`, `gqObj`, `RTO_*` | Нельзя переиспользовать цикл вне приложения; переходы экранов завязаны на legacy-таймеры |
| Симуляция, отрисовка, UI, звук и сеть в одних файлах | `units/mechos.cpp` (~418 КБ), `uvs/univang.cpp` (~337 КБ), `units/items.cpp`, `units/hobj.cpp` | Любая правка правил задевает legacy-рендеринг/глобалы; нет headless-пути |
| Сетевое состояние знает о режимах и представлении | `network.cpp`: `LiveGameModeBridge`, `CheckLuaModePass`, `NetworkGameMode*`, компас/spawn/pass effect; `hobj.cpp`/`mechos.cpp` напрямую дёргают `NetworkGameMode*` | Транспорт, режимы и HUD сцеплены; серверная часть и симуляция зависят от UI-состояния |
| Глобальный replicated-store | `network_object_store` — глобальный объект в `network_object_store.h`; `network_object_world.cpp` сам создаёт `ScriptedWorldObject` | Нельзя подменить хранилище в тестах; рендеринг replicated-объектов встроен в сетевой слой |
| Lua-мост — god-adapter | `uvs/live_bridge.cpp` (~68 КБ): снимки, команды, контент, UI-текст, save/load, физические/эффектные sinks; `script/live_session.cpp` (~152 КБ) | Скрипты и моды видят legacy-структуры через один огромный адаптер; изменения в uvs ломают API |
| Контент и runtime смешаны | `script/game_data.cpp` (~143 КБ) грузит `.prm`, хранит определения, реестр типов/режимов и контент-паки | Каталог данных нельзя использовать отдельно от Lua/legacy-загрузки |
| Две параллельные модели режимов | C++ `network_game_mode_runtime.*` и Lua-режимы в `network.cpp`/`behavior_host.cpp`; представление режима применяется в `hobj.cpp` | Новые режимы требуют правок в C++-ядре и особых веток `IsLuaMode` |
| Правила уже частично вынесены, но состояние — нет | `src/core/*_rules`, `core/universe`, `core/shop`, `script/headless_world.*`, shadow/replay-тесты | Есть хороший фундамент, но legacy-код остаётся авторитетным и дублирует правила |

### 2.1. Что уже можно использовать как опору

Не нужно начинать с нуля:

- `vangers_core` — чистые правила и value-типы (`armor_rules`, `combat_rules`,
  `trade_rules`, `shop_rules`, `quest_rules`, `reward_rules`, `vanger_rules`,
  `sensor_rules`, `device_rules`, `universe`, `world_generation` и т. д.);
- шов `Live*Sink` в `script/live_session.h` (`LiveCommandSink`,
  `LiveNetworkSink`, `LivePhysicalSink`, `LiveEffectSink`, `LiveAudioSink`,
  `LiveModeSink`) — прообраз портов;
- `NetworkObjectStore`/`network_object.*` как основа реплицируемой модели;
- `script/headless_world.*` как детерминированный тестовый адаптер;
- shadow/replay-тесты (`script_*_shadow_test`, `script_net_desync_test`,
  `network_game_mode_runtime_test`, golden-хеши модов).

План ниже превращает эти островки в слои и убирает дублирование.

---

## 3. Целевая архитектура

### 3.1. Схема слоёв

Расширение [schema.md](schema.md): та же вертикаль
«представление → игровая логика → движок/контент», но с явным composition
root и блоком сети/репликации.

```text
┌──────────────────────────────────────────────────────────────┐
│                    Представление и ввод                      │
│  ActInt / iScreen / UI / HUD / диалоги                       │
│  world-presenter, эффекты, звук     input -> интенты         │
└───────────────────────────┬──────────────────────────────────┘
                            │ PlayerIntent / ViewModel
┌───────────────────────────▼──────────────────────────────────┐
│                 Приложение и сессия (app)                    │
│  GameApplication, состояния экранов, save/load, wiring       │
└───────────────────────────┬──────────────────────────────────┘
                            │ команды / снимки / события
┌───────────────────────────▼──────────────────────────────────┐
│                    Игровая логика (game)                     │
│  Торговля   Квесты   Инвентарь   Экономика   Статистика      │
│  Персонажи  Миры     Объекты     События     Режимы          │
│  Бой/правила  Сохранение  GameSession                        │
│                 Внутренние интерфейсы C++                    │
└───────┬───────────────────────────────┬──────────────────────┘
        │ Состояние игры / порты        │ Точки расширения
┌───────▼───────────────┐  ┌────────────▼─────────────────────┐
│         Движок        │  │      Контент, Lua, моды          │
│ рендеринг, физика,    │  │ каталог контента, mod_schema,    │
│ звук, ресурсы, ввод   │  │ Lua VM/ctx, сценарии, правила    │
│ транспорт/сеть        │  │ (через порты game)               │
└───────────────────────┘  └──────────────────────────────────┘

     ┌─────────────────────────────────────────────────────────┐
     │                 Сеть и репликация                       │
     │  protocol / relay session / replicated objects / access │
     │  adapter: реализует ReplicatedObjects и Transport       │
     └─────────────────────────────────────────────────────────┘
```

Сеть и репликация изображены отдельно, потому что это одновременно адаптер
движка (транспорт, пакеты) и игровой логики (реплицируемое состояние, права
доступа, режимы). В коде это выражается портами, а не включением network-кода
в домен.

### 3.2. Слои и ответственность

| Слой | Владеет | Не владеет | Может зависеть от |
| --- | --- | --- | --- |
| `app` | жизненным циклом процесса и сессии, порядком тиков, composition root, загрузкой/сохранением, переходами экранов | игровыми правилами, отрисовкой, протоколом | портов `game`, `presentation`, `net`, `content`, `script`, `engine` |
| `presentation` | view models, presenters, экранами, HUD, диалогами, вводом, очередями эффектов/звука, отрисовкой мира | игровым состоянием и правилами | публичного API `game`, `engine`, контрактов представления |
| `game` | состоянием мира и актёров, инвентарём, экономикой, квестами, боевыми и мировыми правилами, режимами, статистикой, save-DTO, `GameSession` | UI, рендерингом, звуком, сокетами, Lua, legacy-глобалами | `core`/value-типов, объявленных портов |
| `engine` | рендерингом, террейном, физикой/коллизиями, частицами, звуком, ресурсами, платформенным вводом, транспортом | игровыми сущностями и правилами | внешних библиотек |
| `content` | неизменяемым каталогом определений (предметы, мехи, миры, города, модели, эффекты, типы, режимы), загрузчиками `.prm` и mod-контента | изменяемым состоянием сессии, Lua-поведением | value-типов/схем |
| `mods` | манифестами, `mod_schema`, компиляцией `mod:init`/`mod:start`, хешами, песочницей, диагностикой, CLI | legacy-структурами и отрисовкой | `content`-моделей, Lua runtime |
| `script` | Lua VM, расписанием событий/таймеров, фасадами `ctx`/`vangers` | игровым состоянием напрямую | портов `game`, `mods`, `content` |
| `net` | протоколом, relay-сессией, replicated-object store, проверкой свойств/access на клиенте | правилами режимов и отрисовкой | контрактов репликации, `content`-схем, `engine` transport |
| `legacy` (временно) | адаптерами над старыми `uvs`/`units`/`actint` | новой логикой | портов `game`, `presentation` |

Внутри `game` выделяются домены:

- **Universe / Worlds** — миры, города, переходы, маршруты, размеры карт;
- **Actors / Mechs** — игрок, NPC, vanger/dolly/fly farmer, мех, движение,
  ресурсы, смерть/респавн;
- **Inventory / Items / Devices** — предметы, слоты, устройства, оружие;
- **Economy** — цены, магазины, покупка/продажа, кража, награды;
- **Quests / Tabutasks / Dialogs** — задания, стадии, диалоги;
- **World objects** — статические объекты, выпавшие предметы, пули, сенсоры,
  скриптовые/реплицируемые объекты, их жизненный цикл;
- **Rules / Combat** — урон, броня, энергия, кислород, совместимость,
  сенсоры, диоген;
- **Modes** — встроенные C++-драйверы и общий контракт режима для Lua-режимов;
- **Session / Persistence / Stats** — команды, события, снимки, сохранение,
  статистика.

### 3.3. Порты и контракты

Домен объявляет порты, адаптеры их реализуют. Контракты — обычные C++
структуры/интерфейсы без Lua, SDL, XGraph и legacy-типов.

| Контракт | Назначение | Кто реализует |
| --- | --- | --- |
| `GameSession` | `Tick(dt)`, применение команд, выдача snapshot/событий | `game` |
| `GameSnapshot` / `WorldQuery` | read-only снимок мира, актёров, объектов, магазина, режима | `game` (для UI/Lua/режимов) |
| `GameCommand` / `PlayerIntent` | валидируемая мутация: движение, торговля, предметы, бой, переход, spawn и т. д. | UI/input/Lua → `game` |
| `GameEvent` | события домена: тик, урон, покупка, квест, чекпоинт, смена мира, финиш | `game` → presentation/script/net/audio |
| `ContentCatalog` | неизменяемые определения и поиск по имени/id | `content` |
| `ReplicatedObjects` | `List/Get/Create/Update/Delete/Subscribe`, локальные station/world, проверка доступа | `net` adapter; in-memory adapter для тестов |
| `ModeRuntime` / `ModeHost` | lifecycle режима, тик, работа с replicated-объектами, view-intents | встроенные C++-драйверы и Lua-режимы через один контракт |
| `ModeViewIntent` | локальные намерения режима: `set_spawn`, `set_compass`, `show_message`, `finish` | `presentation`/`app` |
| `PresentationPort` | эффекты, звук, сообщения, HUD, переходы экранов | `presentation` |
| `TransportSession` | connect/send/recv/disconnect/status, сетевые события | `net`/engine transport |
| `SaveCodec` / `Persistence` | версионированные DTO сохранения и загрузка | `app` + `game` |
| `Clock` / `Rng` | детерминированное время и именованные RNG-потоки | `app`/`engine`/`game` |

Правила взаимодействия:

- **Snapshot → command.** UI, Lua и сеть читают согласованный снимок и
  отправляют команды/интенты; команды применяются в определённой фазе тика;
- **События вместо опроса.** `GameEvent` и события репликации доставляются
  подписчикам в детерминированном порядке, а не вытаскиваются из глобалов;
- **View-intents не реплицируются.** Компас, spawn, сообщения, звук и эффекты —
  локальное представление; durable-состояние режима живёт в replicated-объектах;
- **Один владелец состояния.** `game` владеет игровым состоянием; `net`
  владеет записями replicated-объектов и их репликацией; `content` — только
  неизменяемыми определениями; `presentation` не хранит игровых данных.

### 3.4. Целевые модули

```text
src/
  app/                  # composition root, цикл, состояния сессии, save/load
  presentation/
    world/              # world presenter, replicated objects, labels, compass
    ui/                 # ActInt/iScreen/UI-контроллеры и view models
    hud/                # HUD, сообщения, диалоги
    input/              # платформенный ввод -> интенты
    effects/ audio/     # реализации EffectSink/AudioSink
  game/
    rules/              # сюда переезжает/используется src/core
    world/ actors/ inventory/ economy/ quests/ combat/ objects/ modes/
    session/            # GameSession, команды, события, снимки
    persistence/        # версионированные DTO
  content/              # ContentCatalog, загрузчики .prm и mod-контента
  mods/                 # manifest/schema/behavior compile/hash/tool/sandbox
  script/
    runtime/            # Lua VM, события, таймеры, save
    api/                # ctx/vangers фасады над портами
  net/
    transport/ protocol/ session/ replication/
  engine/               # фасады над 3d/terra/particle/sound/video/input/resources
  legacy/               # временные адаптеры над uvs/units/actint
```

CMake-цели должны повторять слои:

- `vangers_engine`, `vangers_content`, `vangers_mods`, `vangers_game`,
  `vangers_net`, `vangers_script`, `vangers_presentation`, `vangers_app`;
- `vangers_legacy_compat` — временная цель для старых `uvs/units` на период
  миграции; новые модули не имеют права включать её заголовки.

### 3.5. Потоки данных и порядок тика

Один кадр/тик приложения:

1. **Ввод:** presentation/input превращает события платформы в `PlayerIntent`
   или `UiIntent`.
2. **Сеть:** transport принимает пакеты; replication-адаптер применяет
   snapshot/update/remove к store и публикует события.
3. **Lua pre-tick:** script runtime доставляет сетевые/входные события и
   таймеры; моды читают снимок, но ещё не мутируют мир.
4. **Game tick:** `GameSession::Tick` применяет команды, двигает актёров,
   обрабатывает объекты/режимы, формирует `GameEvent`.
5. **Lua post-tick:** моды получают события, ставят команды/интенты в
   ограниченные очереди; адаптеры применяют их в разрешённой фазе.
6. **Replication flush:** разрешённые изменения replicated-объектов
   отправляются через `ReplicatedObjects`.
7. **Presentation:** presenters обновляют мир, HUD, звук и эффекты по
   снимкам/событиям; никаких изменений домена.

Сохранение и загрузка собирают версионированные DTO из `game`, `script` и
replication-слоя; legacy-форматы поддерживаются адаптерами до завершения
миграции.

### 3.6. Архитектурные инварианты

1. `game` не включает и не линкует `actint`, `iscreen`, `ui`, `network`,
   `script`, Lua, SDL-сокеты и заголовки `legacy`; он собирается и тестируется
   headless.
2. Отрисовка, звук, `aOutText32clip`, `MapD.CreateLight`, `EffD.CreateDeform`
   и т. п. вызываются только из `presentation`/`engine`, не из `game`.
3. Игровое состояние изменяется только через `game`-команды/сервисы.
   Presentation, Lua и сеть могут только читать снимки и отправлять интенты.
4. Legacy-код существует только в `legacy/` (или в адаптерах `app`) и
   делегирует в новые сервисы по мере миграции; новые модули не вызывают
   legacy-функции напрямую.
5. Не добавляются новые глобальные переменные и межмодульные `extern`.
   Временные legacy-глобалы доступны только через один адаптер и не
   используются новым кодом.
6. Встроенные C++-режимы и Lua-режимы используют один контракт `ModeRuntime`
   и один `ReplicatedObjects`; особые ветки `IsLuaMode` в сети/представлении
   не допускаются.
7. `mod.toml`, `mod:init`/`mod:start`, терминология ревизии 6 (`object_type`,
   `object`, `properties`, `access`, `settings`, `slot`, `view`, `lua`) и
   формат wire-артефактов не меняются в ходе этой программы.
8. Сохранение — только через версионированные DTO; новые поля не добавляются
   в legacy-структуры «напрямую».
9. Сервер по-прежнему не исполняет Lua и не симулирует игру: он хранит,
   валидирует и ретранслирует replicated-состояние.

---

## 4. План миграции

Стратегия — **strangler / вертикальные срезы**, без переписывания «в один
коммит». Сначала появляются швы и композиционный корень; затем legacy-код
постепенно делегирует в новые сервисы и удаляется. После каждого этапа игра
остаётся рабочей, а тесты — зелёными.

### 4.1. Обзор этапов

| Этап | Цель | Главные переносы | Gate |
| --- | --- | --- | --- |
| 0 | Зафиксировать рамку и правила зависимостей | документ, реестр глобалов/исключений, guard в CI | guard активен, поведение не менялось |
| 1 | Выделить приложение и composition root | `road.cpp`, RTO/переходы, загрузка сессии | `road.cpp` — тонкий bootstrap; тесты состояний |
| 2 | Разделить сеть, репликацию и режимы | `network.cpp`, `network_object*`, `network_game_mode_runtime`, `hobj`/режимы | `vangers_net` не зависит от `units/uvs/ui`; headless-тесты режимов |
| 3 | Вынести игровую логику вертикальными срезами | `uvs/univang`, `mechos`, `items`, `hobj`, `live_*`, `core` | срез работает headless, shadow/replay без расхождений, legacy-копия удалена |
| 4 | Отделить представление и UI | отрисовка/экраны/диалоги/эффекты, presenters, view models | `game` не зависит от presentation; UI не мутирует домен |
| 5 | Привести контент, Lua и моды к портам | `script/*`, `game_data`, `live_bridge`, `network_game_mode_runtime` | `vangers_mods` независим от legacy; `mod_api_ci` и golden-хеши зелёные |
| 6 | Удалить legacy-оболочки и включить архитектурный CI | вычистка глобалов/RTO/адаптеров, финальные CMake-цели | сборка без `vangers_legacy_compat`; полный CI |

### 4.2. Этап 0 — рамка и guard'ы

- [ ] **ARCH-00. Зафиксировать план и границы.** Связать документ из
  `docs/spec/README.md`, отметить, что он не меняет `mod-api` и протокол.
- [ ] **ARCH-01. Инвентаризация глобалов и legacy-связей.** Составить список
  межмодульных `extern`, глобальных синглтонов (`network_object_store`,
  `CurrentWorld`, `WorldTable`, `Gamer`, `ActD`, `NetworkON`, `GlobalStationID`
  и т. д.) и мест их использования. Зафиксировать baseline (число нарушений,
  размеры крупных файлов).
- [ ] **ARCH-02. Каркас контрактов.** Вынести в отдельные заголовки
  минимальные версии `GameSnapshot`, `GameCommand`, `GameEvent`,
  `ReplicatedObjects`, `ContentCatalog`, `PresentationPort`, `ModeViewIntent`,
  переиспользуя существующие `Live*Sink`-структуры, где это возможно.
- [ ] **ARCH-03. Зависимостный guard.** Добавить проверку (CMake-цели и/или
  простой include-скрипт в CI), запрещающую новые include-направления:
  `game -> presentation/ui/script/net/legacy`,
  `presentation -> legacy/uvs/units`, и т. п. Для переходного периода —
  allowlist существующих нарушений, который может только уменьшаться.

**Gate:** guard работает в CI; новые нарушения невозможны; поведение игры не
изменилось.

### 4.3. Этап 1 — приложение, сессия и composition root

- [ ] **ARCH-10. Извлечь `GameApplication`/`GameLoop`/state machine** из
  `road.cpp` и `runtime.h`. RTO-объекты и `GameQuantReturnValue` сначала
  оборачиваются адаптером состояний (`AppState`: menu, loading, escave,
  world, finish), затем заменяются явными переходами.
- [ ] **ARCH-11. Ввести `AppContext`** — единственное место создания и
  связывания сервисов (`game`, `presentation`, `net`, `script`, `content`,
  `engine`). Владение жизненным циклом — явное; legacy-глобалы доступны через
  `LegacyRuntime` адаптер.
- [ ] **ARCH-12. Перенести оркестрацию загрузки/сохранения/запуска мира** из
  `road.cpp`, `univang.cpp` и `live_bridge.cpp` в `app`.

**Gate:** `road.cpp` содержит только точку входа и сборку `AppContext`;
переходы состояний покрыты тестами; игра запускается как раньше.

### 4.4. Этап 2 — сеть, репликация и режимы

- [ ] **ARCH-20. Разделить `network.cpp`.** Выделить:
  - `net/transport` — сокеты, `XSocket`, обмен пакетами, ping/статистика;
  - `net/protocol` — сериализация/десериализация, `network_protocol.h`,
    handshake, manifest/settings-артефакты;
  - `net/session` — подключение, список серверов, игроки, синхронизация;
  - `net/replication` — `NetworkObjectStore` как внедряемый объект (без
    глобального инстанса), события created/updated/removed, валидация свойств
    и access-проверки.
- [ ] **ARCH-21. Вынести отрисовку replicated-объектов из сети.**
  `network_object_world.cpp` и создание `ScriptedWorldObject` перенести в
  `presentation/world`: рендер модели, масштаба, подписи и z — представление;
  сеть отдаёт только записи store/события.
- [ ] **ARCH-22. Вынести режимы из `network.cpp` и `hobj.cpp`.**
  `network_game_mode_runtime.*`, `LiveGameModeBridge`, `CheckLuaModePass`,
  `NetworkGameMode*` API и применение pass effect/компаса/finish перенести в
  `game/modes` + `presentation`:
  - режим работает через `ReplicatedObjects` и `WorldQuery`;
  - view-intents (`set_compass`, `set_spawn`, `show_message`, `finish`,
    pass effect) уходят в `ModeViewIntent`/presentation;
  - `hobj.cpp`/`mechos.cpp` перестают знать о `NetworkGameMode*`.
- [ ] **ARCH-23. Убрать `NetworkON`/`GlobalStationID`/`send_player_body` из
  юнитов** на уровне швов: ввести адаптер/порт, через который симуляция
  сообщает о значимых событиях (смерть, статистика, респавн), не зная о
  сокетах.

**Gate:** `vangers_net` не включает `units/`, `uvs/`, `actint/`, `iscreen/`;
headless-тесты режимов, подписей, компаса и pass effect проходят; два
клиента/relay-тест зелёные.

### 4.5. Этап 3 — игровая логика вертикальными срезами

Каждый срез выполняется по одному алгоритму: контракт → доменная модель и
сервис → адаптер legacy, делегирующий в сервис → shadow/replay-тесты → удаление
дублирующей legacy-реализации.

Порядок срезов:

1. **ARCH-30. Контент и Universe/Worlds.** Разделить `script/game_data.*` на
   `content`-каталог (определения, поиск, `.prm`-загрузчики, реестры типов и
   режимов) и runtime-адаптеры. Перенести `core/universe.*` и мировые данные из
   `uvs/univang.cpp` в `game/world`.
2. **ARCH-31. Инвентарь, предметы, экономика.** Перенести торговлю/магазин/
   цены/кражу/награды из `uvs/univang.cpp`, `uvs/live_trade.cpp`,
   `uvs/live_inventory.cpp`, `uvs/live_commands.cpp` в `game/economy`,
   `game/inventory`. Использовать существующие `core/*_rules` как правила, а не
   как параллельную копию.
3. **ARCH-32. Квесты, tabutasks, диалоги.** Перенести логику из
   `uvs/univang.cpp`, `uvs/diagen.cpp`, `script/tabutask_host.cpp` в
   `game/quests`; Lua-хуки оставить через фасад `script/api`.
4. **ARCH-33. Актёры, мехи, бой, ресурсы.** Разделить `units/mechos.cpp`:
   состояние/движение/управление мехом/устройства/оружие/урон/энергия/кислород/
   смерть/респавн → `game/actors`, `game/combat`, `game/world` queries; физика/
   коллизии/террейн — в `engine` порты; отрисовка/частицы/звук — в
   `presentation`.
5. **ARCH-34. Мировые объекты и переходы.** `units/hobj.cpp`, `items.cpp`,
   `sensor.cpp`, `moveland.cpp`, `track.cpp`: объекты/пули/предметы/сенсоры/
   триггеры → `game/objects`; переходы/приказы/телепорты →
   `game/world`/`game/commands` (включая `uvs/live_orders.cpp`); отрисовка и
   эффекты — в `presentation`.
6. **ARCH-35. Режимы, статистика и сохранение.** Свести C++ `GameModeRuntime`
   и Lua-режимы к общему `ModeRuntime`; перенести статистику/респавн/
   завершение матча в `game/modes`; оформить версионированные save-DTO и
   адаптеры старых форматов в `game/persistence`/`app`.

**Gate для каждого среза:** доменный сервис запускается headless; shadow/
replay-тесты не дают расхождений; legacy-реализация больше не является
источником правды и удалена (или оставлена только как тонкий адаптер чтения/
записи без правил).

### 4.6. Этап 4 — представление, UI и эффекты

- [ ] **ARCH-40. Presenters мира, HUD, диалогов и экранов.** Вынести из
  `units/*` и `uvs/univang.cpp` код отрисовки/отображения в
  `presentation/world`, `presentation/hud`, `presentation/ui`. Presentation
  получает `GameSnapshot`/`GameEvent` и отправляет `PlayerIntent`/`UiIntent`.
- [ ] **ARCH-41. Эффекты, звук и view-intents режимов.** Реализовать
  `EffectSink`, `AudioSink`, `ModeViewIntent` в `presentation/effects`,
  `presentation/audio`, `presentation/world`. Убрать вызовы `MapD.CreateLight`,
  `EffD.CreateDeform`, `SOUND_SUCCESS`, `aOutText32clip`, `XGR_*` из `game`-
  модулей; подписи/модели/масштабы replicated-объектов вычисляются в
  presenter'е.
- [ ] **ARCH-42. UI-модели и тексты.** Перенести `script/ui_model.cpp`,
  `ui/*`, `uvsLive*Lines` и провайдеры текста в presentation-адаптеры;
  представление не читает legacy-структуры напрямую и не мутирует домен.

**Gate:** `game` собирается и проходит тесты без `presentation`; presentation
не содержит игровых правил и не меняет состояние домена; UI-сценарии проходят
сравнительные проверки.

### 4.7. Этап 5 — контент, моды и Lua-граница

- [ ] **ARCH-50. Разделить `src/script`.** Выделить:
  - `mods`: `mod_manifest`, `mod_schema*`, `mod_behavior`, `mod_hash`,
    `mod_limits`, `mod_sandbox`, `mod_diagnostics`, `mod_tool`, `script_host`,
    `behavior_host` (жизненный цикл модов);
  - `script/runtime`: `script_engine`, `lua_runtime`, `lua_object`, события,
    таймеры, `vangers.save`;
  - `script/api`: `live_session`-фасады (`world`, `content`, `net`,
    `multiplayer_mode`, `input`, `fx`, `audio`, `ui`), каждый — над своим
    портом.
- [ ] **ARCH-51. Тонкий `live_bridge`.** Разбить `uvs/live_bridge.cpp` на
  адаптеры (`GameSnapshot`-поставщик, исполнитель команд, content-apply,
  presentation-sinks, save/load); после этапа 3 от него остаётся только
  связывание портов.
- [ ] **ARCH-52. Единый контракт режимов.** Убрать ветки `IsLuaMode` из сети и
  представления; C++-драйверы и Lua-режимы работают через один `ModeRuntime` и
  `ReplicatedObjects`. `headless_world` становится тестовым/эталонным
  адаптером, а не отдельной вселенной.
- [ ] **ARCH-53. Content pipeline и reload.** Перенести `uvsLiveApply*`
  (`live_content.cpp`) в `content/apply`; разделить загрузку, валидацию и
  применение модовых определений; сохранить `mod_api_ci`, golden-хеши и
  текущие тесты reload/save.

**Gate:** `vangers_mods` не зависит от legacy; `mod_api_ci`, golden-хеши,
`script_*` тесты и live/replay проходят; пользовательский контракт модов
ревизии 6 не изменился.

### 4.8. Этап 6 — удаление legacy и архитектурный CI

- [ ] **ARCH-60. Удалить переходные оболочки.** После миграции срезов убрать
  `legacy/uvs`, `legacy/units`, старые `extern`/RTO-глобалы, адаптеры форматов
  позапрошлых версий (по правилам release checklist).
- [ ] **ARCH-61. Зафиксировать финальные цели.** CMake-граф слоёв, запрет
  обратных include-зависимостей, проверка отсутствия глобалов в новых слоях,
  smoke-тест headless-сборки и приложения.
- [ ] **ARCH-62. Обновить документацию.** Синхронизировать `docs/spec/architecture`,
  `docs/spec/mod-api/12-refactoring-checklist.md` (ссылка на эту программу) и
  as-built описание.

**Gate:** сборка без `vangers_legacy_compat`; guard без allowlist; полный
`ctest`, `mod_api_ci`, golden-тесты, replay/desync и совместимость с
`vangers-srv` подтверждены.

---

## 5. Карта переносов: что откуда куда

### 5.1. Игровой цикл, мир и юниты

| Сейчас | Куда | Что переносим | Что оставляем/удаляем |
| --- | --- | --- | --- |
| `src/road.cpp` | `src/app/*` | цикл, RTO-переходы, загрузка/сохранение, меню-решения, инициализация подсистем | точка входа и сборка `AppContext`; legacy-экраны — через presentation |
| `src/runtime.h` | `src/app/state_machine.*` | описание состояний/таймеров | RTO-глобалы удаляются после замены переходами |
| `src/uvs/univang.cpp` — данные | `src/content/loaders/*`, `src/game/world/*` | разбор миров/городов/переходов/цен, Universe/Worlds/Towns/Passages | чтение файлов остаётся в content-loader'е |
| `src/uvs/univang.cpp` — правила | `src/game/economy`, `quests`, `actors`, `world` | торговля, магазин, квесты, рейтинг, vanger-логика, переходы | UI/диалоги/тексты — в presentation |
| `src/uvs/univang.cpp` — UI | `src/presentation/ui`, `hud` | экраны, диалоги, подсказки, отрисовка | прямые вызовы ActInt из логики удаляются |
| `src/units/mechos.cpp` — логика | `src/game/actors`, `combat`, `world` | состояние меха/актёра, движение, устройства, оружие, урон, ресурсы, смерть/респавн | физические запросы — через `engine` порты |
| `src/units/mechos.cpp` — представление | `src/presentation/world`, `effects`, `audio` | отрисовка меха, частицы, звук, подписи, HUD-подсказки | — |
| `src/units/hobj.cpp` — симуляция | `src/game/objects`, `session`, `world` | реестр/диспетчер объектов, quant, статические объекты, пули, сенсоры | сортировка/проекция/отрисовка — в presentation |
| `src/units/hobj.cpp` — сеть/режимы | `src/net/replication`, `game/modes`, `presentation` | `NetInit`/`NetworkWorld*` → net/app; `NetworkGameMode*`/эффекты → mode/presentation | удалить игровые ветки из диспетчера юнитов |
| `src/units/items.cpp` | `src/game/objects`, `inventory`, `combat`; presentation | предметы/устройства/оружие/патроны/стафф-логика | отрисовка/палитра/частицы — в presentation/engine |
| `src/units/sensor.cpp`, `moveland.cpp`, `track.cpp`, `effect.cpp` | `src/game/world`/`objects`; `engine`; `presentation/effects` | сенсоры, триггеры, взаимодействие с террейном, эффекты | визуальные эффекты — в presentation/engine |
| `src/units/scripted_world_object.cpp` | `src/presentation/world` + `src/game/objects` | рендер модели/подписи/масштаба; физические объёмы/спавн | прямые вызовы `aOutText32clip`/`XGR_*` — только в presentation |
| `src/uvs/diagen.cpp`, `screen.cpp` | `src/game/quests`/`world`; `presentation` | диалоговая логика; отрисовка экранов | разделить по тому же принципу |

### 5.2. Сеть, репликация и режимы

| Сейчас | Куда | Что переносим | Что оставляем/удаляем |
| --- | --- | --- | --- |
| `src/network.cpp` — транспорт/сессия/протокол | `src/net/transport`, `session`, `protocol` | сокеты, пакеты, handshake, список серверов, игроки, статистика сети | без игровых правил и UI-состояния |
| `src/network.cpp` — режимы/UI | `src/game/modes`, `src/presentation` | `LiveGameModeBridge`, `CheckLuaModePass`, `NetworkGameMode*`, компас/spawn/pass/finish | особые ветки `IsLuaMode` удаляются |
| `src/network_object.cpp`, `network_object_store.*` | `src/net/replication` | модель объекта, свойства, snapshot, события, валидация, access | глобальный `network_object_store` заменяется внедряемым store |
| `src/network_object_world.cpp` | `src/presentation/world` | создание/обновление видимых объектов по snapshot, подписи/модели | сеть не знает о `ScriptedWorldObject` и рендере |
| `src/network_game_mode_runtime.*` | `src/game/modes` | C++-драйверы checkpoint/timed race, цикл режима, работа с replicated-объектами | view-дескрипторы применяются presentation, а не `hobj` |
| `src/network_game_settings.*`, `network_mod_manifest.*`, `network_protocol.h` | `src/net/protocol`, `content`/`mods` | настройки игры/модов, handshake-артефакты, wire-format | значения и версии артефактов не меняются |
| `src/zmod_client.*`, `xsocket.*`, `network_cancel.*` | `src/net/transport` | транспортный клиент, сокеты, отмена сетевых операций | — |

### 5.3. Скрипты, контент и моды

| Сейчас | Куда | Что переносим | Что оставляем/удаляем |
| --- | --- | --- | --- |
| `src/script/behavior_host.*`, `mod_behavior.*`, `mod_manifest.*`, `mod_schema*`, `mod_hash.*`, `mod_limits.*`, `mod_sandbox.*`, `mod_diagnostics.*`, `mod_tool.*`, `script_host.*` | `src/mods/*` | загрузку/валидацию/компиляцию схем и поведения, хеши, песочницу, CLI | не зависеть от `uvs`/`units`/`actint` |
| `src/script/script_engine.*`, `lua_runtime.*`, `lua_object.*`, `live_save.*`, `headless_save.*` | `src/script/runtime/*` | VM, события, таймеры, RNG, save-формат, лимиты | — |
| `src/script/live_session.*` | `src/script/api/*` + `src/app`/`script/runtime` | разбить на фасады `world`, `content`, `net`, `mode`, `input`, `fx`, `audio`, `ui`; очереди и планирование тика | не читать legacy-структуры напрямую |
| `src/script/world_api.*`, `ui_model.*`, `tabutask_host.*` | `src/script/api/*`, `src/presentation/ui` | world-запросы через порт; UI-модели и тексты — presentation; tabutask-хуки — фасад quests | — |
| `src/script/game_data.*` | `src/content/catalog/*`, `src/content/loaders/*` | определения item/mech/world/town/passage/model/bullet/effect/music/sound/message, реестры типов/режимов, `.prm`-загрузчики | убрать хранение runtime-состояния и legacy-указателей |
| `src/script/type_registry.*`, `game_mode.*` | `src/content/model/*` | схемы типов/режимов, валидация, хеши, реестры | общие для `net`, `mods`, `game` |
| `src/script/headless_world.*` | `src/game/headless/*` или test support | детерминированный эталон/адаптер сессии | использовать как тестовый `GameSession`, не как отдельную правду |
| `src/uvs/live_bridge.cpp` | `src/app/legacy_bridge/*` (временно) → удалить | снимки/команды/адаптеры портов, физические/эффектные/аудио sinks | после этапов 3–5 остаётся тонкое связывание |
| `src/uvs/live_commands.cpp`, `live_orders.*`, `live_trade.*`, `live_inventory.*` | `src/game/commands`, `world`, `economy`, `inventory` | правила и применение команд | legacy-специфичные проверки — в адаптер |
| `src/uvs/live_content.cpp` | `src/content/apply/*` | применение mod-определений к каталогу/рантайму | — |
| `src/script/network_game_mode_runtime.cpp` | `src/game/modes` | см. выше | — |

### 5.4. Представление, платформа и движок

| Сейчас | Куда | Что переносим | Что оставляем/удаляем |
| --- | --- | --- | --- |
| `src/actint/*`, `src/iscreen/*`, `src/ui/*` | `src/presentation/ui`, `input` | экраны, виджеты, рендер UI, раскладки, ввод, локализацию | доступ к домену — только через view models/интенты |
| `src/script/ui_model.cpp`, `uvsLive*Lines` | `src/presentation/ui` | форматирование панелей/подсказок/меню | — |
| `src/core/*` | `src/game/rules/*` (или `vangers_core` внутри `game`) | чистые правила/value-типы; затем доменные сервисы, владеющие состоянием | дублирование правил в legacy удаляется |
| `src/3d/*`, `src/terra/*`, `src/particle/*`, `src/sound/*`, `src/video/*` | `src/engine/*` | рендеринг, террейн, частицы, звук, видео | наружу — фасады и value-типы, без глобальных `XGR_*` в домене |
| `src/settings/*` | `src/app/settings` или `src/engine/platform` | настройки, ввод, миграция конфигов | — |
| `src/global.h`, legacy-утилиты, `extern`-таблицы | `src/legacy/*` → удалить | только адаптеры переходного периода | новые модули не включают `global.h` |

---

## 6. Риски и меры

| Риск | Мера |
| --- | --- |
| Большой объём `mechos.cpp`/`univang.cpp` и скрытые связи | только вертикальные срезы с делегированием legacy-адаптера; не переносить файл целиком |
| Расхождение новых правил и legacy во время миграции | shadow/replay-тесты и golden-снимки уже существуют; включать срез только после нуля расхождений |
| Поломка save/сетевой совместимости | версионированные DTO, адаптеры старых save, неизменность wire-протокола и relay-контракта |
| Разрастание новых глобалов/синглтонов | `AppContext`, явные ссылки, архитектурный guard и allowlist только на уменьшение |
| Смешение этой работы с изменением Lua API/модов | заморозить пользовательский контракт ревизии 6 на время рефакторинга; изменения API — отдельными задачами |
| Падение производительности | сохранять существующие perf-gate/бенчмарки; headless-тесты и replay как регрессионная сетка |
| Возврат legacy-вызовов из нового кода | CMake-цели слоёв и include-guard в CI; код-ревью по матрице зависимостей |

### 6.1. Рекомендуемый первый шаг

1. Закрыть этап 0 (этот документ + guard + контрактные заголовки).
2. Выполнить ARCH-20/21/22 — выделить сеть/репликацию и вынести рендер
   replicated-объектов и применение режимов из сети в presentation.
3. Параллельно начать ARCH-30/31 — разделить `GameData` на контент-каталог и
   вынести экономику/торговлю (для неё уже есть правила и shadow-тесты).
4. После первых срезов ввести `AppContext` (этап 1) и переходить к остальным
   доменам.

---

## 7. Критерии готовности программы

1. `vangers_game` (домен) собирается и тестируется headless без
   `presentation`, `net`, Lua и legacy.
2. В `game` нет вызовов рендеринга, звука, UI, сокетов, Lua и legacy-глобалов;
   в `presentation` нет игровых правил; в `net` нет правил режимов и отрисовки.
3. Каждый домен имеет одного владельца состояния и один набор правил; дубли из
   legacy удалены после shadow/replay-паритета.
4. Встроенные C++-режимы и Lua-режимы работают через общий контракт и общий
   слой replicated-объектов.
5. `mod_api_ci`, golden-хеши модов, `script_*` тесты, replay/desync и
   совместимость с `vangers-srv` зелёные; контракт модов ревизии 6 не изменён.
6. CMake/include-guard в CI не пропускает запрещённые зависимости; временный
   allowlist legacy-связей пуст, цель `vangers_legacy_compat` удалена.
