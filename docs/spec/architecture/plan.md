# Целевая архитектура C++ и план миграции

Статус: **design plan**. Документ описывает целевую C++-архитектуру
Vangers и порядок переноса кода из текущего legacy-ядра. За основу взяты
проверенные роли игровых фреймворков (Unreal: World / Actor / Component /
Controller / GameMode / GameState / PlayerState / Subsystem; Unity: композиция
компонентов, разделение неизменяемых определений и runtime-инстансов,
фиксированный шаг симуляции и отдельный рендер-кадр), адаптированные под
детерминированную симуляцию Vangers и ограничения mod-api/relay.

Документ дополняет:

- [schema.md](schema.md) — краткую схему слоёв;
- [classes.md](classes.md) — реестр классов, интерфейсов и типов к созданию;
- [incremental-cleanup-plan.md](incremental-cleanup-plan.md) — отдельный
  практический план постепенной чистки существующего кода от глобалов и
  нарушений границ без полного переписывания;
- [cleanup-checklist.md](cleanup-checklist.md) — рабочий чеклист конкретных
  задач по этому плану;
- [mod-api](../mod-api/README.md) — контракт Lua-модов и мультиплеера
  (ревизия 6);
- [`network-mod-architecture-plan.md`](../../network-mod-architecture-plan.md) —
  границу «C++ framework / моды владеют правилами»;
- [`scripting/spec/migration.md`](../../scripting/spec/migration.md) —
  миграцию игровых решений в Lua.

Программа не меняет поведение игры, формат `mod.toml`/`main.lua`,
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
  `src/core`, старые — в legacy-юнитах);
- нет единого runtime-каркаса: непонятно, кто владеет миром, кто живёт во
  время мира, а кто — во время приложения, и в каком порядке всё обновляется.

Целевая архитектура задаёт явный **игровой фреймворк** и направленные
зависимости:

1. **Application / AppContext** — аналог `GameInstance` и движкового цикла:
   владеет долгоживущими сервисами, состояниями экранов, загрузкой и
   сохранением, создаёт и уничтожает `World`.
2. **World** — аналог `UWorld`/сцены и одновременно игровая сессия: владеет
   `GameState`, `GameMode`, актёрами, `WorldSubsystem`-ами, `EventBus` и
   `WorldSnapshot`.
3. **Actors / Components** — единая объектная модель мира: любой объект мира
   является `Actor`, а различия задаются компонентами.
4. **Controllers** — `PlayerController` и `AIController` превращают ввод или
   решение ИИ в типизированные команды для `MechPawn`/`Actor`.
5. **GameMode / GameState / PlayerState** — правила режима отдельно от общего
   состояния сессии и от постоянных данных игрока.
6. **WorldSubsystem** — доменная логика с временем жизни мира: перемещение,
   бой, взаимодействия, экономика, квесты, спавн, переходы, режим.
7. **Presentation** — отрисовка, UI, HUD, диалоги, звук, эффекты и ввод;
   читает `WorldSnapshot`/`GameEvent` и отправляет команды/интенты.
8. **Content, Script, Mods, Net** — неизменяемые определения, Lua-расширения,
   и моды, транспорт и репликация через явные контракты.
9. **Engine / Base / Legacy** — движковые фасады, общие примитивы и временные
   адаптеры над старым кодом.

Критерий готовности архитектуры: новую игровую фичу можно реализовать в
`game/*` (компонент + система + команда/событие) и покрыть headless-тестом, не
трогая UI, сеть и legacy-структуры; новый экран или сетевой адаптер не
содержит игровых правил.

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
| Нет единой объектной модели мира | `uvsVanger`, `uvsWorld`, `uvsShop` и `GameObject`/`WorldObject` устроены по-разному; часть полей актёра лежит в legacy-структурах | Непонятно, где хранить состояние новой сущности, и как его видеть presentation/Lua/сети |

### 2.1. Что уже можно использовать как опору

Не нужно начинать с нуля:

- `vangers_core` — чистые правила и value-типы (`armor_rules`, `combat_rules`,
  `trade_rules`, `shop_rules`, `quest_rules`, `reward_rules`, `vanger_rules`,
  `sensor_rules`, `device_rules`, `universe`, `world_generation` и т. д.);
- `Live*Sink` в `script/live_session.h` (`LiveCommandSink`, `LiveNetworkSink`,
  `LivePhysicalSink`, `LiveEffectSink`, `LiveAudioSink`, `LiveModeSink`) —
  прообраз будущих контрактов;
- `NetworkObjectStore`/`network_object.*` как основа реплицируемой модели;
- `script/headless_world.*` как детерминированный тестовый адаптер;
- shadow/replay-тесты (`script_*_shadow_test`, `script_net_desync_test`,
  `network_game_mode_runtime_test`, golden-хеши модов).

План ниже превращает эти островки в слои и убирает дублирование.

---

## 3. Целевая архитектура

### 3.1. Слои и зависимости

```text
┌──────────────────────────────────────────────────────────────┐
│  app                                                         │
│  AppContext (GameInstance), Application, StateMachine,       │
│  SaveManager, legacy-адаптеры                                │
└──────────┬───────────────┬───────────────┬───────────────────┘
           │               │               │
           ▼               ▼               ▼
┌────────────────┐ ┌───────────────┐ ┌─────────────────────────┐
│ presentation   │ │ script + mods │ │ net                     │
│ UI/HUD/input/  │ │ ScriptRuntime │ │ Transport/Protocol/     │
│ world/audio/fx │ │ ModHost       │ │ ReplicationSession      │
└───────┬────────┘ └───────┬───────┘ └───────────┬─────────────┘
        │                  │                     │
        └──────────────────┴─────────────────────┘
                           │ публичные контракты
                           ▼
┌──────────────────────────────────────────────────────────────┐
│  game                                                        │
│  World, Actor/Components, Controllers, GameMode/GameState,   │
│  PlayerState, WorldSubsystems, EventBus, WorldSnapshot       │
└───────────────────────────┬──────────────────────────────────┘
                            │ только read-only определения
                            ▼
┌──────────────────────────────────────────────────────────────┐
│  content                                                     │
│  ContentCatalog, *Def, schema, ContentLoader                 │
└───────────────────────────┬──────────────────────────────────┘
                            │
                            ▼
┌──────────────────────────────────────────────────────────────┐
│  base                     │  engine                         │
│  ID, Vec, Angle,          │  Renderer, PhysicsWorld,        │
│  Status/Result, Clock,    │  TerrainQuery, Audio, Input,    │
│  Rng                      │  Transport, Resources           │
└──────────────────────────────────────────────────────────────┘
```

| Слой | Владеет | Не владеет | Может зависеть от |
| --- | --- | --- | --- |
| `base` | идентификаторами, `Vec2i/Vec3i/Angle`, `Status/Result`, `Clock`, `Rng`, общими низкоуровневыми контрактами | игровыми сущностями и правилами | стандартной библиотеки |
| `content` | неизменяемым каталогом определений, схемами свойств/режимов, загрузчиками `.prm` и mod-контента | изменяемым состоянием сессии, Lua-поведением | `base`/схем |
| `game` | `World`, актёрами и компонентами, контроллерами, `GameMode`/`GameState`/`PlayerState`, подсистемами, командами/событиями/снимками | UI, рендерингом, звуком, сокетами, Lua, legacy-глобалами | `base`, read-only `content`, узких контрактов физики/террейна/времени |
| `presentation` | view-моделями, экранами, HUD, диалогами, вводом, эффектами/звуком, отрисовкой мира | игровым состоянием и правилами | публичным API `game`, `content` view-описаний, `engine` |
| `script` | Lua VM, планировщиком, фасадами `ctx`/`vangers` | игровым состоянием напрямую | контрактов `game`, `mods`, `content`, presentation-gateway, сохранения |
| `mods` | манифестами, схемами/поведением, хешами, песочницей, диагностикой, CLI | legacy-структурами и отрисовкой | `content`-схем, Lua runtime |
| `net` | протоколом, транспортом, relay-сессией, store репликации, access-проверками | правилами режимов и отрисовкой | контракта репликации `game`, `content`-схем, `engine` transport |
| `engine` | рендерингом, террейном, физикой/коллизиями, звуком, ресурсами, платформенным вводом, транспортом | игровыми сущностями и правилами | внешних библиотек |
| `app` | жизненным циклом процесса/сессии, порядком тиков, composition root, загрузкой/сохранением, переходами экранов | игровыми правилами, отрисовкой, протоколом | контрактов `game`, `presentation`, `net`, `script`, `content`, `mods`, `engine` |
| `legacy` (временно) | адаптерами над старыми `uvs`/`units`/`actint` | новой логикой | контрактов `game`, `presentation`, `app` |

Правила зависимостей:

- `game` не включает и не линкует `actint`, `iscreen`, `ui`, `network`,
  `script`, Lua, SDL-сокеты и заголовки `legacy`; он собирается и тестируется
  headless. Физика/террейн/время передаются в `game` узкими контрактами
  (`PhysicsWorld`, `TerrainQuery`, `Clock`, `Rng`), реализации которых живут
  в `engine`/`app` или в тестовых заглушках.
- `presentation`, `script` и `net` не меняют `World` напрямую: они читают
  `WorldSnapshot`/события и отправляют команды/интенты.
- `content` не зависит от runtime-состояния и `game`.
- `legacy` существует только в адаптерах `app`/`presentation` и постепенно
  удаляется; новый код не вызывает legacy-функции напрямую.

Пространства имён повторяют слои и модули:

```text
vangers::base         — ID, значения, Status/Result, Clock/Rng
vangers::content      — schema, model, catalog, loaders
vangers::game         — framework, actors, systems, modes, replication
vangers::presentation — world, ui, input, audio, effects, hud
vangers::script       — runtime, api
vangers::mods         — manifest/schema/behavior/hash/host
vangers::net          — transport, protocol, replication, session
vangers::engine       — api/impl рендера, физики, звука, ресурсов, ввода
vangers::app          — AppContext, Application, StateMachine, SaveManager
```

Внутри `game` модули группируются по смыслу, а не по техническим ролям:
`game/world`, `game/framework`, `game/actors`, `game/systems`, `game/modes`,
`game/replication`. Команды, события и view-типы конкретного домена лежат
рядом с ним (например, торговые команды/события — в `game/economy` или в
`game/systems` рядом с `EconomySystem`), а не в общем `game/commands.h`.

### 3.2. Runtime-каркас

Роли движков и их аналоги в Vangers:

