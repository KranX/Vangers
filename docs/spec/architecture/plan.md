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
5. **Контент, Lua и моды** поставляют данные и расширения через явные контракты.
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
| Глобальное NetReplicated-хранилище | `network_object_store` — глобальный объект в `network_object_store.h`; `network_object_world.cpp` сам создаёт `ScriptedWorldObject` | Нельзя подменить хранилище в тестах; рендеринг NetReplicated-объектов встроен в сетевой слой |
| Lua-мост — god-adapter | `uvs/live_bridge.cpp` (~68 КБ): снимки, команды, контент, UI-текст, save/load, физические/эффектные `Live*Sink`-интерфейсы; `script/live_session.cpp` (~152 КБ) | Скрипты и моды видят legacy-структуры через один огромный адаптер; изменения в uvs ломают API |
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
  `LiveModeSink`) — прообраз контрактов;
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
        │ Состояние игры / контракты    │ Точки расширения
┌───────▼───────────────┐  ┌────────────▼─────────────────────┐
│         Движок        │  │      Контент, Lua, моды          │
│ рендеринг, физика,    │  │ каталог контента, mod_schema,    │
│ звук, ресурсы, ввод   │  │ Lua VM/ctx, сценарии, правила    │
│ транспорт/сеть        │  │ (через контракты game)           │
└───────────────────────┘  └──────────────────────────────────┘

     ┌─────────────────────────────────────────────────────────┐
     │                  Сеть и репликация                      │
     │  protocol / relay / NetReplicated objects / access      │
     │  adapter: NetReplicatedObjects + Transport              │
     └─────────────────────────────────────────────────────────┘
```

Сеть и репликация изображены отдельно, потому что это одновременно адаптер
движка (транспорт, пакеты) и игровой логики (реплицируемое состояние, права
доступа, режимы). В коде это выражается контрактами, а не включением network-кода
в домен.

### 3.2. Слои и ответственность

| Слой | Владеет | Не владеет | Может зависеть от |
| --- | --- | --- | --- |
| `app` | жизненным циклом процесса и сессии, порядком тиков, composition root, загрузкой/сохранением, переходами экранов | игровыми правилами, отрисовкой, протоколом | контрактов `game`, `presentation`, `net`, `content`, `script`, `engine` |
| `presentation` | view models, presenters, экранами, HUD, диалогами, вводом, очередями эффектов/звука, отрисовкой мира | игровым состоянием и правилами | публичного API `game`, `engine`, контрактов представления |
| `game` | состоянием мира и актёров, инвентарём, экономикой, квестами, боевыми и мировыми правилами, режимами, статистикой, save-DTO, `GameSession` | UI, рендерингом, звуком, сокетами, Lua, legacy-глобалами | `core`/value-типов, объявленных контрактов |
| `engine` | рендерингом, террейном, физикой/коллизиями, частицами, звуком, ресурсами, платформенным вводом, транспортом | игровыми сущностями и правилами | внешних библиотек |
| `content` | неизменяемым каталогом определений (предметы, мехи, миры, города, модели, эффекты, типы, режимы), загрузчиками `.prm` и mod-контента | изменяемым состоянием сессии, Lua-поведением | value-типов/схем |
| `mods` | манифестами, `mod_schema`, компиляцией `mod:init`/`mod:start`, хешами, песочницей, диагностикой, CLI | legacy-структурами и отрисовкой | `content`-моделей, Lua runtime |
| `script` | Lua VM, расписанием событий/таймеров, фасадами `ctx`/`vangers` | игровым состоянием напрямую | контрактов `game`, `mods`, `content` |
| `net` | протоколом, relay-сессией, NetReplicated-object store, проверкой свойств/access на клиенте | правилами режимов и отрисовкой | контрактов репликации, `content`-схем, `engine` transport |
| `legacy` (временно) | адаптерами над старыми `uvs`/`units`/`actint` | новой логикой | контрактов `game`, `presentation` |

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

### 3.3. Контракты и границы

Домен объявляет контракты, адаптеры их реализуют. Контракты — обычные C++
структуры/интерфейсы без Lua, SDL, XGraph и legacy-типов.

В именах C++-типов не используем `Port`/`Sink`, чтобы не путать с сетевым
портом и не смешивать роли:

- `Gateway` — запрос во внешнюю подсистему (`AudioGateway`,
  `EffectsGateway`, `PresentationGateway`, `SaveGateway`);
- `Listener`/`Handler` — приём событий и интентов (`GameEventListener`,
  `NetReplicatedObjectListener`, `ModeViewGateway`);
- `Commands`/`Query`/`Service`/`Catalog` — API домена (`GameCommands`,
  `WorldQuery`, `EconomyService`, `ContentCatalog`);
- `Adapter` — конкретная реализация контракта (`LegacyAudioAdapter`,
  `NetReplicationAdapter`);
- `Host` — загрузчик внешнего кода (`ScriptHost`, `ModHost`).

Имена `Live*Sink` ниже относятся только к существующему legacy-коду и
сохраняются до его удаления.

| Контракт | Назначение | Кто реализует |
| --- | --- | --- |
| `GameSession` | `Tick(dt)`, применение команд, выдача snapshot/событий | `game` |
| `GameSnapshot` / `WorldQuery` | read-only снимок мира, актёров, объектов, магазина, режима | `game` (для UI/Lua/режимов) |
| `GameCommand` / `PlayerIntent` | валидируемая мутация: движение, торговля, предметы, бой, переход, spawn и т. д. | UI/input/Lua → `game` |
| `GameEvent` | события домена: тик, урон, покупка, квест, чекпоинт, смена мира, финиш | `game` → presentation/script/net/audio |
| `ContentCatalog` | неизменяемые определения и поиск по имени/id | `content` |
| `NetReplicatedObjects` | `List/Get/Create/Update/Delete/Subscribe`, локальные station/world, проверка доступа | `net` adapter; in-memory adapter для тестов |
| `ModeRuntime` / `ModeHost` | lifecycle режима, тик, работа с NetReplicated-объектами, view-intents | встроенные C++-драйверы и Lua-режимы через один контракт |
| `ModeViewIntent` | локальные намерения режима: `set_spawn`, `set_compass`, `show_message`, `finish` | `presentation`/`app` |
| `PresentationGateway` | эффекты, звук, сообщения, HUD, переходы экранов | `presentation` |
| `TransportSession` | connect/send/recv/disconnect/status, сетевые события | `net`/engine transport |
| `SaveCodec` / `Persistence` | версионированные DTO сохранения и загрузка | `app` + `game` |
| `Clock` / `Rng` | детерминированное время и именованные RNG-потоки | `app`/`engine`/`game` |

Правила взаимодействия:

- **Snapshot → command.** UI, Lua и сеть читают согласованный снимок и
  отправляют команды/интенты; команды применяются в определённой фазе тика;
- **События вместо опроса.** `GameEvent` и события репликации доставляются
  подписчикам в детерминированном порядке, а не вытаскиваются из глобалов;
- **View-intents не реплицируются.** Компас, spawn, сообщения, звук и эффекты —
  локальное представление; durable-состояние режима живёт в NetReplicated-объектах;
- **Один владелец состояния.** `game` владеет игровым состоянием; `net`
  владеет записями NetReplicated-объектов и их репликацией; `content` — только
  неизменяемыми определениями; `presentation` не хранит игровых данных.

### 3.4. Целевые модули

```text
src/
  app/                  # composition root, цикл, состояния сессии, save/load
  presentation/
    world/              # world presenter, NetReplicated objects, labels, compass
    ui/                 # ActInt/iScreen/UI-контроллеры и view models
    hud/                # HUD, сообщения, диалоги
    input/              # платформенный ввод -> интенты
    effects/ audio/     # реализации EffectsGateway/AudioGateway
  game/
    rules/              # сюда переезжает/используется src/core
    world/ actors/ inventory/ economy/ quests/ combat/ objects/ modes/
    session/            # GameSession, команды, события, снимки
    persistence/        # версионированные DTO
  content/              # ContentCatalog, загрузчики .prm и mod-контента
  mods/                 # manifest/schema/behavior compile/hash/tool/sandbox
  script/
    runtime/            # Lua VM, события, таймеры, save
    api/                # ctx/vangers фасады над контрактами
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
6. **Replication flush:** разрешённые изменения NetReplicated-объектов
   отправляются через `NetReplicatedObjects`.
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
   и один `NetReplicatedObjects`; особые ветки `IsLuaMode` в сети/представлении
   не допускаются.
7. `mod.toml`, `mod:init`/`mod:start`, терминология ревизии 6 (`object_type`,
   `object`, `properties`, `access`, `settings`, `slot`, `view`, `lua`) и
   формат wire-артефактов не меняются в ходе этой программы.
8. Сохранение — только через версионированные DTO; новые поля не добавляются
   в legacy-структуры «напрямую».
9. Сервер по-прежнему не исполняет Lua и не симулирует игру: он хранит,
   валидирует и ретранслирует NetReplicated-состояние.

### 3.7. Целевая структура типов, классов и связей

Ниже — «скелет» целевых типов. Это проектные сигнатуры, а не готовый код;
конкретные поля уточняются при переносе соответствующего домена.

Общая картина владения и связей:

```text
                         ┌──────────────────────┐
                         │      AppContext      │
                         │  (composition root)  │
                         └───┬─────────┬────────┘
        ┌────────────────────┘         └─────────────────────┐
        │ owns                                            │ owns
        ▼                                                 ▼
┌────────────────┐   const&   ┌────────────────┐   uses   ┌───────────────────────┐
│ ContentCatalog │◀───────────│  GameSession   │─────────▶│ NetReplicationSession │
│  (immutable)   │            │                │ contract │ : NetReplicatedObjects│
└────────────────┘            │  owns:         │          │  owns store           │
        ▲                     │  - WorldState  │          │  uses Transport       │
        │ reads               │  - services    │          └─────────┬─────────────┘
        │                     │  - ModeRuntime │                    │ events
        │                     └───┬────────┬───┘                    ▼
        │                         │        │               ┌───────────────────────┐
        │                         │ emits  │ snapshot      │ NetReplicatedObject   │
        │                         ▼        ▼               │ Store / Protocol      │
        │                  ┌────────────┐  ┌────────────┐  └───────────────────────┘
        │                  │ GameEvent  │  │GameSnapshot│
        │                  └─────┬──────┘  └─────┬──────┘
        │                        │               │
        │        ┌───────────────┴───────┐       │
        │        ▼                       ▼       ▼
        │  ┌────────────────────┐      ┌─────────────────────┐
        │  │ ScriptRuntime      │      │   Presentation      │
        │  │ owns Lua VM        │      │ view models, UI,    │
        │  │ ScriptDependencies ┼─────▶│ ModeViewGateway     │
        │  └────────────────────┘      │ uses Engine         │
        │                              └──────────┬──────────┘
        │                                   │
        │                                   ▼
        │                        ┌─────────────────────┐
        │                        │       Engine        │
        │                        │ render/physics/...  │
        │                        └─────────────────────┘
        │
        └── также читается через ScriptDependencies и ModHost/ContentLoader
```

Ключевые связи:

- `AppContext` владеет всеми долгоживущими объектами и связывает контракты;
  сервисы не создают друг друга через глобалы.
- `GameSession` владеет `WorldState`, доменными сервисами и `ModeRuntime`;
  получает `const ContentCatalog&` и `NetReplicatedObjects&`, публикует
  `GameEvent` и отдаёт неизменяемый `GameSnapshot`.
- `ModeRuntime` (C++ или Lua) получает `ModeContext` со ссылками на
  `WorldQuery`, `NetReplicatedObjects`, `ModeViewGateway` и `ContentCatalog`;
  не владеет ни одним из них.
- `Presentation` читает `GameSnapshot`, потребляет `GameEvent`, реализует
  `ModeViewGateway`/`PresentationGateway` и вызывает `engine`; ввод превращается в
  `GameCommand`/`PlayerIntent`, которые применяет `GameSession`.
- `ScriptRuntime` владеет `ScriptEngine` и обращается к игре только через
  `ScriptDependencies` (`WorldQuery`, `GameCommands`, `NetReplicatedObjects`,
  `ContentCatalog`, presentation-gateway/listener-интерфейсы, save).
- `NetReplicationSession` реализует `game::NetReplicatedObjects`, владеет
  `NetReplicatedObjectStore` и использует `TransportSession`/`ProtocolCodec`;
  входящие изменения публикует как события `NetReplicatedObjectListener`.
- `ModHost` и `ContentLoader` превращают файлы/моды в неизменяемые
  `CompiledModSet` и `ContentCatalog`; их читают `ScriptRuntime`, `net` и
  `presentation`, но не изменяют.
- `SaveCoordinator` собирает DTO из `GameSession`, `ScriptRuntime` и
  `NetReplicationSession`; legacy-кодеки подключаются только как адаптеры версий.

Пространства имён повторяют слои и модули:

```text
vangers::app          — приложение, сессия, состояния, wiring
vangers::presentation — view models, presenters, UI/ввод/эффекты/звук
vangers::game         — домен, world state, правила, команды, события, контракты
vangers::content      — неизменяемый каталог определений и загрузчики
vangers::mods         — манифесты, mod_schema, поведение, хеши, песочница
vangers::script       — Lua runtime и фасады ctx/vangers
vangers::net          — протокол, транспорт, relay-сессия, репликация
vangers::engine       — рендеринг, физика, звук, ресурсы, ввод, транспорт
```

Старый `vangers::core` на переходный период становится
`vangers::game::rules` (или остаётся отдельной library-целью `vangers_core`
внутри слоя `game`) без публичных legacy-зависимостей.

#### 3.7.1. Базовые типы и идентификаторы

```cpp
namespace vangers::game {

using ActorId = std::uint32_t;
using WorldObjectId = std::uint64_t;
using NetReplicatedObjectId = std::uint64_t; // 64-bit, не сужать до int32
using StationId = std::uint8_t;
using WorldId = std::uint16_t;
using Tick = std::uint64_t;
using TimeMs = std::int64_t;

struct Vec2i { int x = 0; int y = 0; };
struct Vec3i { int x = 0; int y = 0; int z = 0; };
struct Angle { int units = 0; }; // 1/4096 оборота, 0..4095

struct Status {
    std::string code;
    std::string message;
    bool ok() const noexcept { return code.empty(); }
    static Status Ok() { return {}; }
    static Status Error(std::string code, std::string message);
};

template <typename T>
struct Result {
    T value{};
    Status status{};
    bool ok() const noexcept { return status.ok(); }
};

} // namespace vangers::game
```

`NetReplicatedObjectId` остаётся 64-битным: это уже исправлено в live-хранилище
и не должно потеряться при переносе.

#### 3.7.2. Доменные сущности `game`

```cpp
namespace vangers::game {

struct DeviceState {
    std::string item;
    int slot = -1;
    int energy = 0;
    int ammo = 0;
    int cooldown = 0;
};

struct WeaponState {
    std::string item;
    int mode = 0;
    int ammo = 0;
    int cooldown = 0;
    bool reloading = false;
};

struct MechState {
    std::string mech;
    int type = -1;
    bool has_unit = false;
    int armor = 0, max_armor = 0;
    int energy = 0, max_energy = 0;
    int oxygen = 0, max_oxygen = 0;
    int volume = 0, max_volume = 0;
    Angle angle{};
    std::vector<DeviceState> devices;
    WeaponState weapon;
};

struct InventoryState {
    std::vector<core::ItemInstance> items;
    // Inventory остаётся value-моделью правил; состояния владеет домен.
};

// Мутабельная сущность мира (владелец — WorldState).
struct Actor {
    ActorId id{};
    std::string name;
    std::string kind;          // player / npc / vanger / dolly / ...
    WorldId world{};
    std::string town;
    Vec2i position{};
    std::optional<StationId> station; // для сетевых игроков
    MechState mech;
    InventoryState inventory;
    int credits = 0;
    // ... состояние заказов, табутask-ов, флаги и т. д.
};

struct WorldObject {
    WorldObjectId id{};
    WorldId world{};
    enum class Kind { DroppedItem, Bullet, Sensor, Static, Scripted, Effect };
    Kind kind = Kind::Static;
    Vec3i position{};
    int radius = 0;
    std::uint32_t revision = 0;
    std::variant<ItemDropData, BulletData, SensorData, StaticData> data;
};

class WorldState {
public:
    const Universe &Universe() const;
    WorldId CurrentWorld() const;
    Actor *FindActor(ActorId id);
    const Actor *FindActor(ActorId id) const;
    std::vector<Actor *> Actors();
    std::vector<WorldObject *> ObjectsIn(WorldId world);
    // ...
private:
    Universe universe_;
    WorldId current_world_{};
    std::map<ActorId, Actor> actors_;
    std::map<WorldObjectId, WorldObject> objects_;
};

} // namespace vangers::game
```

Правило владения: `WorldState` — единственный владелец изменяемого
игрового состояния. Наружу домен отдаёт **неизменяемые view-снимки**
(`ActorView`, `WorldObjectView`, `GameSnapshot`), а не указатели на
внутренние структуры.

Доменные сервисы — не глобальные функции, а объекты, получающие зависимости
явно:

```cpp
class EconomyService {
public:
    EconomyService(WorldState &world, const content::ContentCatalog &catalog,
                   EventQueue &events);
    Result<ShopView> Buy(ActorId actor, std::string_view town,
                         std::string_view item, int count);
    Result<ShopView> Sell(ActorId actor, std::string_view town,
                          std::string_view item, int count);
    Result<void> BuyMech(ActorId actor, std::string_view town,
                         std::string_view mech);
    // ...
};

class QuestService { /* ... */ };
class CombatService { /* ... */ };
class TravelService { /* ... */ };
class SpawnService { /* ... */ };
```

`core::Shop`, `core::Inventory`, `core::Universe` и `core/*_rules` остаются
чистыми value/rule-типами; владение состоянием и вызовы правил переходят в
`WorldState` и сервисы `game`. Legacy-адаптер больше не хранит вторую копию
правил.

#### 3.7.3. Контракты и `GameSession`