| Unreal / Unity | Vangers | Ответственность |
| --- | --- | --- |
| `GameInstance` / корень приложения | `app::AppContext` | Всё, что живёт между меню, мирами и сетевыми сессиями; владеет долгоживущими сервисами |
| `UGameEngine` / Player Loop | `app::Application` | Главный цикл, фиксированный шаг симуляции, состояния экранов |
| `UWorld` / Scene | `game::World` | Текущий мир/сессия: актёры, `GameState`, `GameMode`, подсистемы, события, снимок |
| `AActor` / GameObject | `game::Actor` | Единая сущность мира с id, позицией, компонентами и репликацией |
| `UActorComponent` / Component | `game::ActorComponent` | Данные и небольшая способность конкретного аспекта актёра |
| `APawn` / Character | `game::MechPawn` | Управляемый вангер/мехос |
| `AController`, `PlayerController`, `AIController` | `game::Controller`, `PlayerController`, `AIController` | Превращают ввод/решение ИИ в команды для Pawn |
| `APlayerState` | `game::PlayerState` | Постоянные данные игрока, переживающие гибель мехоса и смену мира |
| `AGameMode` | `game::GameMode` (и наследники) | Правила активного игрового режима |
| `AGameState` | `game::GameState` | Общее/реплицируемое состояние мира и режима |
| `UGameInstanceSubsystem` | сервисы `AppContext` | Контент, моды, скрипты, сохранение, сеть |
| `UWorldSubsystem` | `game::WorldSubsystem` | Экономика, квесты, бой, спавн, переходы — живут вместе с `World` |
| `ScriptableObject` / Data Asset | `content::*Def`, `ContentCatalog` | Неизменяемые определения предметов, мехов, режимов |
| HUD/Widgets, Camera | `presentation::Presentation` | Отображение и ввод без игровых правил |
| Репликация | `net::ReplicationSession` | Транспорт и синхронизация `GameState`, актёров и свойств |

#### `AppContext` — корень приложения

Живёт всё приложение: от меню до выхода. Владеет долгоживущими сервисами:

- `ContentCatalog` (`shared_ptr<const>`) — неизменяемые определения;
- `ModHost` — загрузка и компиляция модов;
- `ScriptRuntime` — Lua VM, планировщик, моды;
- `SaveManager` — сохранение/загрузка профилей и миров;
- `Presentation` — UI, ввод, презентация мира, звук, эффекты;
- `NetSession` / `ReplicationSession` — сетевая сессия, если она есть;
- `Application` — цикл и текущее состояние приложения.

`GameInstance`-сервисы создаются один раз и не зависят от активного мира.
`World` создаётся при входе в мир/сессию и уничтожается при выходе или смене
мира (если состояние мира должно пережить переход, оно сохраняется в
`SaveManager`/`GameState`/`PlayerState`, а не в глобалах).

#### `Application` — цикл и переходы экранов

Управляет состояниями:

```text
Menu → Lobby/Loading → Escave ↔ World → Finish
```

- `Application` вызывает `Presentation`, `ScriptRuntime`, `NetSession` и
  активный `World` в фиксированном порядке.
- Вход в мир создаёт `World`; выход/смена мира сохраняет нужное состояние и
  уничтожает `World`.
- Экраны и диалоги принадлежат `Presentation`; игровые правила в них не живут.
- `Application` — тонкий: он не содержит игровых решений, только порядок фаз,
  владение `World` и переходы состояний.

#### `World` — мир и игровая сессия

`World` — активный игровой мир и одновременно игровая сессия. Он заменяет
собой прежние `GameSession`, `WorldState`, `WorldQuery`, `GameCommands`,
`WorldSnapshot`-обёртки и `EventDispatcher` как набор отдельных сервисов: у
`World` есть публичные методы жизненного цикла и запросов, а остальное —
его внутренние механизмы.

```cpp
namespace vangers::game {

class World final {
public:
    World(WorldDeps deps, content::WorldDef world_def, GameModeConfig mode);

    void Tick(base::TimeMs dt_ms);
    void SubmitCommand(GameCommand command);
    std::shared_ptr<const WorldSnapshot> Snapshot() const;

    Subscription Subscribe(GameEventListener &listener);

    Actor *FindActor(ActorId id);
    const Actor *FindActor(ActorId id) const;
    ActorId QueueSpawn(SpawnRequest request);
    void QueueDestroy(ActorId id);

    GameState &State() noexcept;
    const GameState &State() const noexcept;
    const content::ContentCatalog &Content() const noexcept;

private:
    GameState state_;
    std::unique_ptr<GameMode> mode_;
    std::unordered_map<ActorId, std::unique_ptr<Actor>> actors_;
    std::vector<std::unique_ptr<WorldSubsystem>> systems_;
    EventBus events_;
    CommandQueue commands_;
    world::SpatialIndex spatial_;
    std::shared_ptr<const WorldSnapshot> snapshot_;
};

}
```

`World` владеет:

- `GameState` — текущий мир, тик/время, список игроков, прогресс режима,
  счёт, глобальные флаги;
- `GameMode` — правила активного режима;
- всеми `Actor` (игроки, NPC, предметы, снаряды, сенсоры, существа,
  replicated-объекты);
- `WorldSubsystem`-ами;
- `EventBus`;
- реестром `PlayerState` и контроллеров (через `GameState`/актёров);
- очередью команд и запросов на спавн/удаление.

`World` — единственный владелец изменяемого игрового состояния. Наружу
отдаются только `const WorldSnapshot`, события и команды; указатели на
внутренние сущности не покидают `game`.

#### `Actor` и компоненты

Все объекты мира — `Actor`. Базовый `Actor` содержит только общее:

- `ActorId`, `WorldId`, позицию/радиус/ориентацию, активность;
- набор компонентов (`ActorComponent`);
- при необходимости `ReplicationId` и флаг репликации.

Различия задаются компонентами, а не разрастанием базового класса:

| Актёр | Компоненты |
| --- | --- |
| `MechPawn` — управляемый вангер/мехос | `MechComponent` (модель, броня, энергия, кислород, объём), `LocomotionComponent` (позиция/скорость/угол/сцепление), `InventoryComponent` (трюм, предметы, контейнеры), `EquipmentComponent` (оружие и устройства по пазам) |
| `MechPawn` под управлением ИИ | То же + `AIController` с ролью/профилем |
| `ItemActor` — выпавший предмет | `PickupComponent`, позиция, при необходимости репликация |
| `ProjectileActor` — пуля/снаряд | `ProjectileComponent`, урон/взрыв/время жизни |
| `SensorActor` — триггер/чекпоинт/зона | `TriggerComponent`, позиция |
| `StaticActor` — улей, растение, бочка, статический объект | `StaticComponent`, при необходимости `DamageableComponent` |
| `CreatureActor` — бибы, рыбы, куклы, фермеры и т. п. | `CreatureComponent` + ИИ-контроллер или простое поведение |
| `ReplicatedActor` — объект из сетевой репликации | `ReplicatedObjectComponent` с типизированными свойствами |

Компоненты в основном хранят данные и простые инварианты. Логику выполняют
`WorldSubsystem`-ы и контроллеры — так порядок симуляции остаётся
детерминированным, а компоненты не начинают мутировать мир в произвольном
порядке. Допускаются лёгкие методы-помощники компонента (например,
`HasAmmo()`, `CanFire()`), но не межсистемные вызовы.

`Actor` и компоненты не знают о presentation, scene graph, Lua и сети;
презентационные данные (модель, подпись, масштаб, эффект) лежат в `content`
как view-описания или вычисляются в `presentation`.

#### `Controller`, `PlayerController`, `AIController`

- `Controller` — аналог `AController`: управляет `MechPawn`/`Actor`, владеет
  ссылкой на possessed pawn и выдаёт команды через общий интерфейс.
- `PlayerController` — представляет игрока в мире: получает
  `PlayerIntent` от `Presentation`/сети/скриптов, проверяет базовый контекст
  (жив ли игрок, есть ли possessed pawn) и превращает интент в
  `GameCommand`, который уходит в `World::SubmitCommand`.
- `AIController` — реализует роль NPC (рейнджер, вор, убийца, транспорт,
  гонщик и т.п.) и выдаёт те же `GameCommand`.

Важно: `PlayerController` не читает платформенный ввод напрямую
(это делает `presentation::InputMapper`) и не содержит правил боя/торговли.
Он — связующее звено между «волей игрока» и командами мира. AI-контроллер
ходит по миру теми же путями, что и игрок, и не имеет доступа к внутренностям
`World` в обход `SubmitCommand`/read-only снимка.

#### `PlayerState`

`PlayerState` — аналог `APlayerState`: данные конкретного игрока, которые
переживают гибель `MechPawn` и смену мира:

- кредиты, удача, доминация, рейтинг;
- прогресс квестов/табутасок, ключи, сюжетные флаги;
- постоянные артефакты/профиль;
- сетевая/игровая идентичность, связь с текущим `MechPawn`.

Текущий мехос, трюм, оборудование и устройства живут в `MechPawn` и его
компонентах. После уничтожения мехоса `PlayerState` остаётся, а новый
`MechPawn` получает ссылку на него.

#### `GameMode` и `GameState`

Разделение как в Unreal:

- `GameMode` — **правила** активного режима:
  - `DefaultGameMode`/`WorldMode` — обычная игра по миру;
  - `CheckpointRaceMode` — гонка по чекпоинтам;
  - `TimedRaceMode` — гонка на время;
  - `LuaModeRuntime` — Lua-режим через `ScriptRuntime`;
  - `NoopGameMode` — заглушка для тестов/режимов без правил (при
    необходимости).
- `GameState` — **состояние** режима и сессии:
  - текущий мир, тик, время;
  - список игроков (ссылки на `PlayerState`/pawn id);
  - прогресс чекпоинтов, таймер, счёт, финиш;
  - реплицируемые/общие флаги.

`GameMode` получает `ModeContext`: ссылки на `World`, `GameState`,
`ReplicatedObjects`, `EventBus`, `ModeViewGateway`, `ContentCatalog` и
настройки режима. Он не владеет миром и не хранит прогресс в себе. Для
представления режим использует один канал — `ModeViewGateway` (`SetSpawn`,
`SetCompass`, `ShowMessage`, `Finish`); отдельный дублирующий
`ModeViewIntent`/`ModeHost` не нужен (если presentation нужно отложить
применение, это внутреннее дело реализации gateway).

`ModeDefinition` (правила, слоты, access, settings) и
`ModePresentationDef` (модель чекпоинта, подпись, масштаб, стартовое
сообщение, pass effect, finish) разделены в `content`. `GameMode` не читает
presentation-поля напрямую: presentation сам применяет
`ModePresentationDef` по событиям/состоянию.

#### `WorldSubsystem`

`WorldSubsystem` создаётся и живёт вместе с `World`. Это место для правил и
операций над актёрами/состоянием. Каждая подсистема имеет:

- явные зависимости (ссылки на `World`, `ContentCatalog`, `EventBus`,
  контракты физики/террейна);
- методы жизненного цикла `Initialize`/`Tick`/`Shutdown` (или эквивалент);
- типизированные команды, которые ей маршрутизирует `World`;
- события, которые она публикует в `EventBus`;
- место в фиксированном порядке тика.

Базовый набор подсистем:

- `TravelSystem` — переходы между мирами, маршруты, заказы перемещения;
- `MovementSystem` — движение мехосов, интеграция физики/коллизий, движение
  снарядов и sweep-проверки через `PhysicsWorld`/`TerrainQuery`;
- `CombatSystem` — оружие, применение урона, смерть, взрывы;
- `InteractionSystem` — подбор предметов, сенсоры, триггеры, контакты с
  существами и объектами;
- `EconomySystem` — магазины, цены, покупка/продажа, кража, награды;
- `QuestSystem` — табутаски, сюжетные стадии, диалоговая логика;
- `SpawnSystem` — создание/удаление актёров, выпадение предметов, респавн;
- `ModeSystem` — связка `World` с активным `GameMode` и `ModeContext`.

Если домен небольшой, он может быть частью соседней подсистемы; главное — у
каждой подсистемы есть явный набор команд/событий и место в порядке тика.

### 3.3. Команды, события и снимки

- `GameCommand` — типизированная команда-мутация мира (`variant` над
  структурами команд): движение, торговля, предметы, оружие/устройства,
  переход, спавн, интент режима. Команды принимаются только через
  `World::SubmitCommand` и применяются в определённой фазе тика.
- `PlayerIntent` — локальное намерение игрока/UI (например, «нажать огонь»,
  «выбрать цель», «открыть магазин»); `PlayerController`/`InputMapper`
  превращают его в `GameCommand` или UI-действие. `PlayerIntent` не
  реплицируется и не является игровым состоянием.
- `UiIntent` — намерение UI/экрана (меню, диалог, переход), обрабатывается
  `Presentation`/`Application`, не попадает в `World`.
- `GameEvent` — типизированный факт домена (`variant` над структурами
  событий): урон, торговля, чекпоинт, смена мира, появление/удаление
  объекта, финиш режима, уничтожение актёра и т. д.
- `EventBus` — детерминированная доставка событий: внутренние подписчики
  (`QuestSystem`, `GameMode`, `GameState` и т.п.) получают события в
  фиксированном порядке в рамках тика; внешние (`Presentation`,
  `ScriptRuntime`, сетевой адаптер) получают сформированный список событий
  после завершения тика.
- `WorldSnapshot` — неизменяемый снимок тика для внешнего мира:
  - `tick`, `now_ms`, `world`, локальный игрок;
  - актёры и их read-only view-состояния (`ActorView`, `MechView`,
    `ProjectileView` и т. п.);
  - объекты и replicated-объекты;
  - `GameState`/состояние режима (без presentation-полей);
  - события тика (или они передаются отдельным списком).
- View-типы для presentation (`RenderedObject`, `WorldView`, `ShopViewModel`,
  `HudState`) живут в `presentation`, а не в `game`. `game` отдаёт только
  доменные read-only снимки.

Внутри `game` команды и события конкретного домена живут рядом с доменом:
например, `BuyItem`/`SellItem`/`TradeCompleted` — в `game::economy`,
`FireWeapon`/`DamageApplied`/`ActorDestroyed` — в `game::combat`. Общие
`GameCommand`/`GameEvent` — только тонкие `variant`-обёртки в
`game/framework`.

### 3.4. Жизненный цикл и владение

| Объект | Владелец | Время жизни | Мутабельность |
| --- | --- | --- | --- |
| `ContentCatalog` | `AppContext` (`shared_ptr<const>`) | процесс/сессия | только чтение после `Seal()` |
| `ModHost` / `CompiledModSet` | `AppContext` | загрузка/перезагрузка модов | результат компиляции неизменяем |
| `ScriptRuntime` | `AppContext` | сессия/процесс | VM, подписки, очереди; домен — через контракты |
| `Presentation` | `AppContext` | сессия/процесс | view state и кэши; не владеет доменом |
| `SaveManager` | `AppContext` | процесс | собирает DTO и пишет файлы |
| `NetSession` / `ReplicationSession` / `ReplicationStore` | `AppContext`/сетевая сессия | подключение | записи меняются событиями relay/клиента |
| `World` / `GameState` / `GameMode` | `AppContext`/`Application` (на сессию мира) | одна игровая сессия/мир | мутации через команды и `Tick` |
| `PlayerState` | `World` (`GameState`) на время сессии; сохраняется через `SaveManager` | игрок в сессии/профиле | мутации через команды/события |
| `MechPawn` и компоненты | `World` | жизнь актёра | мутации системами/командами |
| `WorldSubsystem` | `World` | жизнь мира | состояние домена, которым владеет `World` |
| `WorldSnapshot` | создаётся `World`, передаётся `shared_ptr<const>` | до следующего тика | только чтение |

Все вызовы VM, домена, presentation и network-адаптера выполняются на
игровом потоке; фоновые операции транспорта маршалируются событиями в `Poll`.

### 3.5. Порядок тика и потоки данных

Один кадр приложения:

1. **Ввод.** `Presentation::PollInput()`/`InputMapper` превращает события
   платформы в `PlayerIntent`/`UiIntent`. UI-интенты остаются в
   presentation/application; игровые интенты получает `PlayerController`.
2. **Сеть.** `NetSession::Poll()` принимает пакеты; `ReplicationSession`
   применяет входящие обновления к store/`World` и публикует события
   репликации.
3. **Lua PreTick.** `ScriptRuntime::PreTick(tick, now)` доставляет
   сетевые/входные события и таймеры; моды читают последний снимок и ставят
   команды/интенты в ограниченные очереди (они будут применены в ближайших
   фазах тика).
4. **Фиксированные шаги `World::Tick(dt)`** (20 Гц; при отставании
   `Application` может выполнить несколько шагов подряд с фиксированным
   `dt`, накопленным по реальному времени):
   1. **Controllers:** `PlayerController` разбирает `PlayerIntent` и
      `AIController` принимает решения; оба отправляют `GameCommand` в
      `World`.
   2. **Apply commands:** `World` валидирует базовый контекст (актёр
      существует, не удалён, команда разрешена) и маршрутизирует команды
      соответствующим подсистемам; подсистемы обрабатывают свои команды в
      своих фазах.
   3. **Подсистемы в фиксированном порядке:**
      - `TravelSystem` — переходы/маршруты/заказы;
      - `MovementSystem` — движение мехосов и снарядов, физика/коллизии через
        `PhysicsWorld`/`TerrainQuery`;
      - `CombatSystem` — выстрелы, попадания, урон, взрывы, смерть;
      - `InteractionSystem` — подбор, сенсоры, триггеры, контакты;
      - `EconomySystem` — торговля/магазины/награды;
      - `QuestSystem` — табутаски/сюжет/диалоги;
      - `SpawnSystem` — отложенные spawn/drop/respawn/despawn;
      - `ModeSystem` + `GameMode` — чекпоинты, таймер, условия финиша,
        `GameState` режима.
   4. **EventBus:** события тика доставляются внутренним подписчикам в
      фиксированном порядке; внешние события накапливаются для post-tick.
   5. **Очистка:** удаляются помеченные мёртвые актёры и снаряды; при
      необходимости строятся запросы на выпадение добычи.
   6. **Snapshot:** `World` собирает `WorldSnapshot`.
   7. **Replication flush:** `ReplicationSession` отправляет разрешённые
      изменения `ReplicationStore`/транспорта.
5. **Lua PostTick.** `ScriptRuntime::PostTick(snapshot, events)` получает
   готовый снимок и события; моды реагируют и ставят команды на следующий
   тик. В середину симуляции Lua не попадает.
6. **Presentation.** На каждом рендер-кадре `Presentation::Apply(snapshot,
   events)` обновляет `WorldView`, HUD, эффекты и звук, затем выполняет
   `Render()`. Между фиксированными тиками presentation интерполирует
   позиции; домен не мутирует.
7. **Состояния приложения.** `Application` обрабатывает запросы смены
   мира/экрана/финиша (например, из `TravelSystem`/`GameMode`) и переходит
   в следующее состояние (`Escave`, `Loading`, `Finish`).

Сохранение и загрузка собирают версионированные DTO из `World`
(`GameState`/`PlayerState`/подсистем), `ScriptRuntime` и
replication-слоя; legacy-форматы поддерживаются адаптерами до завершения
миграции.

### 3.6. Контракты и границы

Домен объявляет контракты, адаптеры их реализуют. Контракты — обычные C++
интерфейсы/структуры без Lua, SDL, XGraph и legacy-типов. Контракт вводится
только на реальной границе (сеть, presentation, скрипты, движок, сохранение),
а не на каждый класс внутри `game`.

В именах C++-типов не используем `Port`/`Sink`, чтобы не путать с сетевым
портом и не смешивать роли:

- `Gateway` — запрос во внешнюю подсистему (`AudioGateway`,
  `EffectsGateway`, `PresentationGateway`, `SaveGateway`,
  `ModeViewGateway`);
- `Listener`/`Handler` — приём событий и интентов (`GameEventListener`,
  `ReplicatedObjectListener`);
- `Commands`/`Query`/`Service`/`Catalog` — API домена (`World`,
  `ContentCatalog`, `SaveManager`; `*System` — подсистема мира);
- `Adapter` — конкретная реализация контракта (`LegacyAudioAdapter`,
  `LegacyRuntime`, `PhysicsWorldAdapter`);
- `Host` — загрузчик внешнего кода (`ScriptHost`, `ModHost`);
- `State` — данные (`GameState`, `PlayerState`, `ShopState`), `View` —
  read-only снимок, `Command`/`Event` — вход/выход домена.

Имена `Live*Sink` ниже относятся только к существующему legacy-коду и
сохраняются до его удаления.

| Контракт | Назначение | Кто реализует |
| --- | --- | --- |
| `World` | `Tick`, `SubmitCommand`, `Snapshot`, `Subscribe`, запросы актёров | `game` |
| `WorldSnapshot` / доменные view-типы | read-only снимок мира, актёров, объектов, режима | `game` (для UI/Lua/режимов/сети) |
| `GameCommand` / `PlayerIntent` / `UiIntent` | валидируемая мутация и локальные намерения | UI/input/script/net → `game`/`application` |
| `GameEvent` / `EventBus` | события домена: тик, урон, покупка, квест, чекпоинт, смена мира, финиш | `game` → presentation/script/net/audio |
| `ContentCatalog` | неизменяемые определения и поиск по имени/id | `content` |
| `ReplicatedObjects` | `List/Get/Create/Update/Delete/Subscribe`, локальные station/world, проверка доступа | `net` adapter; `LocalReplicatedObjects` для тестов |
| `GameMode` / `ModeViewGateway` | lifecycle режима, тик, работа с `ReplicatedObjects`, локальные view-запросы | встроенные C++-режимы и Lua-режимы |
| `PresentationGateway` | эффекты, звук, сообщения, HUD, переходы экранов | `presentation` |
| `PhysicsWorld` / `TerrainQuery` | узкие headless-контракты физики/коллизий/террейна | `engine`/`app`/тесты |
| `TransportSession` / `ProtocolCodec` | connect/send/recv/disconnect/status, wire-формат | `net`/`engine` transport |
| `SaveManager` / `SaveCodec` / `SaveGateway` | версионированные DTO сохранения и загрузка | `app` + `game` |
| `Clock` / `Rng` | детерминированное время и именованные RNG-потоки | `base`/`app`/тесты |
| `Renderer` / `AudioOutput` / `InputSource` / `ResourceLoader` | движковые фасады | `engine` |