```cpp
namespace vangers::game {

struct ActorView {
    ActorId id{};
    std::string name;
    std::string kind;
    WorldId world{};
    std::string town;
    Vec2i position{};
    std::optional<StationId> station;
    std::string mech;
    int credits = 0;
    bool has_unit = false;
    int armor = 0, max_armor = 0;
    int energy = 0, max_energy = 0;
    int oxygen = 0, max_oxygen = 0;
    int volume = 0, max_volume = 0;
    std::vector<core::ItemInstance> items;
};

struct WorldObjectView {
    WorldObjectId id{};
    WorldId world{};
    WorldObject::Kind kind{};
    Vec3i position{};
    int radius = 0;
    std::uint32_t revision = 0;
};

class WorldQuery {
public:
    virtual ~WorldQuery() = default;
    virtual const Universe &Universe() const = 0;
    virtual WorldId CurrentWorld() const = 0;
    virtual std::vector<ActorView> Actors() const = 0;
    virtual const ActorView *FindActor(ActorId id) const = 0;
    virtual std::vector<WorldObjectView> Objects(WorldId world) const = 0;
    virtual const ModeSnapshot &Mode() const = 0;
};

class GameCommands {
public:
    virtual ~GameCommands() = default;
    virtual Result<CommandReceipt> Apply(const GameCommand &command) = 0;
};

struct GameSnapshot {
    Tick tick{};
    TimeMs now_ms{};
    WorldId world{};
    std::optional<ActorId> local_player;
    std::vector<ActorView> actors;
    std::vector<WorldObjectView> objects;
    std::vector<NetReplicatedObjectView> net_replicated;
    ModeSnapshot mode;
};

class GameSession final : public WorldQuery, public GameCommands {
public:
    explicit GameSession(SessionDeps deps);
    void Tick(TimeMs now_ms, TimeMs dt_ms);
    std::shared_ptr<const GameSnapshot> Snapshot() const;
    Subscription Subscribe(GameEventListener &listener);
    // WorldQuery / GameCommands ...
private:
    WorldState world_;
    const content::ContentCatalog &content_;
    NetReplicatedObjects &net_replicated_;
    std::unique_ptr<ModeRuntime> mode_;
    EventDispatcher events_;
    EconomyService economy_;
    QuestService quests_;
    CombatService combat_;
    TravelService travel_;
    SpawnService spawn_;
    std::unique_ptr<SaveCodec> save_;
    std::vector<GameCommand> pending_commands_;
};

} // namespace vangers::game
```

Команды и события — типизированные variant-структуры, без «сырых» строковых
команд и без прямых указателей на legacy-объекты:

```cpp
struct MoveActor {
    ActorId actor{};
    Vec2i target{};
};
struct BuyItem {
    ActorId actor{};
    std::string town;
    std::string item;
    int count = 0;
};
struct FireWeapon {
    ActorId actor{};
    int slot = 0;
};
struct EnterTown {
    ActorId actor{};
    std::string town;
};
struct SpawnWorldObject {
    WorldId world{};
    WorldObject::Kind kind{};
    Vec3i position{};
    // ...
};

using GameCommand = std::variant<
    MoveActor, BuyItem, SellItem, BuyMech, SellMech,
    AddItem, RemoveItem, DropItem, AttachDevice, DetachDevice,
    FireWeapon, DamageActor, EnterTown, TravelWorld, SpawnWorldObject,
    DespawnWorldObject, SubmitModeIntent>;
```

События домена:

```cpp
struct CheckpointPassed {
    ActorId actor{};
    int checkpoint_index = -1;
    int passed = 0;
    int total = 0;
    Vec2i at{};
};
struct ModeFinished {
    std::string reason;
    std::string message;
    int passed = 0;
    int total = 0;
};
struct WorldChanged { WorldId from{}; WorldId to{}; };
struct TradeCompleted { ActorId actor{}; std::string town; std::string item; int count = 0; };
struct DamageApplied { ActorId target{}; ActorId source{}; int amount = 0; };

using GameEvent = std::variant<
    TickAdvanced, ActorMoved, DamageApplied, TradeCompleted,
    CheckpointPassed, ObjectSpawned, ObjectRemoved, WorldChanged,
    ModeFinished>;
```

#### 3.7.4. Реплицируемые объекты и режимы

Репликация описывается контрактом в `game`, а транспорт и wire-формат — в `net`.
Объекты `snake:checkpoint`, `snake:progress`, `control_point:marker` и т. п.
для домена/режимов — это `NetReplicatedObjectView` с типизированными
свойствами, а не `NetworkObjectRecord` из `network_object.h`.

```cpp
namespace vangers::game {

enum class PropertyType { Int, Bool, Text };
struct PropertyValue {
    std::string name;
    PropertyType type = PropertyType::Int;
    std::int64_t int_value = 0;
    bool bool_value = false;
    std::string text_value;
};

enum class VisibleTo { SameWorld, Owner, Team, Everyone };

struct NetReplicatedObjectView {
    NetReplicatedObjectId id{};
    std::string object_type;
    std::uint16_t type_version = 1;
    StationId owner{};
    WorldId world{};
    Vec2i position{};
    int radius = 0;
    std::uint32_t revision = 0;
    VisibleTo visible_to = VisibleTo::SameWorld;
    int team = -1;
    std::vector<PropertyValue> properties;

    const PropertyValue *Find(std::string_view name) const;
    std::string Text(std::string_view name, std::string fallback = {}) const;
    int Int(std::string_view name, int fallback = 0) const;
};

struct NetReplicatedCreate {
    std::string object_type;
    std::uint16_t type_version = 0;
    WorldId world{};
    Vec2i position{};
    int radius = 0;
    VisibleTo visible_to = VisibleTo::SameWorld;
    int team = -1;
    std::vector<PropertyValue> properties;
};

struct NetReplicatedUpdate {
    NetReplicatedObjectId id{};
    std::optional<Vec2i> position;
    std::optional<int> radius;
    std::optional<VisibleTo> visible_to;
    std::optional<int> team;
    std::vector<PropertyValue> properties; // частичное обновление
};

class NetReplicatedObjects {
public:
    virtual ~NetReplicatedObjects() = default;
    virtual std::vector<NetReplicatedObjectView> List(WorldId world) const = 0;
    virtual std::vector<NetReplicatedObjectView> ListAll() const = 0;
    virtual const NetReplicatedObjectView *Find(NetReplicatedObjectId id) const = 0;
    virtual Result<NetReplicatedObjectId> Create(const NetReplicatedCreate &request) = 0;
    virtual Status Update(const NetReplicatedUpdate &request) = 0;
    virtual Status Delete(NetReplicatedObjectId id) = 0;
    virtual Subscription Subscribe(NetReplicatedObjectListener &listener) = 0;
    virtual StationId LocalStation() const = 0;
    virtual WorldId LocalWorld() const = 0;
    virtual std::uint32_t NextClientSequence() = 0;
};

} // namespace vangers::game
```

Режимы (и встроенные C++, и Lua) работают через общий контракт:

```cpp
namespace vangers::game {

struct ModeViewGateway {
    virtual ~ModeViewGateway() = default;
    virtual void SetSpawn(Vec2i position) = 0;
    virtual void SetCompass(Vec2i target, WorldId world) = 0;
    virtual void ShowMessage(std::string_view text) = 0;
    virtual void Finish(std::string_view reason) = 0;
};

struct ModeContext {
    bool is_host = false;
    StationId local_station{};
    WorldId world{};
    Vec2i map_size{};
    TimeMs now_ms{};
    Vec2i local_player{};
    bool has_local_player = false;

    const content::ModeDefinition *definition = nullptr;
    WorldQuery *world = nullptr;
    NetReplicatedObjects *objects = nullptr;
    ModeViewGateway *view = nullptr;
    EventQueue *events = nullptr;
    const ModeSettingsView *settings = nullptr;
};

struct ModeSnapshot {
    std::string name;
    std::string kind; // "lua" | "checkpoint_race" | "timed_race"
    int expected_checkpoint = 0;
    int passed = 0;
    int total = 0;
    Vec2i compass_target{};
    WorldId compass_world{};
    bool finished = false;
    // presentation-поля (view) сюда не входят
};

class ModeRuntime {
public:
    virtual ~ModeRuntime() = default;
    virtual void OnStart(ModeContext &ctx) = 0;
    virtual void OnWorldEnter(ModeContext &ctx) = 0;
    virtual void OnTick(ModeContext &ctx, TimeMs dt_ms) = 0;
    virtual void OnObjectChanged(ModeContext &ctx,
                                 const NetReplicatedObjectView &object) = 0;
    virtual void OnCommand(ModeContext &ctx, const GameCommand &command) {}
    virtual void OnFinish(ModeContext &ctx, std::string_view reason) = 0;
    virtual ModeSnapshot Snapshot() const = 0;
};

// Встроенные драйверы:
class CheckpointRaceMode final : public ModeRuntime { /* ... */ };
class TimedRaceMode final : public ModeRuntime { /* ... */ };

// Lua-режим реализует тот же интерфейс поверх ScriptRuntime:
class LuaModeRuntime final : public ModeRuntime { /* ... */ };

} // namespace vangers::game
```

`ModeSnapshot` и `GameEvent` — единственный способ, которым режим сообщает
ядру о прогрессе; `ModeViewGateway` — единственный способ попросить
представление о компасе, spawn, сообщении или финише. Поля `view`
(модель, подпись, pass effect, finish message) живут в `content`-описании
режима и применяются presentation-слоем.

#### 3.7.5. Контент, определения и разделение view

```cpp
namespace vangers::content {

struct ItemDef { /* name, size, count, params, ... */ };
struct MechDef { /* name, model, stats, price, ... */ };
struct WorldDef { std::string name; int x_power = 0; int y_power = 0; };
struct TownDef { /* name, world, kind, x, y, trades, ... */ };
struct PassageDef { /* from, to, x, y */ };
struct ModelDef { std::string name; int model_id = 0; };
struct BulletDef { std::string name; int bullet_id = 0; };
struct EffectDef { std::string name; int effect_id = -1; };

struct PropertySchemaDef {
    std::string name;
    PropertyType type = PropertyType::Int;
    std::int64_t min_value = 0;
    std::int64_t max_value = 0;
    int max_text_bytes = 0;
    bool required = false;
};

struct ObjectTypeDef {
    std::string name;
    std::uint16_t version = 1;
    VisibleTo visible_to = VisibleTo::SameWorld;
    std::vector<PropertySchemaDef> properties;
};

struct ModeDefinition {
    std::string name;
    std::uint16_t version = 1;
    std::string kind; // "lua", "checkpoint_race", "timed_race"
    std::vector<ModeSlotDef> slots;
    std::vector<AccessRuleDef> access;
    std::vector<SettingDef> settings;
    std::string checkpoint_field = "expected";
    // правила и контракт, но не отрисовка
};

struct PassEffectDef {
    std::string sound = "success";
    int light_radius = 40;
    int light_intensity = 32;
    int deform_count = 5;
    int deform_radius = 40;
};

struct FinishViewDef {
    std::string message;
    std::string action = "network_end";
};

struct ModePresentationDef {
    std::string title;
    std::string checkpoint_model;
    int checkpoint_scale_percent = 100;
    std::string label_prefix = "#";
    std::string start_message;
    PassEffectDef pass_effect;
    FinishViewDef finish;
};

class ContentCatalog {
public:
    const std::vector<ItemDef> &Items() const;
    const ItemDef *FindItem(std::string_view name) const;
    const MechDef *FindMech(std::string_view name) const;
    const WorldDef *FindWorld(std::string_view name) const;
    const TownDef *FindTown(std::string_view name) const;
    const PassageDef *FindPassage(std::string_view from, std::string_view to) const;
    const ObjectTypeDef *FindObjectType(std::string_view name) const;
    const ModeDefinition *FindMode(std::string_view name) const;
    const ModePresentationDef *FindModePresentation(std::string_view name) const;
    // ...
};

class ContentLoader {
public:
    Status LoadLegacyDirectory(const std::filesystem::path &data_root);
    Status LoadModContent(const mods::CompiledModSet &mods);
    Result<std::shared_ptr<const ContentCatalog>> Seal() &&;
};

} // namespace vangers::content
```

`GameModeDefinition`/`GameModeView` из `script/game_mode.h` разделяются:
`ModeDefinition` — правила, слоты, `access`, `settings`, `kind`;
`ModePresentationDef` — `view` (модель, подпись, масштаб, стартовое
сообщение, pass effect, finish). Это убирает смешение правил и
представления, из-за которого `hobj.cpp` сейчас знает о presentation-полях.

#### 3.7.6. Lua, моды и контракты скриптов

```cpp
namespace vangers::script {

struct ScriptDependencies {
    game::WorldQuery *world = nullptr;
    game::GameCommands *commands = nullptr;
    game::NetReplicatedObjects *objects = nullptr;
    const content::ContentCatalog *content = nullptr;

    presentation::EffectsGateway *effects = nullptr;
    presentation::AudioGateway *audio = nullptr;
    presentation::PresentationGateway *ui = nullptr;
    game::ModeViewGateway *mode = nullptr;

    SaveGateway *save = nullptr;
    ScriptEventBus *events = nullptr;
};

class ScriptRuntime {
public:
    explicit ScriptRuntime(ScriptDependencies deps);
    Status Initialize(const mods::CompiledModSet &mods);
    void PreTick(Tick tick, TimeMs now_ms);
    void PostTick(const game::GameSnapshot &snapshot);
    void OnGameEvent(const game::GameEvent &event);
    void Shutdown();
    // ...
private:
    ScriptEngine engine_;      // Lua VM, песочница, лимиты, RNG, save
    ScriptDependencies deps_;
};
}

namespace vangers::script::api {
// Каждый фасад регистрирует своё пространство имён и не включает legacy:
void PushWorldApi(lua_State *L, ScriptDependencies &deps);
void PushContentApi(lua_State *L, ScriptDependencies &deps);
void PushObjectsApi(lua_State *L, ScriptDependencies &deps);
void PushModeApi(lua_State *L, ScriptDependencies &deps);
void PushFxApi(lua_State *L, ScriptDependencies &deps);
void PushAudioApi(lua_State *L, ScriptDependencies &deps);
void PushUiApi(lua_State *L, ScriptDependencies &deps);
void PushSaveApi(lua_State *L, ScriptDependencies &deps);
}
```

Модовая часть остаётся данными и компиляцией:

```cpp
namespace vangers::mods {
struct CompiledModSet {
    std::vector<ModPackage> packages;
    CompiledModSchemaMap schemas;
    CompiledModBehaviorMap behaviors;
    ModHashSet hashes;
};
class ModHost {
public:
    Result<CompiledModSet> Load(const std::filesystem::path &root,
                                const std::filesystem::path &data_root);
    // validate/schema dump/hash/CLI остаются здесь же
};
}
```

`LiveScriptSession` расщепляется на `script::ScriptRuntime` (VM и
планирование) и `script::api::*` (фасады). Старые `Live*Sink`-интерфейсы
становятся контрактами `game`/`presentation` (`GameCommands`,
`NetReplicatedObjects`, `ModeViewGateway`, `EffectsGateway`, `AudioGateway`); тонкий
адаптер, который их связывает, живёт в `app`/`legacy`.

#### 3.7.7. Сеть и репликация

```cpp
namespace vangers::net {

// Wire/store-типы остаются внутренними для net и не попадают в game/api.
struct NetworkObjectRecord { /* id, type, position, owner, world, properties... */ };
struct NetworkObjectCreateRequest { /* ... */ };
struct NetworkObjectUpdateRequest { /* ... */ };

class ProtocolCodec {
public:
    static std::vector<std::uint8_t> Encode(const NetworkObjectRecord &record);
    static Result<NetworkObjectRecord> Decode(std::span<const std::uint8_t> data);
};

class NetReplicatedObjectStore {
public:
    void Apply(NetReplicatedRecord record);
    void Remove(NetReplicatedObjectId id);
    std::vector<NetworkObjectRecord> Snapshot(WorldId world) const;
    const NetworkObjectRecord *Find(NetReplicatedObjectId id) const;
    std::vector<NetworkObjectRecord> SnapshotAll() const;
    // события created/updated/removed
};

class TransportSession {
public:
    virtual ~TransportSession() = default;
    virtual Status Connect(const ServerEndpoint &endpoint) = 0;
    virtual void Poll(TransportEvents &events) = 0;
    virtual Status Send(std::span<const std::uint8_t> packet) = 0;
    virtual void Disconnect() = 0;
};

class NetReplicationSession final : public game::NetReplicatedObjects {
public:
    NetReplicationSession(TransportSession &transport, ProtocolCodec &codec,
                          NetReplicatedObjectStore &store, /* ... */);
    // реализация game::NetReplicatedObjects:
    // List/Find/Create/Update/Delete/Subscribe/LocalStation/LocalWorld
    // конвертирует NetworkObjectRecord <-> game::NetReplicatedObjectView
};

class LocalNetReplicatedObjects final : public game::NetReplicatedObjects {
    // in-memory реализация для headless-тестов и одиночной игры
};

} // namespace vangers::net
```

`NetReplicatedObjectStore` больше не глобальный объект: им владеет
`NetReplicationSession`/`AppContext`. `NetworkObjectWorldQuant` и
`ScriptedWorldObject` не входят в `net`; их заменяет presentation-слой.

#### 3.7.8. Представление и приложение

```cpp
namespace vangers::presentation {

struct WorldView {
    std::vector<RenderedObject> objects; // модель, подпись, позиция, z, scale
    std::vector<RenderedActor> actors;
    std::optional<CompassView> compass;
    std::vector<WorldMessageView> messages;
};

class WorldPresenter {
public:
    void Apply(const game::GameSnapshot &snapshot,
               std::span<const game::GameEvent> events);
    void Render(engine::Renderer &renderer);
private:
    WorldView view_;
    LabelRenderer labels_;
    // кэш descriptors по NetReplicatedObjectId, fallback label = id
};

class UiController { /* экраны/меню/магазин/инвентарь/диалоги */ };
class InputController { /* platform input -> PlayerIntent / UiIntent */ };

class EffectsGateway {
public:
    virtual ~EffectsGateway() = default;
    virtual void Apply(const EffectRequest &request) = 0;
};
class AudioGateway {
public:
    virtual ~AudioGateway() = default;
    virtual void Apply(const AudioRequest &request) = 0;
};
class Presentation final : public game::ModeViewGateway {
public:
    void Apply(const game::GameSnapshot &snapshot,
               std::span<const game::GameEvent> events);
    void HandleInput(const PlatformEvent &event, game::CommandQueue &commands);
    EffectsGateway &Effects();
    AudioGateway &Audio();
    PresentationGateway &Ui();
    // ModeViewGateway: SetSpawn / SetCompass / ShowMessage / Finish
};
}

namespace vangers::app {

class AppContext {
public:
    static Result<AppContext> Create(const AppOptions &options);
    int Run();
private:
    std::shared_ptr<const content::ContentCatalog> content_;
    std::unique_ptr<game::GameSession> game_;
    std::unique_ptr<presentation::Presentation> presentation_;
    std::unique_ptr<script::ScriptRuntime> script_;
    std::unique_ptr<net::NetReplicationSession> net_;
    std::unique_ptr<mods::ModHost> mods_;
    std::unique_ptr<SaveCoordinator> save_;
    AppStateMachine states_;
};

}
```

`AppContext` — единственное место, где создаются и связываются все сервисы.
`GameApplication`/`AppStateMachine` управляют переходами
`Menu → Lobby/Loading → World/Escave → Finish`; legacy RTO-экраны на время
миграции оборачиваются presentation-адаптерами.