Правила взаимодействия:

- **Snapshot → command.** UI, Lua и сеть читают согласованный снимок и
  отправляют команды/интенты; команды применяются в определённой фазе тика.
- **События вместо опроса.** `GameEvent` и события репликации доставляются
  подписчикам в детерминированном порядке, а не вытаскиваются из глобалов.
- **View-intents не реплицируются.** Компас, spawn, сообщения, звук и
  эффекты — локальное представление; durable-состояние режима живёт в
  `GameState`/Replicated-объектах.
- **Один владелец состояния.** `World` владеет игровым состоянием; `net`
  владеет записями репликации и их транспортом; `content` — только
  неизменяемыми определениями; `presentation` не хранит игровых данных.
- **Никаких интерфейсов ради интерфейсов.** Внутри `game` подсистемы и
  контроллеры вызывают `World`/другие подсистемы напрямую или через
  `EventBus`; контракты оставляем на границах слоёв и там, где есть
  несколько реализаций (тесты/сеть/legacy).

### 3.7. Целевые модули и CMake-цели

```text
src/
  base/                 # ID, Vec2i/Vec3i, Angle, Status/Result, Clock, Rng
  content/
    schema/             # PropertyType, VisibleTo, PropertySchema
    model/              # ItemDef, MechDef, WorldDef, TownDef, PassageDef,
                        # ModelDef, BulletDef, EffectDef, MusicDef, SoundDef,
                        # MessageDef, ObjectTypeDef, ModeDefinition,
                        # ModePresentationDef, PassEffectDef, FinishViewDef
    catalog/            # ContentCatalog
    loaders/            # ContentLoader и загрузчики .prm/mod-content
  game/
    world/              # Universe, города, переходы, маршруты
    framework/          # World, Actor, ActorComponent, Controller,
                        # PlayerController, AIController, GameState,
                        # GameMode, PlayerState, WorldSubsystem, EventBus,
                        # WorldSnapshot, GameCommand, GameEvent
    actors/             # MechPawn, компоненты, ItemActor, ProjectileActor,
                        # SensorActor, StaticActor, CreatureActor,
                        # ReplicatedActor
    systems/            # TravelSystem, MovementSystem, CombatSystem,
                        # InteractionSystem, EconomySystem, QuestSystem,
                        # SpawnSystem, ModeSystem
    modes/              # DefaultGameMode, CheckpointRaceMode, TimedRaceMode,
                        # LuaModeRuntime, ModeContext, ModeViewGateway
    replication/        # ReplicatedObjects, ReplicatedObjectView/Listener
    contracts/          # PhysicsWorld, TerrainQuery и др. узкие контракты
  presentation/
    world/              # WorldPresenter, NetObjectPresenter, PassEffectPresenter,
                        # LabelRenderer, WorldView
    ui/ hud/ input/     # Ui, view models, InputMapper, HUD
    effects/ audio/     # EffectsGateway/AudioGateway и реализации
  script/
    runtime/            # ScriptRuntime, ScriptEngine, ScriptEventBus
    api/                # фасады world/content/objects/mode/input/fx/audio/ui/save
  mods/                 # ModHost, CompiledModSet, ScriptHost, BehaviorHost
  net/
    transport/ protocol/ replication/ session/
  engine/
    api/ impl/          # Renderer, PhysicsWorld/TerrainQuery impl, Audio, Input,
                        # Resources, Transport
  app/
    AppContext, Application, AppStateMachine, SaveManager, legacy_bridge/
  legacy/               # временные адаптеры над uvs/units/actint
```

CMake-цели должны повторять слои:

- `vangers_base`, `vangers_content`, `vangers_mods`, `vangers_game`,
  `vangers_net`, `vangers_script`, `vangers_presentation`,
  `vangers_engine`, `vangers_app`;
- `vangers_legacy_compat` — временная цель для старых `uvs/units` на период
  миграции; новые модули не имеют права включать её заголовки.

### 3.8. Архитектурные инварианты

1. `game` не включает и не линкует `actint`, `iscreen`, `ui`, `network`,
   `script`, Lua, SDL-сокеты и заголовки `legacy`; он собирается и тестируется
   headless. Физика/террейн/время приходят через узкие контракты.
2. `World` — единственный владелец изменяемого игрового состояния. Внешние
   слои читают `WorldSnapshot`/события и отправляют команды/интенты, но не
   мутируют актёров и подсистемы напрямую.
3. `GameMode` — правила, `GameState` — состояние сессии/режима,
   `PlayerState` — постоянные данные игрока. Эти роли не смешиваются.
4. Все объекты мира — `Actor`; различия задаются компонентами, а не
   разрастанием базового класса или общим `WorldObject`-вариантом.
5. `WorldSubsystem` создаётся и умирает вместе с `World`; `AppContext` владеет
   только долгоживущими сервисами. Временное состояние мира не хранится в
   глобалах.
6. Встроенные C++-режимы и Lua-режимы используют один контракт `GameMode` и
   один контракт `ReplicatedObjects`; особые ветки `IsLuaMode` в сети и
   представлении не допускаются.
7. `content` неизменяем после `Seal()`; правила и view-описания разделены
   (`ModeDefinition` vs `ModePresentationDef`), runtime-состояние в `content`
   не хранится.
8. Отрисовка, звук, UI и эффекты вызываются только из `presentation`/`engine`.
   В `game` нет `MapD.CreateLight`, `EffD.CreateDeform`, `SOUND_*`,
   `aOutText32clip`, `XGR_*` и т. п.
9. Детерминизм: фиксированный шаг симуляции, детерминированный порядок команд,
   подсистем и событий, обход актёров в порядке `ActorId`, именованные потоки
   `Rng`; presentation/script/net не мутируют мир в середине тика.
10. `mod.toml`, `mod:init`/`mod:start`, терминология ревизии 6 (`object_type`,
    `object`, `properties`, `access`, `settings`, `slot`, `view`, `lua`) и
    формат wire-артефактов не меняются в ходе этой программы.
11. Сохранение — только через версионированные DTO и `SaveManager`; legacy-
    форматы подключаются как адаптеры версий, а не как поля новых структур.
12. Сервер по-прежнему не исполняет Lua и не симулирует игру: он хранит,
    валидирует и ретранслирует replicated-состояние.

### 3.9. Соответствие текущих типов целевым

| Сейчас | Целевой тип / модуль |
| --- | --- |
| `core::ActorState` | `game::Actor` / `MechPawn` + компоненты + view-снимки |
| `core::Universe`, `core::Shop`, `core::Inventory` | `core`/`game::rules` как правила; runtime-состояние — `World`, `ShopState` в `EconomySystem`, `InventoryComponent` |
| `uvsVanger`, `uvsWorld`, `uvsEscave`, `uvsShop` | временно `legacy`-адаптеры; состояние переносится в `MechPawn`/`World`/`GameState`/`PlayerState`/`ShopState` |
| `GameData` | `content::ContentCatalog` + `content::ContentLoader` |
| `TypeRegistry`, `GameModeRegistry`, `GameModeDefinition`, `GameModeView` | `content::ObjectTypeRegistry`, `content::ModeRegistry` (внутри каталога/загрузчика), `content::ModeDefinition`, `content::ModePresentationDef` |
| `NetworkObjectRecord` / `LiveNetworkObject` | wire/store-типы `net` + `game::ReplicatedObjectView` (контракт) |
| глобальный `network_object_store` | внедряемый `net::ReplicationStore` |
| `GameModeRuntimeContext` | `game::ModeContext` |
| `GameModeObjectBackend` | `game::ReplicatedObjects` |
| `GameModeRuntime` (C++) | `game::GameMode` + `CheckpointRaceMode`/`TimedRaceMode`/`DefaultGameMode` |
| `GameModePassEvent`, `GameModeFinishEvent` | `game::GameEvent` / `ModeViewGateway` + `content::ModePresentationDef` |
| `LiveCommand`, `LiveCommandSink` | `game::GameCommand`, `World::SubmitCommand` |
| `LiveScriptSession` | `script::ScriptRuntime` + `script::api::*` + `game::LuaModeRuntime` |
| `LiveEffectSink`, `LiveAudioSink`, `LiveModeSink` | `presentation::EffectsGateway`, `presentation::AudioGateway`, `game::ModeViewGateway` |
| `LiveNetworkSink` | `game::ReplicatedObjects` (+ `net::ReplicationSession`) |
| `LivePhysicalSink` | `game::SpawnSystem` / `presentation::WorldPresenter` (по типу объекта) |
| `HeadlessWorld` | `game::World` с тестовыми зависимостями (`HeadlessWorld`-совместимый адаптер) |
| `NetworkObjectWorldQuant`, `ScriptedWorldObject` | `presentation::WorldPresenter` / `NetObjectPresenter` |
| `GameQuantRTO`, `GameQuantReturnValue` | `app::Application` / `app::AppStateMachine` |
| `GameObject`/`WorldObject`/`hobj.cpp` диспетчер | `game::Actor` + компоненты + `World`/подсистемы |

---

## 4. План миграции

Стратегия — **strangler / вертикальные срезы**, без переписывания «в один
коммит». Сначала появляются явный игровой фреймворк и композиционный корень;
затем legacy-код постепенно делегирует в новые системы и удаляется. После
каждого этапа игра остаётся рабочей, а тесты — зелёными.

### 4.1. Обзор этапов

| Этап | Цель | Главные переносы | Gate |
| --- | --- | --- | --- |
| 0 | Зафиксировать рамку и правила зависимостей | документ, реестр глобалов/исключений, guard в CI, контрактные заголовки | guard активен, поведение не менялось |
| 1 | Выделить приложение, жизненный цикл и скелет `World` | `road.cpp`, RTO/переходы, `AppContext`/`Application`, мировой цикл, загрузка сессии | `road.cpp` — тонкий bootstrap; тесты состояний и headless-`World` |
| 2 | Реализовать игровой фреймворк | `World`, `Actor`/компоненты, контроллеры, `GameState`/`GameMode`/`PlayerState`, `WorldSubsystem`, `EventBus`, `WorldSnapshot` | headless-мир тикает, команды/события/снимки работают без UI/сети/Lua |
| 3 | Разделить сеть, репликацию и режимы | `network.cpp`, `network_object*`, `network_game_mode_runtime`, `hobj`/режимы | `vangers_net` не зависит от `units/uvs/ui`; headless-тесты режимов |
| 4 | Вынести игровую логику вертикальными срезами | `uvs/univang`, `mechos`, `items`, `hobj`, `live_*`, `core` → компоненты/подсистемы | каждый срез работает headless, shadow/replay без расхождений, legacy-копия удалена |
| 5 | Отделить представление, UI, ввод, звук и эффекты | отрисовка/экраны/диалоги/эффекты, presenters, view models, input | `game` не зависит от presentation; UI не мутирует домен |
| 6 | Привести контент, Lua и моды к контрактам | `script/*`, `game_data`, `live_bridge`, API-фасады, единый `GameMode` | `vangers_mods` независим от legacy; `mod_api_ci` и golden-хеши зелёные |
| 7 | Удалить legacy-оболочки и включить архитектурный CI | вычистка глобалов/RTO/адаптеров, финальные CMake-цели | сборка без `vangers_legacy_compat`; полный CI |