#### 3.7.9. Владение и жизненный цикл

| Объект | Владелец | Время жизни | Мутабельность |
| --- | --- | --- | --- |
| `ContentCatalog` | `AppContext` (`shared_ptr<const>`) | процесс/сессия | только чтение после `Seal()` |
| `ModHost` / `CompiledModSet` | `AppContext` | загрузка/перезагрузка модов | результат компиляции неизменяем |
| `ScriptRuntime` | `AppContext` | сессия/процесс | VM и подписки; домен через контракты |
| `NetReplicationSession` / `NetReplicatedObjectStore` | `AppContext`/сетевая сессия | подключение | записи меняются событиями relay/клиента |
| `GameSession` / `WorldState` | `AppContext`/`SessionCoordinator` | одна игровая сессия | мутации через команды/`Tick` |
| `ModeRuntime` | `GameSession` | активный режим | состояние режима; view — в presentation |
| `GameSnapshot` | создаётся `GameSession`, передаётся `shared_ptr<const>` | до следующего тика | только чтение |
| `Presentation` / `WorldPresenter` | `AppContext` | сессия/процесс | view state и кэши; не владеет доменом |
| `SaveCoordinator` | `AppContext` | процесс | собирает DTO и пишет файлы |

Все вызовы VM, домена, presentation и network-адаптера выполняются на
игровом потоке; фоновые операции транспорта маршалятся событиями в
`Poll`.

#### 3.7.10. Соответствие текущих типов целевым

| Сейчас | Целевой тип / модуль |
| --- | --- |
| `core::ActorState` | `game::Actor` (состояние) + `game::ActorView` (снимок) |
| `core::Universe`, `core::Shop`, `core::Inventory` | `game::Universe`, `game::economy::ShopState`, `game::InventoryState`; правила остаются в `core`/`game::rules` |
| `uvsVanger`, `uvsWorld`, `uvsEscave`, `uvsShop` | временно `legacy`-адаптеры; состояние переносится в `game::Actor`/`WorldState`/`ShopState` |
| `GameData` | `content::ContentCatalog` + `content::ContentLoader` |
| `TypeRegistry`, `GameModeRegistry`, `GameModeDefinition`, `GameModeView` | `content::ObjectTypeRegistry`, `content::ModeRegistry`, `content::ModeDefinition`, `content::ModePresentationDef` |
| `NetworkObjectRecord` / `LiveNetworkObject` | `net` wire/store-типы + `game::NetReplicatedObjectView` (контракт) |
| глобальный `network_object_store` | внедряемый `net::NetReplicatedObjectStore` |
| `GameModeRuntimeContext` | `game::ModeContext` |
| `GameModeObjectBackend` | `game::NetReplicatedObjects` |
| `GameModeRuntime` (C++) | `game::ModeRuntime` + `game::CheckpointRaceMode`/`TimedRaceMode` |
| `GameModePassEvent`, `GameModeFinishEvent` | `game::GameEvent` / `ModeViewGateway` + `ModePresentationDef` |
| `LiveCommand`, `LiveCommandSink` | `game::GameCommand`, `game::GameCommands` |
| `LiveScriptSession` | `script::ScriptRuntime` + `script::api::*` + `game::ModeRuntime` для Lua-режима |
| `LiveEffectSink`, `LiveAudioSink`, `LiveModeSink` | `presentation::EffectsGateway`, `presentation::AudioGateway`, `game::ModeViewGateway` |
| `LiveNetworkSink` | `game::NetReplicatedObjects` (+ `net::NetReplicationSession`) |
| `LivePhysicalSink` | `game::SpawnService` / `presentation::WorldPresenter` (по типу объекта) |
| `HeadlessWorld` | `game::HeadlessSession` (тестовый адаптер `WorldQuery`/`GameCommands`) |
| `NetworkObjectWorldQuant`, `ScriptedWorldObject` | `presentation::WorldPresenter` / `NetReplicatedObjectPresenter` |
| `GameQuantRTO`, `GameQuantReturnValue` | `app::GameApplication` / `app::AppStateMachine` |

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
| 5 | Привести контент, Lua и моды к контрактам | `script/*`, `game_data`, `live_bridge`, `network_game_mode_runtime` | `vangers_mods` независим от legacy; `mod_api_ci` и golden-хеши зелёные |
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
  `NetReplicatedObjects`, `ContentCatalog`, `PresentationGateway`, `ModeViewIntent`,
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
- [ ] **ARCH-21. Вынести отрисовку NetReplicated-объектов из сети.**
  `network_object_world.cpp` и создание `ScriptedWorldObject` перенести в
  `presentation/world`: рендер модели, масштаба, подписи и z — представление;
  сеть отдаёт только записи store/события.
- [ ] **ARCH-22. Вынести режимы из `network.cpp` и `hobj.cpp`.**
  `network_game_mode_runtime.*`, `LiveGameModeBridge`, `CheckLuaModePass`,
  `NetworkGameMode*` API и применение pass effect/компаса/finish перенести в
  `game/modes` + `presentation`:
  - режим работает через `NetReplicatedObjects` и `WorldQuery`;
  - view-intents (`set_compass`, `set_spawn`, `show_message`, `finish`,
    pass effect) уходят в `ModeViewIntent`/presentation;
  - `hobj.cpp`/`mechos.cpp` перестают знать о `NetworkGameMode*`.
- [ ] **ARCH-23. Убрать `NetworkON`/`GlobalStationID`/`send_player_body` из
  юнитов** на уровне швов: ввести адаптер/контракт, через который симуляция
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
   коллизии/террейн — в `engine` контракты; отрисовка/частицы/звук — в
   `presentation`.
5. **ARCH-34. Мировые объекты и переходы.** `units/hobj.cpp`, `items.cpp`,
   `sensor.cpp`, `moveland.cpp`, `track.cpp`: объекты/пули/предметы/сенсоры/
   триггеры → `game/objects`; переходы/приказы/телеконтракты →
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
  `EffectsGateway`, `AudioGateway`, `ModeViewIntent` в `presentation/effects`,
  `presentation/audio`, `presentation/world`. Убрать вызовы `MapD.CreateLight`,
  `EffD.CreateDeform`, `SOUND_SUCCESS`, `aOutText32clip`, `XGR_*` из `game`-
  модулей; подписи/модели/масштабы NetReplicated-объектов вычисляются в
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
    контрактом.
- [ ] **ARCH-51. Тонкий `live_bridge`.** Разбить `uvs/live_bridge.cpp` на
  адаптеры (`GameSnapshot`-поставщик, исполнитель команд, content-apply,
  presentation-gateway/listener-интерфейсы, save/load); после этапа 3 от него остаётся только
  связывание контрактов.
- [ ] **ARCH-52. Единый контракт режимов.** Убрать ветки `IsLuaMode` из сети и
  представления; C++-драйверы и Lua-режимы работают через один `ModeRuntime` и
  `NetReplicatedObjects`. `headless_world` становится тестовым/эталонным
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

## 5. Примеры переноса текущего кода

Примеры показывают не только «куда положить файл», но и как меняется поток
управления: legacy-глобалы заменяются явными входами/выходами, а прямые
вызовы отрисовки/сети выносятся из логики в адаптеры.

### 5.1. Взятие чекпоинта и pass effect

**Сейчас.** `CheckLuaModePass` в `src/network.cpp` читает
`network_object_store`, сравнивает NetReplicated progress и складывает точку
эффекта в глобальный `live_game_mode_bridge`:

```cpp
// src/network.cpp
bool CheckLuaModePass(const GameModeDefinition &mode, int x, int y) {
    const LuaModeProgressSnapshot snapshot = QueryLuaModeProgress(mode, GlobalStationID);
    if (!snapshot.state.has_progress) { ... return false; }
    int passed = snapshot.state.passed;
    if (passed <= live_game_mode_bridge.last_passed) return false;
    ...
    live_game_mode_bridge.pass_effect_valid = true;
    live_game_mode_bridge.pass_effect_x = x;
    live_game_mode_bridge.pass_effect_y = y;
    return true;
}
```

А `src/units/hobj.cpp` одновременно обновляет статистику, шлёт `player_body`
и вызывает звук/свет/деформацию:

```cpp
if (NetworkON && Gamer != nullptr &&
    NetworkGameModeCheckPass(Gamer->pos_x, Gamer->pos_y)) {
    UsedCheckNum = NetworkGameModePassedCheckpointCount();
    NetStatisticUpdate(NET_STATISTICS_CHECKPOINT);
    send_player_body(my_player_body);
    int effect_x = target == 1 ? target_x : Gamer->pos_x;
    int effect_y = target == 1 ? target_y : Gamer->pos_y;
    NetworkGameModeConsumePassPoint(&effect_x, &effect_y);
    const GameModeView *presentation = NetworkGameModeView();
    const GameModePassEffect *pass_effect =
        presentation != nullptr ? &presentation->pass_effect : nullptr;
    if (pass_effect == nullptr || pass_effect->sound == "success")
        SOUND_SUCCESS();
    if (light_radius > 0)
        MapD.CreateLight(effect_x, effect_y, 255, light_radius,
                         light_intensity, LIGHT_TYPE::STATIONARY);
    for (int i = 0; i < deform_count; ++i)
        EffD.CreateDeform(/* ... */, DEFORM_ALL, PASSING_WAVE_PROCESS);
}
```

**Станет.** Обнаружение прохождения — часть `ModeRuntime`; событие идёт в
`GameEvent`, а визуальный эффект применяет presentation по дескриптору
`ModePresentationDef::pass_effect`:

```cpp
// game/modes/lua_mode_runtime.cpp
void LuaModeRuntime::OnObjectChanged(ModeContext &ctx,
                                     const NetReplicatedObjectView &object) {
    const auto progress = ReadProgress(ctx, ctx.local_station);
    if (!progress.has_progress || progress.passed <= last_passed_) return;
    const auto checkpoint = FindCheckpoint(ctx, last_passed_);
    ctx.events->Publish(CheckpointPassed{
        .actor = ctx.local_actor,
        .checkpoint_index = last_passed_,
        .passed = progress.passed,
        .total = progress.total,
        .at = checkpoint ? checkpoint->position : Vec2i{ctx.local_player},
    });
    last_passed_ = progress.passed;
}

// presentation/world/pass_effect_presenter.cpp
void PassEffectPresenter::Apply(const GameEvent &event,
                                const content::ModePresentationDef &view) {
    const auto *passed = std::get_if<CheckpointPassed>(&event);
    if (passed == nullptr) return;
    const auto &fx = view.pass_effect;
    if (fx.sound == "success") audio_.PlaySuccess();
    if (fx.light_radius > 0)
        effects_.CreateLight(passed->at, fx.light_radius, fx.light_intensity);
    for (int i = 0; i < fx.deform_count; ++i)
        effects_.CreateDeformAround(passed->at, fx.deform_radius);
}
```

На переходном этапе `audio_.PlaySuccess()`/`effects_.CreateLight` внутри
`presentation/legacy` вызывают существующие `SOUND_SUCCESS`, `MapD.CreateLight`
и `EffD.CreateDeform`. `hobj.cpp` больше не знает о режимах и эффектах: он
передаёт позицию локального игрока в `GameSession`, а `WorldPresenter`
применяет `GameEvent`/`ModeViewGateway`.

### 5.2. Модель и подпись NetReplicated-объекта (чекпоинты `snake`)

**Сейчас.** `network_object_world.cpp::NetworkObjectWorldQuant` читает
snapshot глобального `network_object_store`, `Describe` достаёт свойства и
вызывает `ScriptedWorldSpawn`; `ScriptedWorldObject::DrawQuant` рисует
подпись через legacy `aOutText32clip`:

```cpp
// src/network_object_world.cpp
description.z = static_cast<int>(FieldInt(record, "z", 128));
description.scale_percent = static_cast<int>(FieldInt(record, "scale_percent", 100));
description.model = FieldText(record, "model");
description.label = FieldText(record, "label");
if (description.label.empty()) description.label = std::to_string(record.id.index);
...
vangers::uvs::ScriptedWorldSpawn(request, &error);
```

```cpp
// src/units/scripted_world_object.cpp
void ScriptedWorldObject::DrawQuant(void) override {
    draw();
    if (Visibility == VISIBLE) DrawLabel();
}
void ScriptedWorldObject::DrawLabel(void) const {
    if (label.empty()) return;
    DrawLabelText(label, R_scr.x + 8, R_scr.y - 28);
}
```

**Станет.** Сеть отдаёт `NetReplicatedObjectView` и события, а модель/подпись/
масштаб/z вычисляет и рисует presentation:

```cpp
// presentation/world/net_replicated_object_presenter.cpp
RenderedObjectDescriptor Describe(const game::NetReplicatedObjectView &object) {
    RenderedObjectDescriptor d;
    d.model = object.Text("model");
    d.label = object.Text("label");
    if (d.label.empty()) d.label = std::to_string(object.id);
    d.position = object.position;
    d.z = object.Int("z", 128);
    d.scale_percent = object.Int("scale_percent", 100);
    return d;
}

void NetReplicatedObjectPresenter::OnObjectChanged(
    const game::NetReplicatedObjectView &object) {
    descriptors_[object.id] = Describe(object);
    view_dirty_ = true;
}
```

`WorldPresenter::Render` рисует модель и подпись через `engine::Renderer` и
`LabelRenderer` (перенос текущего clipping/шрифта `DrawLabelText`).
`ScriptedWorldObject` и `NetworkObjectWorldQuant` остаются только в
`legacy`-адаптере на время перехода и затем удаляются; `net` больше не
включает `units/scripted_world_object.h`.

### 5.3. Торговля и магазин

**Сейчас.** Команда Lua проходит длинную цепочку через глобальные
legacy-объекты:

```text
ctx.world.command.trade.buy(...)
  -> LiveScriptSession (очередь LiveCommand)
  -> UvsLiveCommandSink::Apply()            [uvs/live_bridge.cpp]
  -> vangers::uvs::BuyFromShop()            [uvs/live_trade.cpp + live_commands.cpp]
  -> uvsVanger / uvsShop / ActD             [legacy-глобалы]
```

Снимок магазина для Lua собирается там же, `CollectShop()` в
`live_bridge.cpp` читает `ActD`/`uvsShop`; те же правила магазина частично
дублируются в `uvs/univang.cpp` и `core/shop.h`.

**Станет.** `LiveScriptSession` только ставит типизированную команду и
получает снимок; правила и состояние магазина — в `game`:

```cpp
// script/api/trade_api.cpp
static int LuaBuy(lua_State *L) {
    auto &deps = *static_cast<ScriptDependencies *>(lua_touserdata(L, lua_upvalueindex(1)));
    const BuyItem command{
        .actor = game::ActorId(luaL_checkinteger(L, 1)),
        .town = luaL_checkstring(L, 2),
        .item = luaL_checkstring(L, 3),
        .count = static_cast<int>(luaL_checkinteger(L, 4)),
    };
    const auto result = deps.commands->Apply(game::GameCommand{command});
    return PushCommandResult(L, result);
}
```

```cpp
// game/economy/economy_service.cpp
Result<CommandReceipt> EconomyService::Buy(ActorId actor_id, std::string_view town,
                                           std::string_view item, int count) {
    Actor *actor = world_.FindActor(actor_id);
    ShopState *shop = world_.FindShop(town);
    if (actor == nullptr || shop == nullptr) return InvalidTarget();
    const ItemDef *def = catalog_.FindItem(item);
    if (def == nullptr) return UnknownItem(item);

    auto result = shop->shop.Buy(item, count, &actor->credits,
                                 &actor->inventory.counts, &error); // core::Shop
    if (!result) return {Status::Error("trade_rejected", error)};
    events_.Publish(TradeCompleted{actor_id, std::string(town), std::string(item), count});
    return CommandReceipt{};
}
```

`LiveBridge`/адаптер на время миграции конвертирует `uvsShop`/`uvsVanger` в
`WorldState`/`ShopState` и обратно (либо предоставляет реализацию контракта над
legacy), но правила уже вызывает `EconomyService`. `uvsLiveShopListRows` и
`uvsLiveShopPriceLines` переезжают в `presentation/ui/shop_formatter.*` и
форматируют `ShopViewModel` из `GameSnapshot`, а не читают `ActD`.

### 5.4. `GameData` → `ContentCatalog` + загрузчики

**Сейчас.** `script/live_session.h` хранит `GameData data_` и отдаёт
изменяемую ссылку `Data()`; `game_data.cpp` одновременно грузит `.prm`,
хранит определения, принимает `LoadContentPacks`, держит `TypeRegistry` и
`GameModeRegistry`:

```cpp
class GameData {
public:
    bool LoadDirectory(const std::string &directory, std::string *error = nullptr);
    bool LoadContentPacks(const std::string &mods_directory, ...);
    bool RegisterType(const TypeRecord &record, ...);
    const TypeRegistry &Types() const noexcept;
    const GameModeRegistry &GameModes() const noexcept;
    // ...
};
class LiveScriptSession {
    GameData &Data() noexcept { return data_; }
    // ...
    GameData data_;
};
```

**Станет.** Каталог контента неизменяем после сборки; загрузчики пишут в
него, а `mods` отвечает за схему/поведение модов:

```cpp
// app/bootstrap_content.cpp
auto catalog = content::ContentLoader{}
    .LoadLegacyDirectory(data_root)
    .LoadModContent(compiled_mods)
    .Seal();
if (!catalog.ok()) return catalog.status();

auto deps = script::ScriptDependencies{
    .world = game.get(),
    .commands = game.get(),
    .objects = net ? static_cast<game::NetReplicatedObjects *>(net.get())
                   : static_cast<game::NetReplicatedObjects *>(local_objects.get()),
    .content = catalog.value().get(),
    .effects = presentation->Effects(),
    .audio = presentation->Audio(),
    .ui = presentation->Ui(),
    .mode = presentation.get(),
    .save = save.get(),
};
auto script = std::make_unique<script::ScriptRuntime>(deps);
mods::ModHost mod_host;
// LoadDirectory/LoadContentPacks/RegisterType разбиты:
//   mods::ModHost -> CompiledModSet (manifest/schema/behavior/hash)
//   content::ContentLoader -> ContentCatalog (без Lua VM)
```

`GameData::FindItem/FindMech/FindWorld` становятся `ContentCatalog::Find*`;
`BuildLocalNetworkObjectTypes` читает `ContentCatalog::ObjectTypes()`;
`LiveScriptSession::Data()` удаляется, а `vangers.content.data`/`ctx.content`
работают через `script::api::ContentApi` над `deps.content`.

### 5.5. `LiveScriptSession` и `live_bridge`: от `Live*Sink` к контрактам

**Сейчас.** `LiveScriptSession` имеет отдельные setter'ы под каждый `Live*Sink`, а
`live_bridge.cpp` реализует их все в одном файле и ходит в legacy-глобалы:

```cpp
// uvs/live_bridge.cpp
session->SetCommandSink(&command_sink);
session->SetEffectSink(&game_effect_sink);
session->SetAudioSink(&game_audio_sink);
session->SetPhysicalSink(&game_physical_sink);
session->SetNetworkSink(&live_network_bridge);
session->SetModeSink(&live_game_mode_bridge);
session->SetActors(CollectActors());
session->SetShop(CollectShop());
uvsLiveScriptingTick(tick);
```

```cpp
// uvs/live_bridge.cpp — один из UI-хелперов, которые сейчас живут рядом с логикой
bool uvsLiveShopListRows(const std::string &mode,
                         const std::vector<uvsLiveShopListEntry> &entries,
                         std::vector<uvsLiveShopListRow> *rows) { /* ... */ }
```

**Станет.** `ScriptRuntime` получает агрегат контрактов; каждый `ctx`-неймспейс
реализован отдельным адаптером `script/api/*`, а legacy-bridge становится
тонким связывающим слоем:

```cpp
// script/runtime/script_runtime.cpp
void ScriptRuntime::PostTick(const game::GameSnapshot &snapshot) {
    EmitSnapshot(snapshot);              // ctx.world видит read-only снимок
    DispatchEvents();                    // ctx.events
    DrainCommandIntents(*deps_.commands); // ctx.world.command.*
    DrainObjectIntents(*deps_.objects);   // ctx.net.objects.*
    DrainEffectIntents(*deps_.effects);   // ctx.fx -> bounded queue
    DrainAudioIntents(*deps_.audio);      // ctx.audio
}

// presentation/ui/shop_formatter.cpp
ShopViewModel FormatShop(const game::ShopView &shop) { /* бывший uvsLiveShopListRows */ }
```

`script/live_session.cpp` расщепляется на `script/runtime/*` (VM, события,
таймеры, RNG, save, очереди) и `script/api/*` (`world`, `content`, `objects`,
`mode`, `fx`, `audio`, `ui`). `live_bridge.cpp` временно остаётся в
`app/legacy/uvs_bridge.cpp` и постепенно сводится к конвертации
`uvsVanger`↔`Actor` и передаче данных в контракты.

### 5.6. Игровой цикл, RTO и `NetworkON`

**Сейчас.** `road.cpp` (RTO-объекты) управляет переходами через
`GameQuantReturnValue`, а `hobj.cpp`/`mechos.cpp` проверяют `NetworkON` и
`GlobalStationID` прямо в симуляции:

```cpp
// road.cpp
struct GameQuantRTO: BaseRTO {
    int Quant(void) override {
        // ... ActD.Quant / GameObjectDispatcher / network ...
        return GameQuantReturnValue;
    }
};

// units/mechos.cpp
if (NetworkON) {
    NetStatisticUpdate(NET_STATISTICS_DEATH);
    send_player_body(my_player_body);
}
```

**Станет.** `AppContext`/`GameApplication` задаёт явный порядок тиков, а
сетевые факты приходят в домен через `ModeContext`/`StationId` и события:

```cpp
// app/game_application.cpp
int GameApplication::Run() {
    while (!quit_) {
        input_.Poll();
        net_->Poll(transport_events_);

        const TimeMs now = clock_.NowMs();
        const TimeMs dt = clock_.DeltaMs();

        script_->PreTick(++tick_, now);
        game_->Tick(now, dt);
        const auto snapshot = game_->Snapshot();
        script_->PostTick(*snapshot);

        auto events = game_->DrainEvents();
        presentation_->Apply(*snapshot, events);
        presentation_->Render();
    }
    return 0;
}
```

`GameQuantReturnValue`/RTO заменяются `AppStateMachine` (`Menu`, `Loading`,
`Escave`, `World`, `Finish`); переходы инициируют доменные события или
UI-интенты, а legacy-экраны подключаются как presentation-адаптеры.
`NetworkON`, `GlobalStationID`, `send_player_body` остаются только внутри
`net`/`legacy`-адаптера; `game` оперирует `StationId`, `is_host` и
событиями. Смерть/статистика/респавн публикуют `GameEvent`, который
сетевой адаптер превращает в отправку `player_body`.

### 5.7. C++-режимы и Lua-режимы: единый `ModeRuntime`

**Сейчас.** В `network.cpp` живут два параллельных пути: глобальный
`game_mode_runtime` (`GameModeRuntime` с `GameModeObjectBackend`) и
Lua-ветка с `live_game_mode_bridge`/`CheckLuaModePass`/`IsLuaMode`;
`hobj.cpp` вызывает статические `NetworkGameMode*` и сам применяет
presentation:

```cpp
// network.cpp
NetworkGameModeBackend network_game_mode_backend;
vangers::network::GameModeRuntime game_mode_runtime;
...
bool NetworkGameModeCheckPass(int x, int y) {
    const GameModeDefinition *mode = ModeForActiveConfig();
    if (IsLuaMode(mode)) {
        return CheckLuaModePass(*mode, x, y);
    }
    return game_mode_runtime.CheckPass(network_game_mode_backend, context, x, y);
}
```

**Станет.** `GameSession` владеет одним `ModeRuntime`, выбранным фабрикой
по `ModeDefinition::kind`; оба варианта работают с `NetReplicatedObjects` и
`ModeContext`:

```cpp
// game/session/mode_factory.cpp
std::unique_ptr<ModeRuntime> CreateModeRuntime(
    const content::ModeDefinition &definition, ModeDeps deps) {
    if (definition.kind == "lua")
        return std::make_unique<LuaModeRuntime>(definition, deps.script, deps.mods);
    if (definition.kind == "checkpoint_race")
        return std::make_unique<CheckpointRaceMode>(definition, deps);
    if (definition.kind == "timed_race")
        return std::make_unique<TimedRaceMode>(definition, deps);
    return std::make_unique<NoopModeRuntime>();
}

// game/session/game_session.cpp
void GameSession::Tick(TimeMs now_ms, TimeMs dt_ms) {
    world_.Advance(now_ms, dt_ms);
    if (mode_) {
        ModeContext ctx = MakeModeContext(now_ms);
        mode_->OnTick(ctx, dt_ms);
    }
    RefreshSnapshot();
}
```

`CheckpointRaceMode`/`TimedRaceMode` переносятся из
`network_game_mode_runtime.*` на `game::ModeContext`/`NetReplicatedObjects`;
`LuaModeRuntime` вызывает хуки поведения через `script::ScriptRuntime` и
использует тот же контракт. `GameModePassEvent`/`GameModeFinishEvent` заменяются
`GameEvent`/`ModeViewGateway`, ветки `IsLuaMode` исчезают из `net` и
`presentation`.

### 5.8. Сохранение и загрузка

**Сейчас.** Сохранение складывается из legacy-вызовов и сырых структур:

```cpp
// road.cpp / uvs/univang.cpp / live_bridge.cpp
GeneralSystemSave(out);            // legacy-структуры
uvsLiveScriptingSave(out);         // VLS1/VRS1/VTS1
// LiveScriptSession::SaveScriptState / HeadlessWorld::Save — отдельные форматы
```

**Станет.** `app::SaveCoordinator` собирает версионированные DTO от
домена, скриптов и репликации; адаптеры читают старые версии:

```cpp
struct GameSaveDto {
    int version = 1;
    game::Tick tick{};
    game::TimeMs now_ms{};
    WorldStateDto world;
    ModeSaveDto mode;
};

struct SaveBundle {
    GameSaveDto game;
    script::SaveStateDto script;
    net::NetReplicatedSaveDto net_replicated;
};

class SaveCoordinator {
public:
    Status Save(const SaveBundle &bundle, const std::filesystem::path &path);
    Result<SaveBundle> Load(const std::filesystem::path &path);
    // внутри: выбор кодека по версии + миграция старых форматов
};
```

`GeneralSystemSave/Load` и `uvsLiveScriptingSave/Load` на период миграции
становятся кодеком legacy-версии внутри `SaveCoordinator`, а не частью
`GameSession`/`net`.

---

## 6. Карта переносов: что откуда куда

### 6.1. Игровой цикл, мир и юниты

| Сейчас | Куда | Что переносим | Что оставляем/удаляем |
| --- | --- | --- | --- |
| `src/road.cpp` | `src/app/*` | цикл, RTO-переходы, загрузка/сохранение, меню-решения, инициализация подсистем | точка входа и сборка `AppContext`; legacy-экраны — через presentation |
| `src/runtime.h` | `src/app/state_machine.*` | описание состояний/таймеров | RTO-глобалы удаляются после замены переходами |
| `src/uvs/univang.cpp` — данные | `src/content/loaders/*`, `src/game/world/*` | разбор миров/городов/переходов/цен, Universe/Worlds/Towns/Passages | чтение файлов остаётся в content-loader'е |
| `src/uvs/univang.cpp` — правила | `src/game/economy`, `quests`, `actors`, `world` | торговля, магазин, квесты, рейтинг, vanger-логика, переходы | UI/диалоги/тексты — в presentation |
| `src/uvs/univang.cpp` — UI | `src/presentation/ui`, `hud` | экраны, диалоги, подсказки, отрисовка | прямые вызовы ActInt из логики удаляются |
| `src/units/mechos.cpp` — логика | `src/game/actors`, `combat`, `world` | состояние меха/актёра, движение, устройства, оружие, урон, ресурсы, смерть/респавн | физические запросы — через `engine` контракты |
| `src/units/mechos.cpp` — представление | `src/presentation/world`, `effects`, `audio` | отрисовка меха, частицы, звук, подписи, HUD-подсказки | — |
| `src/units/hobj.cpp` — симуляция | `src/game/objects`, `session`, `world` | реестр/диспетчер объектов, quant, статические объекты, пули, сенсоры | сортировка/проекция/отрисовка — в presentation |
| `src/units/hobj.cpp` — сеть/режимы | `src/net/replication`, `game/modes`, `presentation` | `NetInit`/`NetworkWorld*` → net/app; `NetworkGameMode*`/эффекты → mode/presentation | удалить игровые ветки из диспетчера юнитов |
| `src/units/items.cpp` | `src/game/objects`, `inventory`, `combat`; presentation | предметы/устройства/оружие/патроны/стафф-логика | отрисовка/палитра/частицы — в presentation/engine |
| `src/units/sensor.cpp`, `moveland.cpp`, `track.cpp`, `effect.cpp` | `src/game/world`/`objects`; `engine`; `presentation/effects` | сенсоры, триггеры, взаимодействие с террейном, эффекты | визуальные эффекты — в presentation/engine |
| `src/units/scripted_world_object.cpp` | `src/presentation/world` + `src/game/objects` | рендер модели/подписи/масштаба; физические объёмы/спавн | прямые вызовы `aOutText32clip`/`XGR_*` — только в presentation |
| `src/uvs/diagen.cpp`, `screen.cpp` | `src/game/quests`/`world`; `presentation` | диалоговая логика; отрисовка экранов | разделить по тому же принципу |