### 4.2. Этап 0 — рамка и guard'ы

- [ ] **ARCH-00. Зафиксировать план и границы.** Связать документ из
  `docs/spec/README.md`, отметить, что он не меняет `mod-api` и протокол;
  синхронизировать [classes.md](classes.md) и [schema.md](schema.md).
- [ ] **ARCH-01. Инвентаризация глобалов и legacy-связей.** Составить список
  межмодульных `extern`, глобальных синглтонов (`network_object_store`,
  `CurrentWorld`, `WorldTable`, `Gamer`, `ActD`, `NetworkON`, `GlobalStationID`
  и т. д.) и мест их использования. Зафиксировать baseline (число нарушений,
  размеры крупных файлов).
- [ ] **ARCH-02. Каркас контрактов.** Вынести в отдельные заголовки
  минимальные версии `WorldSnapshot`, `GameCommand`, `GameEvent`,
  `ReplicatedObjects`, `ContentCatalog`, `ModeViewGateway`,
  `PresentationGateway`, `PhysicsWorld`, `TerrainQuery`, `SaveManager` DTO,
  переиспользуя существующие `Live*Sink`-структуры, где это возможно.
- [ ] **ARCH-03. Зависимостный guard.** Добавить проверку (CMake-цели и/или
  простой include-скрипт в CI), запрещающую новые include-направления:
  `game -> presentation/ui/script/net/legacy`,
  `presentation -> legacy/uvs/units`, `content -> game`, и т. п. Для
  переходного периода — allowlist существующих нарушений, который может
  только уменьшаться.

**Gate:** guard работает в CI; новые нарушения невозможны; поведение игры не
изменилось.

### 4.3. Этап 1 — приложение, жизненный цикл и скелет мира

- [ ] **ARCH-10. Извлечь `Application`/`AppStateMachine`** из `road.cpp` и
  `runtime.h`. RTO-объекты и `GameQuantReturnValue` сначала оборачиваются
  адаптером состояний (`Menu`, `Loading`, `Escave`, `World`, `Finish`),
  затем заменяются явными переходами.
- [ ] **ARCH-11. Ввести `AppContext`** — единственное место создания и
  связывания долгоживущих сервисов (`content`, `mods`, `script`, `save`,
  `presentation`, `net`, `engine`) и создания/уничтожения `World`.
  Legacy-глобалы доступны через `LegacyRuntime` адаптер.
- [ ] **ARCH-12. Перенести оркестрацию загрузки/сохранения/запуска мира** из
  `road.cpp`, `univang.cpp` и `live_bridge.cpp` в `app`.
- [ ] **ARCH-13. Ввести скелет `World`:** `GameState`, реестр `Actor`ов,
  `EventBus`, `WorldSnapshot`, фиксированный `Tick(dt)`, `SubmitCommand`,
  спавн/удаление. Пока актёры и системы могут быть пустыми/адаптерными, но
  контракт жизненного цикла и headless-тест должны существовать.

**Gate:** `road.cpp` содержит только точку входа и сборку `AppContext`;
переходы состояний покрыты тестами; `World` создаётся/уничтожается
приложением и тикает headless; игра запускается как раньше.

### 4.4. Этап 2 — игровой фреймворк

- [ ] **ARCH-20. Actor/Component-модель.** Ввести `Actor`, `ActorComponent`,
  `MechPawn`, базовые компоненты и `ActorId`/`SpawnRequest`/`DestroyRequest`.
  Реализовать `World::FindActor`, `QueueSpawn`, `QueueDestroy`, детерминированный
  обход по `ActorId`.
- [ ] **ARCH-21. Controllers и команды.** Ввести `Controller`,
  `PlayerController`, `AIController`, `PlayerIntent`, `GameCommand`,
  `UiIntent`, `CommandQueue`; маршрутизация команд по подсистемам и базовая
  валидация контекста.
- [ ] **ARCH-22. GameState/PlayerState/GameMode.** Разделить общее состояние
  сессии, постоянные данные игрока и правила режима; реализовать
  `DefaultGameMode`/`NoopGameMode`, `ModeContext`, `ModeViewGateway`,
  `WorldSnapshot` с режимом и игроками.
- [ ] **ARCH-23. WorldSubsystem и EventBus.** Ввести базовый класс подсистемы,
  фиксированный порядок тика, `EventBus` с внутренними/внешними
  подписчиками, `GameEvent` и базовый набор пустых/минимальных систем
  (`Travel`, `Movement`, `Combat`, `Interaction`, `Economy`, `Quests`,
  `Spawn`, `Mode`).
- [ ] **ARCH-24. Headless-тесты фреймворка.** Покрыть создание/удаление
  актёров, порядок тика, доставку команд/событий, снимок и переход
  `World` между состояниями приложения.

**Gate:** `vangers_game` собирается и тестируется headless без
`presentation`, `net`, Lua и legacy; `World` тикает с пустыми/тестовыми
подсистемами; команды/события/снимки работают.

### 4.5. Этап 3 — сеть, репликация и режимы

- [ ] **ARCH-30. Разделить `network.cpp`.** Выделить:
  - `net/transport` — сокеты, `XSocket`, обмен пакетами, ping/статистика;
  - `net/protocol` — сериализация/десериализация, `network_protocol.h`,
    handshake, manifest/settings-артефакты;
  - `net/session` — подключение, список серверов, игроки, синхронизация;
  - `net/replication` — `ReplicationStore` как внедряемый объект (без
    глобального инстанса), события created/updated/removed, валидация
    свойств и access-проверки.
- [ ] **ARCH-31. Ввести `ReplicatedObjects`.** Реализовать
  `game::ReplicatedObjects`, `ReplicatedObjectView/Create/Update/Listener`,
  `net::ReplicationSession` и `LocalReplicatedObjects`; store больше не
  глобальный, им владеет сессия/`AppContext`.
- [ ] **ARCH-32. Вынести отрисовку replicated-объектов из сети.**
  `network_object_world.cpp` и создание `ScriptedWorldObject` переносятся в
  `presentation/world`: рендер модели, масштаба, подписи и z — представление;
  сеть отдаёт только записи store/события.
- [ ] **ARCH-33. Вынести режимы из `network.cpp` и `hobj.cpp`.**
  `network_game_mode_runtime.*`, `LiveGameModeBridge`, `CheckLuaModePass`,
  `NetworkGameMode*` API и применение pass effect/компаса/finish переносятся
  в `game/modes` + `presentation`:
  - режим работает через `ReplicatedObjects`, `WorldSnapshot`, `GameState`;
  - view-запросы (`set_spawn`, `set_compass`, `show_message`, `finish`,
    pass effect) уходят через `ModeViewGateway`/presentation;
  - `hobj.cpp`/`mechos.cpp` перестают знать о `NetworkGameMode*`.
- [ ] **ARCH-34. Убрать `NetworkON`/`GlobalStationID`/`send_player_body` из
  юнитов** на уровне швов: ввести адаптер/контракт, через который
  симуляция сообщает о значимых событиях (смерть, статистика, респавн), не
  зная о сокетах.

**Gate:** `vangers_net` не включает `units/`, `uvs/`, `actint/`, `iscreen/`;
headless-тесты режимов, подписей, компаса и pass effect проходят; два
клиента/relay-тест зелёные.

### 4.6. Этап 4 — игровая логика вертикальными срезами

Каждый срез выполняется по одному алгоритму: контракт/команда/событие →
данные/компоненты и подсистема → адаптер legacy, делегирующий в подсистему →
shadow/replay-тесты → удаление дублирующей legacy-реализации. Правила по
возможности остаются чистыми функциями `core`/`game::rules`, а состояние и
упорядочивание — в `World`/`WorldSubsystem`.

Порядок срезов:

1. **ARCH-40. Контент и Universe/Worlds.** Разделить `script/game_data.*`
   на `content`-каталог (определения, поиск, `.prm`-загрузчики, реестры типов
   и режимов внутри каталога/загрузчика) и runtime-адаптеры. Перенести
   `core/universe.*` и мировые данные из `uvs/univang.cpp` в `game/world`.
2. **ARCH-41. Актёры, мехи и движение.** Разделить `units/mechos.cpp`:
   `MechPawn` + `MechComponent`/`LocomotionComponent`, `MovementSystem`,
   управление мехом/устройства/ресурсы; физика/коллизии/террейн — через
   `PhysicsWorld`/`TerrainQuery`; отрисовка/частицы/звук — в `presentation`.
3. **ARCH-42. Инвентарь, предметы, экономика.** Перенести торговлю/магазин/
   цены/кражу/награды из `uvs/univang.cpp`, `uvs/live_trade.cpp`,
   `uvs/live_inventory.cpp`, `uvs/live_commands.cpp` в
   `InventoryComponent`/`EconomySystem`/`ShopState`. Использовать
   существующие `core/*_rules` как правила, а не как параллельную копию.
4. **ARCH-43. Бой, оружие и снаряды.** Перенести оружие/урон/смерть/
   боеприпасы/снаряды в `EquipmentComponent`/`CombatSystem`/
   `ProjectileActor`/`ProjectileComponent`; события `WeaponFired`,
   `DamageApplied`, `ProjectileImpact`, `ActorDestroyed`.
5. **ARCH-44. Квесты, tabutasks, диалоги.** Перенести логику из
   `uvs/univang.cpp`, `uvs/diagen.cpp`, `script/tabutask_host.cpp` в
   `QuestSystem`/`GameState`/`PlayerState`; Lua-хуки оставить через фасад
   `script/api`.
6. **ARCH-45. Мировые объекты, взаимодействия, переходы, ИИ.** Разделить
   `units/hobj.cpp`, `items.cpp`, `sensor.cpp`, `moveland.cpp`, `track.cpp`,
   `effect.cpp`: объекты/пули/предметы/сенсоры/триггеры → `Actor`-ы и
   `InteractionSystem`/`SpawnSystem`; переходы/приказы/телеконтракты →
   `TravelSystem`/`AIController`; существа/куклы/бибы → `CreatureActor`/
   контроллеры.
7. **ARCH-46. Режимы, статистика и сохранение.** Свести C++ и Lua-режимы к
   общему `GameMode`; перенести статистику/респавн/завершение матча в
   `GameMode`/`GameState`/`SpawnSystem`; оформить версионированные save-DTO
   и адаптеры старых форматов в `SaveManager`/`app`.

**Gate для каждого среза:** подсистема/система запускается headless;
shadow/replay-тесты не дают расхождений; legacy-реализация больше не является
источником правды и удалена (или оставлена только как тонкий адаптер чтения/
записи без правил).

### 4.7. Этап 5 — представление, UI, ввод и эффекты

- [ ] **ARCH-50. Presenters мира, HUD, диалогов и экранов.** Вынести из
  `units/*` и `uvs/univang.cpp` код отрисовки/отображения в
  `presentation/world`, `presentation/hud`, `presentation/ui`.
  `WorldPresenter` получает `WorldSnapshot`/`GameEvent` и строит `WorldView`;
  `Ui` работает с view-моделями и отправляет `PlayerIntent`/`UiIntent`.
- [ ] **ARCH-51. Ввод и контроллер.** Ввести `InputMapper`: платформенный
  ввод → `PlayerIntent`/`UiIntent`; `PlayerController` превращает игровые
  интенты в `GameCommand`. Убрать прямые вызовы ввода из legacy-юнитов.
- [ ] **ARCH-52. Эффекты, звук и view режимов.** Реализовать
  `EffectsGateway`, `AudioGateway`, `ModeViewGateway` в presentation;
  `PassEffectPresenter`/`NetObjectPresenter` применяют
  `ModePresentationDef` и replicated-свойства. Убрать вызовы
  `MapD.CreateLight`, `EffD.CreateDeform`, `SOUND_SUCCESS`,
  `aOutText32clip`, `XGR_*` из `game`-модулей.
- [ ] **ARCH-53. UI-модели и тексты.** Перенести `script/ui_model.cpp`,
  `ui/*`, `uvsLive*Lines` и провайдеры текста в presentation-адаптеры;
  представление не читает legacy-структуры напрямую и не мутирует домен.
  Магазин/инвентарь/диалоги получают `ShopViewModel`/`InventoryViewModel` из
  снимков, а не из `ActD`.

**Gate:** `game` собирается и проходит тесты без `presentation`; presentation
не содержит игровых правил и не меняет состояние домена; UI-сценарии проходят
сравнительные проверки.

### 4.8. Этап 6 — контент, моды и Lua-граница

- [ ] **ARCH-60. Разделить `src/script`.** Выделить:
  - `mods`: `mod_manifest`, `mod_schema*`, `mod_behavior`, `mod_hash`,
    `mod_limits`, `mod_sandbox`, `mod_diagnostics`, `mod_tool`,
    `script_host`, `behavior_host` (жизненный цикл модов);
  - `script/runtime`: `script_engine`, `lua_runtime`, `lua_object`, события,
    таймеры, `vangers.save`, `ScriptRuntime`;
  - `script/api`: `world`, `content`, `objects`, `mode`/`multiplayer_mode`,
    `input`, `fx`, `audio`, `ui`, `save` — каждый над своим контрактом.
- [ ] **ARCH-61. Тонкий `live_bridge`.** Разбить `uvs/live_bridge.cpp` на
  адаптеры (`WorldSnapshot`-поставщик, `SubmitCommand`-исполнитель,
  content-apply, presentation-gateway/listener-интерфейсы, save/load); после
  этапа 4 от него остаётся только связывание контрактов.
- [ ] **ARCH-62. Единый контракт режимов.** Убрать ветки `IsLuaMode` из сети
  и представления; C++-режимы и `LuaModeRuntime` работают через один
  `GameMode`/`ModeContext` и один `ReplicatedObjects`. `headless_world`
  становится тестовым/эталонным адаптером, а не отдельной вселенной.
- [ ] **ARCH-63. Content pipeline и reload.** Перенести `uvsLiveApply*`
  (`live_content.cpp`) в `content/apply`; разделить загрузку, валидацию и
  применение модовых определений; сохранить `mod_api_ci`, golden-хеши и
  текущие тесты reload/save. `ContentLoader` собирает и `Seal()`-ит каталог
  без Lua VM.

**Gate:** `vangers_mods` не зависит от legacy; `mod_api_ci`, golden-хеши,
`script_*` тесты и live/replay проходят; пользовательский контракт модов
ревизии 6 не изменился.

### 4.9. Этап 7 — удаление legacy и архитектурный CI

- [ ] **ARCH-70. Удалить переходные оболочки.** После миграции срезов убрать
  `legacy/uvs`, `legacy/units`, старые `extern`/RTO-глобалы, адаптеры
  форматов позапрошлых версий (по правилам release checklist).
- [ ] **ARCH-71. Зафиксировать финальные цели.** CMake-граф слоёв, запрет
  обратных include-зависимостей, проверка отсутствия глобалов в новых слоях,
  smoke-тест headless-сборки и приложения.
- [ ] **ARCH-72. Обновить документацию.** Синхронизировать
  `docs/spec/architecture`, `docs/spec/mod-api/12-refactoring-checklist.md`
  (ссылка на эту программу) и as-built описание.

**Gate:** сборка без `vangers_legacy_compat`; guard без allowlist; полный
`ctest`, `mod_api_ci`, golden-тесты, replay/desync и совместимость с
`vangers-srv` подтверждены.

---

## 5. Примеры переноса текущего кода

### 5.1. Выстрел ракетой: `MechPawn A` по `MechPawn B`

Пример показывает, как проходит одна игровая операция через все слои.

**Участники:**

- `MechPawn A`: `MechComponent`, `LocomotionComponent`,
  `EquipmentComponent` (слот с ракетой, боезапас, кулдаун), `InventoryComponent`.
- `MechPawn B`: `MechComponent` (броня), `LocomotionComponent`.
- `ContentCatalog`: `ItemDef` оружия, `BulletDef` ракеты, `EffectDef` взрыва.
- Подсистемы: `CombatSystem`, `MovementSystem`, `SpawnSystem`, `QuestSystem`,
  `GameMode`.

**Шаги:**

1. **Ввод/решение.** Игрок нажимает огонь: `Presentation::InputMapper`
   создаёт `PlayerIntent{FireWeapon, actor=A, slot}` и передаёт
   `PlayerController`; тот после базовой проверки контекста отправляет
   `GameCommand{FireWeapon}` в `World::SubmitCommand`. Если A — NPC,
   `AIController` отправляет ту же команду сам. Команда попадает в
   `CommandQueue`.
2. **Фаза `CombatSystem`.** В своём тике подсистема забирает
   `FireWeapon`, проверяет оружие/патроны/кулдаун, списывает боеприпас и
   ставит кулдаун, через чистые правила (`core/*_rules`) вычисляет скорость,
   урон, радиус взрыва и время жизни, публикует `WeaponFired` и просит
   `SpawnSystem` создать снаряд (`SpawnRequest` с `ProjectileActor` +
   `ProjectileComponent`: владелец A, `BulletDef`, скорость, урон, радиус,
   lifetime).
3. **Фаза `SpawnSystem`.** Создаёт `ProjectileActor` в позиции дула;
   снаряд попадает в `World` и снимок, но впервые двигается в следующем тике.
4. **Следующие тики, `MovementSystem`.** Двигает снаряд через
   `PhysicsWorld`/`TerrainQuery` (sweep от старой позиции к новой). При
   попадании в B или террейн записывает `Impact` в `ProjectileComponent` и
   не наносит урон.
5. **Следующая фаза `CombatSystem`.** Обрабатывает `Impact`:
   - считает урон ракеты/взрыва с учётом брони и расстояния через чистые
     правила;
   - уменьшает `MechComponent.armor` цели; при необходимости применяет
     импульс к `LocomotionComponent`;
   - публикует `DamageApplied` (цель, источник, урон, оружие) и
     `ProjectileImpact` (позиция, эффект);
   - помечает снаряд на удаление; если броня ≤ 0 — публикует
     `ActorDestroyed` (источник, причина).
6. **`QuestSystem`, `GameMode`, `SpawnSystem`.** `QuestSystem` обновляет
   табутаску по `ActorDestroyed`/`DamageApplied`; `GameMode` обновляет
   `GameState`; `SpawnSystem` планирует добычу/респавн; очистка удаляет
   снаряд и мёртвого актёра.
7. **`EventBus`/`WorldSnapshot`.** События тика фиксируются для внешних
   подписчиков; собирается снимок (броня B, удалённый снаряд, позиции).
8. **`ScriptRuntime::PostTick`.** Моды получают `WeaponFired`,
   `DamageApplied`, `ActorDestroyed` и могут поставить команды на следующий
   тик.
9. **`ReplicationSession`.** Отправляет появление/обновление/удаление
   снаряда и изменения актёров/состояния; на другой стороне они становятся
   replicated-объектами/событиями.
10. **`Presentation`.** По `WeaponFired` — вспышка/звук/отдача; по снимку и
    replicated-событиям — модель и интерполяция полёта ракеты; по
    `ProjectileImpact` — взрыв/звук; по `DamageApplied` — HUD/вспышка брони;
    по `ActorDestroyed` — удаление модели и эффект уничтожения.

Схема:

```text
InputMapper / AIController
  → PlayerIntent (player) → PlayerController → GameCommand
  → World::SubmitCommand → CommandQueue
  → CombatSystem: валидация, патроны/кулдаун, WeaponFired, SpawnRequest
  → SpawnSystem: ProjectileActor
  → след. тик MovementSystem: полёт + PhysicsWorld.sweep → Impact
  → CombatSystem: урон/взрыв → DamageApplied, ProjectileImpact,
    ActorDestroyed
  → QuestSystem / GameMode / SpawnSystem / очистка
  → EventBus + WorldSnapshot
  → ScriptRuntime.postTick / ReplicationSession.flush / Presentation.apply
```

Ключевые границы: `GameMode` не считает урон, `Presentation` не решает
попадание, `net` не применяет правила, Lua не вмешивается в середину тика.

### 5.2. Взятие чекпоинта и pass effect

**Сейчас.** `CheckLuaModePass` в `src/network.cpp` читает глобальный
`network_object_store`, а `src/units/hobj.cpp` одновременно обновляет
статистику, шлёт `player_body` и вызывает `SOUND_SUCCESS`,
`MapD.CreateLight`, `EffD.CreateDeform`.

**Станет.** Обнаружение прохождения — часть `GameMode`/`ModeSystem`: режим
читает replicated-прогресс через `ReplicatedObjects`/`GameState`, сравнивает
с `expected`, пишет прогресс в `GameState`, публикует `CheckpointPassed`
(актёр, индекс, количество, координаты) и при необходимости вызывает
`ModeViewGateway::SetSpawn/SetCompass`. `WorldSubsystem`/`GameMode` не
вызывают звук/свет/деформацию. `Presentation::PassEffectPresenter` получает
`CheckpointPassed` и `content::ModePresentationDef::pass_effect` и применяет
эффект через `EffectsGateway`/`AudioGateway` (на переходном этапе —
legacy-адаптеры, вызывающие `SOUND_SUCCESS`, `MapD.CreateLight`,
`EffD.CreateDeform`). `hobj.cpp` больше не знает о режимах и эффектах.