### 6.2. Сеть, репликация и режимы

| Сейчас | Куда | Что переносим | Что оставляем/удаляем |
| --- | --- | --- | --- |
| `src/network.cpp` — транспорт/сессия/протокол | `src/net/transport`, `session`, `protocol` | сокеты, пакеты, handshake, список серверов, игроки, статистика сети | без игровых правил и UI-состояния |
| `src/network.cpp` — режимы/UI | `src/game/modes`, `src/presentation` | `LiveGameModeBridge`, `CheckLuaModePass`, `NetworkGameMode*`, компас/spawn/pass/finish | особые ветки `IsLuaMode` удаляются |
| `src/network_object.cpp`, `network_object_store.*` | `src/net/replication` | модель объекта, свойства, snapshot, события, валидация, access | глобальный `network_object_store` заменяется внедряемым store |
| `src/network_object_world.cpp` | `src/presentation/world` | создание/обновление видимых объектов по snapshot, подписи/модели | сеть не знает о `ScriptedWorldObject` и рендере |
| `src/network_game_mode_runtime.*` | `src/game/modes` | C++-драйверы checkpoint/timed race, цикл режима, работа с NetReplicated-объектами | view-дескрипторы применяются presentation, а не `hobj` |
| `src/network_game_settings.*`, `network_mod_manifest.*`, `network_protocol.h` | `src/net/protocol`, `content`/`mods` | настройки игры/модов, handshake-артефакты, wire-format | значения и версии артефактов не меняются |
| `src/zmod_client.*`, `xsocket.*`, `network_cancel.*` | `src/net/transport` | транспортный клиент, сокеты, отмена сетевых операций | — |

### 6.3. Скрипты, контент и моды

| Сейчас | Куда | Что переносим | Что оставляем/удаляем |
| --- | --- | --- | --- |
| `src/script/behavior_host.*`, `mod_behavior.*`, `mod_manifest.*`, `mod_schema*`, `mod_hash.*`, `mod_limits.*`, `mod_sandbox.*`, `mod_diagnostics.*`, `mod_tool.*`, `script_host.*` | `src/mods/*` | загрузку/валидацию/компиляцию схем и поведения, хеши, песочницу, CLI | не зависеть от `uvs`/`units`/`actint` |
| `src/script/script_engine.*`, `lua_runtime.*`, `lua_object.*`, `live_save.*`, `headless_save.*` | `src/script/runtime/*` | VM, события, таймеры, RNG, save-формат, лимиты | — |
| `src/script/live_session.*` | `src/script/api/*` + `src/app`/`script/runtime` | разбить на фасады `world`, `content`, `net`, `mode`, `input`, `fx`, `audio`, `ui`; очереди и планирование тика | не читать legacy-структуры напрямую |
| `src/script/world_api.*`, `ui_model.*`, `tabutask_host.*` | `src/script/api/*`, `src/presentation/ui` | world-запросы через контракт; UI-модели и тексты — presentation; tabutask-хуки — фасад quests | — |
| `src/script/game_data.*` | `src/content/catalog/*`, `src/content/loaders/*` | определения item/mech/world/town/passage/model/bullet/effect/music/sound/message, реестры типов/режимов, `.prm`-загрузчики | убрать хранение runtime-состояния и legacy-указателей |
| `src/script/type_registry.*`, `game_mode.*` | `src/content/model/*` | схемы типов/режимов, валидация, хеши, реестры | общие для `net`, `mods`, `game` |
| `src/script/headless_world.*` | `src/game/headless/*` или test support | детерминированный эталон/адаптер сессии | использовать как тестовый `GameSession`, не как отдельную правду |
| `src/uvs/live_bridge.cpp` | `src/app/legacy_bridge/*` (временно) → удалить | снимки/команды/адаптеры контрактов, физические/эффектные/аудио gateway-интерфейсы | после этапов 3–5 остаётся тонкое связывание |
| `src/uvs/live_commands.cpp`, `live_orders.*`, `live_trade.*`, `live_inventory.*` | `src/game/commands`, `world`, `economy`, `inventory` | правила и применение команд | legacy-специфичные проверки — в адаптер |
| `src/uvs/live_content.cpp` | `src/content/apply/*` | применение mod-определений к каталогу/рантайму | — |
| `src/script/network_game_mode_runtime.cpp` | `src/game/modes` | см. выше | — |

### 6.4. Представление, платформа и движок

| Сейчас | Куда | Что переносим | Что оставляем/удаляем |
| --- | --- | --- | --- |
| `src/actint/*`, `src/iscreen/*`, `src/ui/*` | `src/presentation/ui`, `input` | экраны, виджеты, рендер UI, раскладки, ввод, локализацию | доступ к домену — только через view models/интенты |
| `src/script/ui_model.cpp`, `uvsLive*Lines` | `src/presentation/ui` | форматирование панелей/подсказок/меню | — |
| `src/core/*` | `src/game/rules/*` (или `vangers_core` внутри `game`) | чистые правила/value-типы; затем доменные сервисы, владеющие состоянием | дублирование правил в legacy удаляется |
| `src/3d/*`, `src/terra/*`, `src/particle/*`, `src/sound/*`, `src/video/*` | `src/engine/*` | рендеринг, террейн, частицы, звук, видео | наружу — фасады и value-типы, без глобальных `XGR_*` в домене |
| `src/settings/*` | `src/app/settings` или `src/engine/platform` | настройки, ввод, миграция конфигов | — |
| `src/global.h`, legacy-утилиты, `extern`-таблицы | `src/legacy/*` → удалить | только адаптеры переходного периода | новые модули не включают `global.h` |

---

## 7. Риски и меры

| Риск | Мера |
| --- | --- |
| Большой объём `mechos.cpp`/`univang.cpp` и скрытые связи | только вертикальные срезы с делегированием legacy-адаптера; не переносить файл целиком |
| Расхождение новых правил и legacy во время миграции | shadow/replay-тесты и golden-снимки уже существуют; включать срез только после нуля расхождений |
| Поломка save/сетевой совместимости | версионированные DTO, адаптеры старых save, неизменность wire-протокола и relay-контракта |
| Разрастание новых глобалов/синглтонов | `AppContext`, явные ссылки, архитектурный guard и allowlist только на уменьшение |
| Смешение этой работы с изменением Lua API/модов | заморозить пользовательский контракт ревизии 6 на время рефакторинга; изменения API — отдельными задачами |
| Падение производительности | сохранять существующие perf-gate/бенчмарки; headless-тесты и replay как регрессионная сетка |
| Возврат legacy-вызовов из нового кода | CMake-цели слоёв и include-guard в CI; код-ревью по матрице зависимостей |

### 7.1. Рекомендуемый первый шаг

1. Закрыть этап 0 (этот документ + guard + контрактные заголовки).
2. Выполнить ARCH-20/21/22 — выделить сеть/репликацию и вынести рендер
   NetReplicated-объектов и применение режимов из сети в presentation.
3. Параллельно начать ARCH-30/31 — разделить `GameData` на контент-каталог и
   вынести экономику/торговлю (для неё уже есть правила и shadow-тесты).
4. После первых срезов ввести `AppContext` (этап 1) и переходить к остальным
   доменам.

---

## 8. Критерии готовности программы

1. `vangers_game` (домен) собирается и тестируется headless без
   `presentation`, `net`, Lua и legacy.
2. В `game` нет вызовов рендеринга, звука, UI, сокетов, Lua и legacy-глобалов;
   в `presentation` нет игровых правил; в `net` нет правил режимов и отрисовки.
3. Каждый домен имеет одного владельца состояния и один набор правил; дубли из
   legacy удалены после shadow/replay-паритета.
4. Встроенные C++-режимы и Lua-режимы работают через общий контракт и общий
   слой NetReplicated-объектов.
5. `mod_api_ci`, golden-хеши модов, `script_*` тесты, replay/desync и
   совместимость с `vangers-srv` зелёные; контракт модов ревизии 6 не изменён.
6. CMake/include-guard в CI не пропускает запрещённые зависимости; временный
   allowlist legacy-связей пуст, цель `vangers_legacy_compat` удалена.