```cpp
// game/modes/checkpoint_race_mode.cpp
void CheckpointRaceMode::OnTick(ModeContext &ctx, base::TimeMs dt_ms) {
    auto progress = ctx.state.ProgressFor(ctx.local_station);
    if (!progress.has_value()) return;
    if (progress->passed <= last_passed_) return;
    const auto *checkpoint = FindCheckpoint(ctx, last_passed_);
    ctx.events.Publish(CheckpointPassed{
        .actor = ctx.local_actor,
        .checkpoint_index = last_passed_,
        .passed = progress->passed,
        .total = progress->total,
        .at = checkpoint ? checkpoint->position : ctx.local_position
    });
    last_passed_ = progress->passed;
}

// presentation/world/pass_effect_presenter.cpp
void PassEffectPresenter::Apply(const game::GameEvent &event,
                                const content::ModePresentationDef &view) {
    const auto *passed = std::get_if<game::CheckpointPassed>(&event);
    if (!passed) return;
    const auto &fx = view.pass_effect;
    if (fx.sound == "success") audio_.PlaySuccess();
    if (fx.light_radius > 0)
        effects_.CreateLight(passed->at, fx.light_radius, fx.light_intensity);
    for (int i = 0; i < fx.deform_count; ++i)
        effects_.CreateDeformAround(passed->at, fx.deform_radius);
}
```

### 5.3. Модель и подпись replicated-объекта (`snake`)

**Сейчас.** `network_object_world.cpp::NetworkObjectWorldQuant` читает
глобальный `network_object_store`, `Describe` достаёт свойства и вызывает
`ScriptedWorldSpawn`; `ScriptedWorldObject::DrawQuant` рисует подпись через
legacy `aOutText32clip`.

**Станет.** `ReplicationSession` отдаёт `ReplicatedObjectView` и события
через контракт `game::ReplicatedObjects`; `World`/`GameState` хранят
replicated-объекты как `ReplicatedActor`/`ReplicatedObjectComponent`.
`presentation::NetObjectPresenter` вычисляет `RenderedObjectDescriptor`
(модель, подпись с fallback на id, позиция, z, scale percent) и обновляет
кэш дескрипторов; `WorldPresenter::Render` рисует модель и подпись через
`engine::Renderer` и `LabelRenderer` (перенос clipping/шрифта
`DrawLabelText`). `ScriptedWorldObject` и `NetworkObjectWorldQuant`
остаются только в legacy-адаптере и затем удаляются; `net` больше не
включает `units/scripted_world_object.h`.

### 5.4. Торговля и магазин

**Сейчас.** Команда Lua проходит цепочку `LiveScriptSession` →
`LiveCommandSink` → `vangers::uvs::BuyFromShop()` → `uvsVanger`/`uvsShop`/
`ActD`; `CollectShop()` в `live_bridge.cpp` читает `ActD`/`uvsShop`, а
правила магазина дублируются в `core/shop.h`.

**Станет.** `Presentation::Ui`/Lua формируют `PlayerIntent` или
`GameCommand{BuyItem}`; `PlayerController`/`World::SubmitCommand` передают
команду в `EconomySystem`. `EconomySystem` владеет `ShopState` города (или
хранит их в `World`), использует `core::Shop`/`core::*_rules` для проверки
цены/склада/объёма трюма, списывает кредиты у `PlayerState` (или
`WalletComponent` актёра, если так решено для NPC), добавляет предмет в
`InventoryComponent`, публикует `TradeCompleted`. `WorldSnapshot` отдаёт
read-only `ShopView`; `Presentation/Ui` строит `ShopViewModel` и
форматирует строки (бывшие `uvsLiveShopListRows`). `live_bridge`/адаптер на
время миграции конвертирует `uvsShop`/`uvsVanger` ↔ `World`/`ShopState` и
обратно, но правила уже вызывает `EconomySystem`.

### 5.5. `GameData` → `ContentCatalog` + загрузчики

**Сейчас.** `script/live_session.h` хранит `GameData data_` и отдаёт
изменяемую ссылку `Data()`; `game_data.cpp` одновременно грузит `.prm`,
хранит определения, принимает `LoadContentPacks`, держит `TypeRegistry` и
`GameModeRegistry`.

**Станет.** `ContentCatalog` неизменяем после сборки; загрузчики пишут в
него, а `mods` отвечает за схему/поведение модов. `ModHost` возвращает
`CompiledModSet`; `ContentLoader` загружает legacy-каталог и mod-контент и
делает `Seal()`:

```cpp
auto compiled = mods::ModHost{}.Load(mods_root, data_root);
if (!compiled.ok()) return compiled.status();

auto catalog = content::ContentLoader{}
    .LoadLegacyDirectory(data_root)
    .LoadModContent(compiled.value())
    .Seal();
if (!catalog.ok()) return catalog.status();

auto deps = script::ScriptDependencies{
    .world = world.get(),
    .objects = net ? static_cast<game::ReplicatedObjects *>(net.get())
                   : static_cast<game::ReplicatedObjects *>(local_objects.get()),
    .content = catalog.value().get(),
    .presentation = presentation.get(),
    .save = save.get(),
};
auto script = std::make_unique<script::ScriptRuntime>(deps);
```

`GameData::FindItem/FindMech/FindWorld` становятся
`ContentCatalog::Find*`; `BuildLocalNetworkObjectTypes` читает типы из
`ContentCatalog`; `LiveScriptSession::Data()` удаляется, а
`vangers.content.data`/`ctx.content` работают через `script::api` над
`deps.content`. Реестры типов/режимов — внутренняя часть загрузчика/каталога.

### 5.6. `LiveScriptSession` и `live_bridge`: от `Live*Sink` к контрактам

**Сейчас.** `LiveScriptSession` имеет отдельные setter'ы под каждый
`Live*Sink`, а `live_bridge.cpp` реализует их все в одном файле и ходит в
legacy-глобалы.

**Станет.** `ScriptRuntime` получает агрегат контрактов
(`ScriptDependencies`); каждый `ctx`-неймспейс реализован отдельным
адаптером `script/api/*`, а legacy-bridge становится тонким связывающим
слоем:

```cpp
void ScriptRuntime::PostTick(const game::WorldSnapshot &snapshot,
                             std::span<const game::GameEvent> events) {
    EmitSnapshot(snapshot);              // ctx.world видит read-only снимок
    DispatchEvents(events);              // ctx.events
    DrainCommandIntents(*deps_.world);   // ctx.world.command.* -> SubmitCommand
    DrainObjectIntents(*deps_.objects);  // ctx.net.objects.*
    DrainEffectIntents(*deps_.effects);  // ctx.fx -> bounded queue
    DrainAudioIntents(*deps_.audio);     // ctx.audio
}
```

`script/live_session.cpp` расщепляется на `script/runtime/*` (VM, события,
таймеры, RNG, save, очереди) и `script/api/*` (`world`, `content`, `objects`,
`mode`/`multiplayer_mode`, `input`, `fx`, `audio`, `ui`, `save`).
`live_bridge.cpp` временно остаётся в `app/legacy_bridge` и постепенно
сводится к конвертации `uvsVanger` ↔ `MechPawn`/`PlayerState` и передаче
данных в контракты.

### 5.7. Игровой цикл, RTO и `NetworkON`

**Сейчас.** `road.cpp` (RTO-объекты) управляет переходами через
`GameQuantReturnValue`, а `hobj.cpp`/`mechos.cpp` проверяют `NetworkON` и
`GlobalStationID` прямо в симуляции.

**Станет.** `Application` задаёт явный порядок тиков, `World` — фиксированный
шаг симуляции, а сетевые факты приходят в домен через `ModeContext`/
`StationId`, `ReplicationSession` и события:

```cpp
int Application::Run() {
    while (!quit_) {
        presentation_->PollInput(*player_controller_);
        if (net_) net_->Poll(transport_events_);
        const auto now = clock_.NowMs();
        accumulator_ += clock_.DeltaMs();
        const auto step = world_->FixedStepMs(); // например, 50 мс / 20 Гц
        script_->PreTick(++tick_, now);
        while (accumulator_ >= step) {
            world_->Tick(step);
            accumulator_ -= step;
            if (net_) net_->FlushReplication();
            if (auto next = app_state_machine_.ConsumeRequestedTransition(world_))
                SwitchState(*next);
        }
        const auto snapshot = world_->Snapshot();
        const auto events = world_->DrainExternalEvents();
        script_->PostTick(*snapshot, events);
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

### 5.8. C++-режимы и Lua-режимы: единый `GameMode`

**Сейчас.** В `network.cpp` живут два параллельных пути: глобальный
`game_mode_runtime` (`GameModeRuntime` с `GameModeObjectBackend`) и
Lua-ветка с `live_game_mode_bridge`/`CheckLuaModePass`/`IsLuaMode`;
`hobj.cpp` вызывает статические `NetworkGameMode*` и сам применяет
presentation.

**Станет.** `World` владеет одним `GameMode`, выбранным фабрикой по
`content::ModeDefinition::kind`; оба варианта работают с `ReplicatedObjects`,
`GameState` и `ModeContext`:

```cpp
std::unique_ptr<GameMode> CreateGameMode(
    const content::ModeDefinition &definition, ModeDeps deps) {
    if (definition.kind == "lua")
        return std::make_unique<LuaModeRuntime>(definition, deps.script, deps.mods);
    if (definition.kind == "checkpoint_race")
        return std::make_unique<CheckpointRaceMode>(definition, deps);
    if (definition.kind == "timed_race")
        return std::make_unique<TimedRaceMode>(definition, deps);
    return std::make_unique<DefaultGameMode>(definition, deps);
}
```

`CheckpointRaceMode`/`TimedRaceMode` переносятся из
`network_game_mode_runtime.*` на `game::ModeContext`/`ReplicatedObjects`;
`LuaModeRuntime` вызывает хуки поведения через `script::ScriptRuntime` и
использует тот же контракт. `GameModePassEvent`/`GameModeFinishEvent`
заменяются `GameEvent`/`ModeViewGateway`, ветки `IsLuaMode` исчезают из
`net` и `presentation`.

### 5.9. Сохранение и загрузка

**Сейчас.** Сохранение складывается из legacy-вызовов и сырых структур:
`GeneralSystemSave(out)` (`road.cpp`/`univang.cpp`/`live_bridge.cpp`),
`uvsLiveScriptingSave(out)` (`VLS1/VRS1/VTS1`), отдельные форматы
`LiveScriptSession::SaveScriptState`/`HeadlessWorld::Save`.

**Станет.** `SaveManager` (в `app`) собирает версионированные DTO от
домена, скриптов и репликации; адаптеры читают старые версии:

```cpp
struct GameSaveDto {
    int version = 1;
    game::Tick tick{};
    game::TimeMs now_ms{};
    WorldSaveDto world;       // GameState/PlayerState/актёры/подсистемы
    ModeSaveDto mode;
};

struct SaveBundle {
    GameSaveDto game;
    script::SaveStateDto script;
    net::ReplicationSaveDto net_replicated;
};

class SaveManager {
public:
    Status Save(const SaveBundle &bundle, const std::filesystem::path &path);
    Result<SaveBundle> Load(const std::filesystem::path &path);
    // внутри: выбор кодека по версии + миграция старых форматов
};
```

`GeneralSystemSave/Load` и `uvsLiveScriptingSave/Load` на период миграции
становятся legacy-кодеком внутри `SaveManager`, а не частью `World`/`net`.

---

## 6. Карта переносов: что откуда куда

### 6.1. Игровой цикл, мир и юниты

| Сейчас | Куда | Что переносим | Что оставляем/удаляем |
| --- | --- | --- | --- |
| `src/road.cpp` | `src/app/*` | цикл, RTO-переходы, загрузка/сохранение, меню-решения, инициализация подсистем | точка входа и сборка `AppContext`; legacy-экраны — через presentation |
| `src/runtime.h` | `src/app/state_machine.*` | описание состояний/таймеров | RTO-глобалы удаляются после замены переходами |
| `src/uvs/univang.cpp` — данные | `src/content/loaders/*`, `src/game/world/*` | разбор миров/городов/переходов/цен, Universe/Worlds/Towns/Passages | чтение файлов остаётся в content-loader'е |
| `src/uvs/univang.cpp` — правила | `src/game/systems/*`, `actors`, `world`, `quests` | торговля, магазин, квесты, рейтинг, vanger-логика, переходы | UI/диалоги/тексты — в presentation |
| `src/uvs/univang.cpp` — UI | `src/presentation/ui`, `hud` | экраны, диалоги, подсказки, отрисовка | прямые вызовы ActInt из логики удаляются |
| `src/units/mechos.cpp` — логика | `src/game/actors`, `systems`, `world` | состояние меха/актёра, движение, устройства, оружие, урон, ресурсы, смерть/респавн | физические запросы — через `PhysicsWorld`/`TerrainQuery` |
| `src/units/mechos.cpp` — представление | `src/presentation/world`, `effects`, `audio` | отрисовка меха, частицы, звук, подписи, HUD-подсказки | — |
| `src/units/hobj.cpp` — симуляция | `src/game/framework`, `actors`, `systems` | реестр/диспетчер объектов, quant, статические объекты, пули, сенсоры | сортировка/проекция/отрисовка — в presentation |
| `src/units/hobj.cpp` — сеть/режимы | `src/net/replication`, `game/modes`, `presentation` | `NetInit`/`NetworkWorld*` → net/app; `NetworkGameMode*`/эффекты → mode/presentation | удалить игровые ветки из диспетчера юнитов |
| `src/units/items.cpp` | `src/game/actors`, `systems`, `presentation` | предметы/устройства/оружие/патроны/стафф-логика | отрисовка/палитра/частицы — в presentation/engine |
| `src/units/sensor.cpp`, `moveland.cpp`, `track.cpp`, `effect.cpp` | `src/game/systems`, `actors`; `engine`; `presentation/effects` | сенсоры, триггеры, взаимодействие с террейном, эффекты | визуальные эффекты — в presentation/engine |
| `src/units/scripted_world_object.cpp` | `src/presentation/world` + `src/game/actors` | рендер модели/подписи/масштаба; физические объёмы/спавн | прямые вызовы `aOutText32clip`/`XGR_*` — только в presentation |
| `src/uvs/diagen.cpp`, `screen.cpp` | `src/game/systems` (Quests); `presentation` | диалоговая логика; отрисовка экранов | разделить по тому же принципу |

### 6.2. Сеть, репликация и режимы

| Сейчас | Куда | Что переносим | Что оставляем/удаляем |
| --- | --- | --- | --- |
| `src/network.cpp` — транспорт/сессия/протокол | `src/net/transport`, `session`, `protocol` | сокеты, пакеты, handshake, список серверов, игроки, статистика сети | без игровых правил и UI-состояния |
| `src/network.cpp` — режимы/UI | `src/game/modes`, `src/presentation` | `LiveGameModeBridge`, `CheckLuaModePass`, `NetworkGameMode*`, компас/spawn/pass/finish | особые ветки `IsLuaMode` удаляются |
| `src/network_object.cpp`, `network_object_store.*` | `src/net/replication` | модель объекта, свойства, snapshot, события, валидация, access | глобальный `network_object_store` заменяется внедряемым store |
| `src/network_object_world.cpp` | `src/presentation/world` | создание/обновление видимых объектов по snapshot, подписи/модели | сеть не знает о `ScriptedWorldObject` и рендере |
| `src/network_game_mode_runtime.*` | `src/game/modes` | C++-драйверы checkpoint/timed race, цикл режима, работа с replicated-объектами | view-дескрипторы применяются presentation, а не `hobj` |
| `src/network_game_settings.*`, `network_mod_manifest.*`, `network_protocol.h` | `src/net/protocol`, `content`/`mods` | настройки игры/модов, handshake-артефакты, wire-format | значения и версии артефактов не меняются |
| `src/zmod_client.*`, `xsocket.*`, `network_cancel.*` | `src/net/transport` | транспортный клиент, сокеты, отмена сетевых операций | — |

### 6.3. Скрипты, контент и моды

| Сейчас | Куда | Что переносим | Что оставляем/удаляем |
| --- | --- | --- | --- |
| `src/script/behavior_host.*`, `mod_behavior.*`, `mod_manifest.*`, `mod_schema*`, `mod_hash.*`, `mod_limits.*`, `mod_sandbox.*`, `mod_diagnostics.*`, `mod_tool.*`, `script_host.*` | `src/mods/*` | загрузку/валидацию/компиляцию схем и поведения, хеши, песочницу, CLI | не зависеть от `uvs`/`units`/`actint` |
| `src/script/script_engine.*`, `lua_runtime.*`, `lua_object.*`, `live_save.*`, `headless_save.*` | `src/script/runtime/*` | VM, события, таймеры, RNG, save-формат, лимиты | — |
| `src/script/live_session.*` | `src/script/api/*` + `src/app`/`script/runtime` | разбить на фасады `world`, `content`, `net`, `mode`, `input`, `fx`, `audio`, `ui`; очереди и планирование тика | не читать legacy-структуры напрямую |
| `src/script/world_api.*`, `ui_model.*`, `tabutask_host.*` | `src/script/api/*`, `src/presentation/ui`, `game/systems` | world-запросы через контракт; UI-модели и тексты — presentation; tabutask-хуки — фасад quests | — |
| `src/script/game_data.*` | `src/content/catalog/*`, `src/content/loaders/*` | определения item/mech/world/town/passage/model/bullet/effect/music/sound/message, реестры типов/режимов, `.prm`-загрузчики | убрать хранение runtime-состояния и legacy-указателей |
| `src/script/type_registry.*`, `game_mode.*` | `src/content/model/*` | схемы типов/режимов, валидация, хеши, реестры | общие для `net`, `mods`, `game` |
| `src/script/headless_world.*` | `src/game/headless/*` или test support | детерминированный эталон/адаптер сессии | использовать как тестовый `World`, не как отдельную правду |
| `src/uvs/live_bridge.cpp` | `src/app/legacy_bridge/*` (временно) → удалить | снимки/команды/адаптеры контрактов, физические/эффектные/аудио gateway-интерфейсы | после этапов 4–6 остаётся тонкое связывание |
| `src/uvs/live_commands.cpp`, `live_orders.*`, `live_trade.*`, `live_inventory.*` | `src/game/systems`, `actors`, `framework` | правила и применение команд | legacy-специфичные проверки — в адаптер |
| `src/uvs/live_content.cpp` | `src/content/apply/*` | применение mod-определений к каталогу/рантайму | — |
| `src/script/network_game_mode_runtime.cpp` | `src/game/modes` | см. выше | — |

### 6.4. Представление, платформа и движок

| Сейчас | Куда | Что переносим | Что оставляем/удаляем |
| --- | --- | --- | --- |
| `src/actint/*`, `src/iscreen/*`, `src/ui/*` | `src/presentation/ui`, `input` | экраны, виджеты, рендер UI, раскладки, ввод, локализацию | доступ к домену — только через view models/интенты |
| `src/script/ui_model.cpp`, `uvsLive*Lines` | `src/presentation/ui` | форматирование панелей/подсказок/меню | — |
| `src/core/*` | `src/game/rules/*` (или `vangers_core` внутри `game`) | чистые правила/value-типы; затем доменные подсистемы, владеющие состоянием | дублирование правил в legacy удаляется |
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
| Размывание роли `World`/`GameState`/`GameMode`/`WorldSubsystem` | зафиксировать инварианты §3.8 и проверять их на ревью; новые типы класть в модуль по ответственности, а не в общий `game` |
| Слишком мелкая нарезка компонентов/подсистем | компонент — данные/одна способность, подсистема — один домен; не создавать класс/интерфейс без самостоятельной ответственности или второго потребителя |

### 7.1. Рекомендуемый первый шаг

1. Закрыть этап 0 (этот документ + guard + контрактные заголовки).
2. Выполнить ARCH-10–13: вынести `Application`/`AppContext` и скелет
   `World` с headless-тиком.
3. Выполнить ARCH-20–24: `Actor`/компоненты, контроллеры, `GameState`/
   `GameMode`/`PlayerState`, `EventBus`, `WorldSnapshot`, подсистемы.
4. Параллельно начать ARCH-30/40: разделить сеть/репликацию/режимы и
   контент-каталог; затем вести вертикальные срезы по одному домену.

---

## 8. Критерии готовности программы

1. `vangers_game` (домен и фреймворк) собирается и тестируется headless без
   `presentation`, `net`, Lua и legacy.
2. В `game` нет вызовов рендеринга, звука, UI, сокетов, Lua и legacy-глобалов;
   в `presentation` нет игровых правил; в `net` нет правил режимов и
   отрисовки.
3. `World` — единственный владелец изменяемого мирового состояния; роли
   `GameMode`/`GameState`/`PlayerState`/`WorldSubsystem` соблюдены; каждый
   домен имеет один набор правил, дубли из legacy удалены после
   shadow/replay-паритета.
4. Все объекты мира представлены `Actor` + компонентами; новые сущности не
   требуют правок базового класса или общего варианта `WorldObject`.
5. Встроенные C++-режимы и Lua-режимы работают через общий `GameMode` и общий
   слой replicated-объектов; ветки `IsLuaMode` отсутствуют.
6. `mod_api_ci`, golden-хеши модов, `script_*` тесты, replay/desync и
   совместимость с `vangers-srv` зелёные; контракт модов ревизии 6 не изменён.
7. CMake/include-guard в CI не пропускает запрещённые зависимости; временный
   allowlist legacy-связей пуст, цель `vangers_legacy_compat` удалена.
