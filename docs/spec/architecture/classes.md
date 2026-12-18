# Реестр классов целевой C++-архитектуры

Статус: **design plan / companion to [plan.md](plan.md)**.

Документ перечисляет C++-классы, интерфейсы и типы, которые должны быть
созданы при миграции на архитектуру из [plan.md](plan.md). Типы
сгруппированы по **модулям и ролям игрового фреймворка**, а не общим
списком по всему слою.

Обозначения:

- `*` — имя или состав типа выводится из сигнатур/примеров плана и требует
  фиксации при реализации соответствующего среза.
- `State` — изменяемые данные, `View` — read-only снимок наружу,
  `System`/`Subsystem` — логика мира, `Command`/`Event` — вход/выход домена,
  `Gateway` — запрос во внешний слой, `Adapter` — реализация контракта.
- Домен: `game/world`, `game/framework`, `game/actors`, `game/systems`,
  `game/modes`, `game/replication`, `content`, `presentation`, `script`,
  `mods`, `net`, `app`, `engine`, `base`.

---

## 1. `vangers::base`

Модуль: `base/*`.

| Тип | Вид | Назначение |
| --- | --- | --- |
| `Vec2i` | `struct` | Целочисленная 2D-точка/вектор мира. |
| `Vec3i` | `struct` | Целочисленная 3D-точка/вектор. |
| `Angle` | `struct` | Угол в игровых единицах (1/4096 оборота, 0..4095). |
| `Status` | `struct` | Код и текст ошибки; `Ok()`/`Error(code, message)`. |
| `Result<T>` | `struct` (шаблон) | Значение + `Status` для операций с возможной ошибкой. |
| `Clock` | `interface` | Детерминированное время: `NowMs()`, `DeltaMs()`. |
| `Rng` | `interface` | Именованные детерминированные потоки случайных чисел. |

Алиасы: `ActorId` (`uint32_t`), `WorldObjectId`/`ReplicatedObjectId`
(`uint64_t`), `StationId` (`uint8_t`), `WorldId` (`uint16_t`), `Tick`
(`uint64_t`), `TimeMs` (`int64_t`).

---

## 2. `vangers::app`

Модуль: `app/*`.

| Класс / тип | Вид | Назначение |
| --- | --- | --- |
| `AppContext` | `class` | Composition root/аналог `GameInstance`: владеет `ContentCatalog`, `ModHost`, `ScriptRuntime`, `SaveManager`, `Presentation`, `NetSession`, `Application`; создаёт/уничтожает `World`. |
| `Application` | `class` | Главный цикл, фиксированный шаг симуляции, вызовы presentation/script/net/world, переходы состояний. |
| `AppStateMachine` | `class` | Явные переходы `Menu → Loading → Escave/World → Finish`; заменяет RTO/`GameQuantReturnValue`. |
| `AppState` | `enum class` * | Состояния приложения: `Menu`, `Loading`, `Escave`, `World`, `Finish`. |
| `AppOptions` | `struct` * | Параметры запуска/создания `AppContext`. |
| `SaveManager` | `class` | Сборка/загрузка `SaveBundle`, выбор версии кодека, миграция legacy-форматов. |
| `SaveGateway` | `interface` * | Контракт сохранения для `ScriptDependencies`/скриптов. |
| `SaveCodec` | `interface` * | Версионированный кодек `SaveBundle`/DTO; legacy-форматы — отдельные адаптеры версий. |
| `SaveBundle` | `struct` | Пакет сохранения: `GameSaveDto`, `script::SaveStateDto`, `net::ReplicationSaveDto`. |
| `GameSaveDto` | `struct` | Версионированный DTO игры: `version`, `tick`, `now_ms`, `WorldSaveDto`, `ModeSaveDto`. |
| `WorldSaveDto` | `struct` * | DTO `GameState`/`PlayerState`/актёров/подсистем. |
| `ModeSaveDto` | `struct` * | DTO состояния активного `GameMode`/режима. |
| `PlayerProfileDto` | `struct` * | DTO постоянных данных игрока (`PlayerState`). |

---

## 3. `vangers::game::framework`

Модуль: `game/framework/*`. Это ядро игрового фреймворка: контейнер мира,
объектная модель, контроллеры, состояние, события и снимки.

### 3.1. World и объектная модель

| Тип | Вид | Назначение |
| --- | --- | --- |
| `World` | `final class` | Мир и игровая сессия: `Tick(dt)`, `SubmitCommand`, `Snapshot`, `Subscribe`, `FindActor`, `QueueSpawn`, `QueueDestroy`; владеет `GameState`, `GameMode`, `Actor`-ами, подсистемами, `EventBus`. |
| `Universe` | `class` | `game/world`: граф миров, городов и переходов; переносится/оборачивается из `core::Universe`. |
| `WorldDeps` | `struct` * | Явные зависимости `World`: контент, `PhysicsWorld`, `TerrainQuery`, `Clock`, `Rng`, репликация, настройки. |
| `GameModeConfig` | `struct` * | Параметры выбора/настройки активного режима при создании мира. |
| `Actor` | `class` | Единая сущность мира: `ActorId`, мир, позиция/радиус/ориентация, активность, компоненты, `ReplicationId`. |
| `ActorComponent` | `class` | Базовый компонент-способность/данные актёра; владелец — `Actor`. |
| `SpawnRequest` | `struct` * | Запрос `World`/`SpawnSystem` на создание актёра и его компонентов. |
| `DestroyRequest` | `struct` * | Запрос на удаление/отложенное уничтожение актёра. |
| `ActorId` / `WorldId` | alias | Идентификаторы актёра и мира. |

### 3.2. Контроллеры и игровые роли

| Тип | Вид | Назначение |
| --- | --- | --- |
| `Controller` | `class` | Аналог `AController`: владеет possessed pawn, выдаёт `GameCommand`. |
| `PlayerController` | `class` | Игрок в мире: `PlayerIntent` → проверка контекста → `GameCommand` в `World::SubmitCommand`. |
| `AIController` | `class` | Решение ИИ по роли/профилю NPC → те же `GameCommand`. |
| `PlayerState` | `struct`/`class` | Постоянные данные игрока: кредиты, удача, доминация, рейтинг, квесты/табутаски, ключи, артефакты/профиль; связь с `MechPawn`. |
| `GameState` | `class` | Общее/реплицируемое состояние мира и сессии: тик/время, игроки, прогресс режима, счёт, флаги. Не хранит правила. |
| `GameMode` | `interface` | Правила активного режима: lifecycle (`OnStart`, `OnWorldEnter`, `OnTick`, `OnObjectChanged`, `OnCommand`, `OnFinish`), `Snapshot`. |
| `ModeContext` | `struct` | Контекст режима: `World`, `GameState`, `ReplicatedObjects`, `EventBus`, `ModeViewGateway`, `ContentCatalog`, настройки, локальный игрок/станция. |
| `ModeViewGateway` | `interface` | Единственный канал view-запросов режима: `SetSpawn`, `SetCompass`, `ShowMessage`, `Finish`. |
| `ModeSettingsView` | `struct` * | Read-only значения настроек активного режима для `ModeContext`. |
| `ModeDeps` | `struct` * | Зависимости фабрики режимов (`script`, `mods`, контент, мир). |
| `WorldSubsystem` | `class` | Базовый класс доменной подсистемы мира: `Initialize`, `Tick`, `Shutdown`, обработка своих команд/событий. |

### 3.3. Снимки, команды, события, подписки

| Тип | Вид | Назначение |
| --- | --- | --- |
| `WorldSnapshot` | `struct` | Неизменяемый снимок тика: тик/время/мир/локальный игрок, view-состояния актёров/объектов, replicated-объекты, состояние режима. |
| `ActorView` | `struct` * | Read-only снимок актёра для внешних слоёв (id, вид, позиция, имя, состояние). |
| `GameCommand` | `variant` | Типизированная команда-мутация мира; тонкая обёртка над доменными командами. |
| `PlayerIntent` | `variant`/`struct` * | Локальное намерение игрока/ввода до преобразования в `GameCommand`. |
| `GameEvent` | `variant` | Типизированный факт домена; тонкая обёртка над доменными событиями. |
| `GameEventListener` | `interface` | Подписчик на `GameEvent`. |
| `EventBus` | `class` | Детерминированная доставка событий: внутренние подписчики в тике, внешние — после тика. |
| `Subscription` | `class` * | RAII-подписка на события/репликацию. |
| `CommandQueue` | `class` * | Очередь команд и запросов, применяемых в разрешённых фазах тика. |

---

## 4. `vangers::game::actors`

Модуль: `game/actors/*`.

### 4.1. Актёры

| Тип | Вид | Назначение |
| --- | --- | --- |
| `MechPawn` | `class` | Управляемый вангер/мехос (игрок или NPC); набор компонентов мехоса и владение контроллером/`PlayerState`. |
| `ItemActor` | `class` | Выпавший предмет/сокровище/контейнер в мире. |
| `ProjectileActor` | `class` | Пуля/ракета/снаряд в полёте. |
| `SensorActor` | `class` | Триггер, чекпоинт, зона или датчик. |
| `StaticActor` | `class` | Улей, растение, бочка, статический объект. |
| `CreatureActor` | `class` | Бибы, рыбы, куклы, фермеры и другие существа. |
| `ReplicatedActor` | `class` | Объект, пришедший из сетевой репликации; хранит типизированные свойства. |

### 4.2. Компоненты

| Тип | Вид | Назначение |
| --- | --- | --- |
| `MechComponent` | `class` | Модель мехоса, броня, энергия, кислород, объём, ремонт/повреждения. |
| `LocomotionComponent` | `class` | Позиция/скорость/угол/сцепление и параметры движения мехоса. |
| `InventoryComponent` | `class` | Трюм: предметы, контейнеры, объёмы, стопки. |
| `EquipmentComponent` | `class` | Оружейные и приборные пазы, состояние оружия/устройств, боезапас, кулдауны. |
| `PickupComponent` | `class` | Подбираемый предмет/сокровище/контейнер. |
| `ProjectileComponent` | `class` | Параметры снаряда: владелец, `BulletDef`, скорость, урон, радиус, lifetime, наведение, `pendingImpact`. |
| `TriggerComponent` | `class` | Радиус/тип срабатывания сенсора или зоны. |
| `StaticComponent` | `class` | Данные статического объекта/постройки. |
| `CreatureComponent` | `class` | Данные существа/роль/параметры поведения. |
| `DamageableComponent` | `class` * | Общая добавка для объектов, которым можно наносить урон (если не входит в `MechComponent`/`StaticComponent`). |
| `ReplicatedObjectComponent` | `class` | Типизированные свойства replicated-объекта и связь с `ReplicationId`. |

### 4.3. View-типы состояния актёров

| Тип | Вид | Назначение |
| --- | --- | --- |
| `MechView` | `struct` * | Снимок мехоса/экипировки для HUD и Lua. |
| `ProjectileView` | `struct` * | Снимок снаряда для presentation/сети. |
| `ItemView` | `struct` * | Снимок предмета/подбираемого объекта. |
| `CreatureView` | `struct` * | Снимок существа для presentation. |

---

## 5. `vangers::game::systems`

Модуль: `game/systems/*`.

### 5.1. Подсистемы мира

| Класс | Вид | Модуль | Назначение |
| --- | --- | --- | --- |
| `TravelSystem` | `WorldSubsystem` | `game/systems/travel` | Переходы между мирами, маршруты, заказы перемещения. |
| `MovementSystem` | `WorldSubsystem` | `game/systems/movement` | Движение мехосов и снарядов, физика/коллизии через `PhysicsWorld`/`TerrainQuery`. |
| `CombatSystem` | `WorldSubsystem` | `game/systems/combat` | Выстрелы, оружие, урон, взрывы, смерть, уничтожение. |
| `InteractionSystem` | `WorldSubsystem` | `game/systems/interaction` | Подбор предметов, сенсоры, триггеры, контакты с существами/объектами. |
| `EconomySystem` | `WorldSubsystem` | `game/systems/economy` | Магазины, цены, покупка/продажа, кража, награды; владеет `ShopState`. |
| `QuestSystem` | `WorldSubsystem` | `game/systems/quests` | Табутаски, сюжетные стадии, диалоговая логика. |
| `SpawnSystem` | `WorldSubsystem` | `game/systems/spawn` | Создание/удаление актёров, выпадение предметов, респавн. |
| `ModeSystem` | `WorldSubsystem` | `game/systems/modes` | Связка `World` с активным `GameMode`, `ModeContext` и `GameState` режима. |

### 5.2. Доменное состояние и view-типы систем

| Тип | Вид | Модуль | Назначение |
| --- | --- | --- | --- |
| `ShopState` | `class` | `game/systems/economy` | Состояние магазина города: ассортимент, цены, склад; обёртка/владелец `core::Shop`. |
| `ShopView` | `struct` * | `game/systems/economy` | Read-only снимок магазина для UI/Lua/снимка мира. |
| `ModeSnapshot` | `struct` | `game/modes` | Снимок прогресса режима без presentation-полей. |
| `InventoryView` | `struct` * | `game/systems` | Read-only представление инвентаря для UI/скриптов. |

### 5.3. Доменные команды и события

Точные имена команд/событий уточняются при срезах; ниже — минимальный
набор из плана. Они лежат в namespace соответствующего домена
(`vangers::game::combat`, `economy`, `travel`, `quests`, `spawn`, `inventory`,
`modes`).

| Namespace / домен | Команды | События |
| --- | --- | --- |
| `game::inventory` | `AddItem`, `RemoveItem`, `DropItem`, `AttachDevice`, `DetachDevice` | `ItemAdded`, `ItemRemoved`* |
| `game::economy` | `BuyItem`, `SellItem`, `BuyMech`, `SellMech` | `TradeCompleted` |
| `game::actors` / `movement` | `MoveActor` | `ActorMoved` |
| `game::combat` | `FireWeapon`, `DamageActor` | `WeaponFired`, `DamageApplied`, `ProjectileImpact`, `ActorDestroyed` |
| `game::travel` | `EnterTown`, `TravelWorld` | `WorldChanged` |
| `game::spawn` | `SpawnWorldObject`, `DespawnWorldObject` | `ObjectSpawned`, `ObjectRemoved` |
| `game::quests` | команды выдачи/сдачи задания * | события прогресса/награды * |
| `game::modes` | `SubmitModeIntent` | `CheckpointPassed`, `ModeFinished` |
| `game::framework` | `TickAdvanced` (событие тика) | — |

---

## 6. `vangers::game::modes`

Модуль: `game/modes/*`.

| Класс | Вид | Назначение |
| --- | --- | --- |
| `DefaultGameMode` | `final class` | Обычная игра по миру (`WorldMode`): базовые правила мира/спавна без специального финиша. |
| `CheckpointRaceMode` | `final class` | Встроенный C++-режим гонки по чекпоинтам. |
| `TimedRaceMode` | `final class` | Встроенный C++-режим гонки на время. |
| `LuaModeRuntime` | `final class` | Lua-режим поверх `ScriptRuntime`, реализующий `GameMode`. |
| `NoopGameMode` | `final class` * | Пустой режим для тестов/сессий без правил. |
| `ModeContext` | `struct` | См. также `game/framework`; передаётся в `GameMode`. |
| `ModeViewGateway` | `interface` | См. также `game/framework`; единый канал view-запросов режима. |

Функция `CreateGameMode(const content::ModeDefinition&, ModeDeps)` создаётся
в `game/modes/mode_factory.*` (свободная функция, не класс).

---

## 7. `vangers::game::replication`

Модуль: `game/replication/*`.

| Тип | Вид | Назначение |
| --- | --- | --- |
| `ReplicatedObjects` | `interface` | Контракт репликации для `game`: `List/Find/Create/Update/Delete/Subscribe`, локальные станция/мир, `NextClientSequence`. |
| `ReplicatedObjectView` | `struct` | Read-only view replicated-объекта с типизированными свойствами (`Find/Text/Int`). |
| `ReplicatedObjectCreate` | `struct` | Запрос создания replicated-объекта. |
| `ReplicatedObjectUpdate` | `struct` | Частичное обновление позиции/радиуса/видимости/команды/свойств. |
| `ReplicatedObjectListener` | `interface` | Подписчик на события created/updated/removed. |
| `PropertyType` | `enum class` | `Int`, `Bool`, `Text` (общий schema-тип; может жить в `content/schema`). |
| `PropertyValue` | `struct` | Именованное типизированное свойство. |
| `VisibleTo` | `enum class` | `SameWorld`, `Owner`, `Team`, `Everyone`. |

---

## 8. `vangers::game::contracts`

Узкие headless-контракты, которые `game` получает извне и которые
реализуются `engine`/`app`/тестами.

| Тип | Вид | Назначение |
| --- | --- | --- |
| `PhysicsWorld` | `interface` | Движение/коллизии/sweep/raycast без привязки к движковым и legacy-типам. |
| `TerrainQuery` | `interface` | Высота/тип поверхности/деформация/проходимость для симуляции. |

---

## 9. `vangers::content`

Модуль: `content/*`.

### 9.1. Schema и определения

| Тип | Вид | Модуль | Назначение |
| --- | --- | --- | --- |
| `PropertySchemaDef` | `struct` | `content/schema` | Схема свойства объекта: имя, тип, диапазон, лимит текста, обязательность. |
| `ItemDef` | `struct` | `content/model` | Определение предмета: имя, размер, количество, параметры (включая параметры оружия). |
| `MechDef` | `struct` | `content/model` | Определение мехоса: имя, модель, характеристики, цена. |
| `WorldDef` | `struct` | `content/model` | Определение мира: имя, размеры карты. |
| `TownDef` | `struct` | `content/model` | Определение города: имя, мир, тип, координаты, торговля. |
| `PassageDef` | `struct` | `content/model` | Определение прохода: откуда, куда, координаты. |
| `ModelDef` | `struct` | `content/model` | Определение 3D-модели. |
| `BulletDef` | `struct` | `content/model` | Определение снаряда: имя, параметры ракеты/пули/эффекта. |
| `EffectDef` | `struct` | `content/model` | Определение эффекта. |
| `MusicDef` | `struct` * | `content/model` | Определение музыки. |
| `SoundDef` | `struct` * | `content/model` | Определение звука. |
| `MessageDef` | `struct` * | `content/model` | Определение текстового сообщения/строк диалога. |
| `ObjectTypeDef` | `struct` | `content/model` | Тип replicated-объекта: имя, версия, видимость, свойства. |
| `ModeSlotDef` | `struct` * | `content/model` | Слот режима (`slot`, `object_type`). |
| `AccessRuleDef` | `struct` * | `content/model` | Правило доступа create/update/remove для слота. |
| `SettingDef` | `struct` * | `content/model` | Описание настройки режима. |
| `PassEffectDef` | `struct` | `content/model` | View-описание эффекта прохождения чекпоинта. |
| `FinishViewDef` | `struct` | `content/model` | View-описание завершения режима. |
| `ModePresentationDef` | `struct` | `content/model` | View-описание режима: модель/масштаб/подпись чекпоинта, pass/finish, стартовое сообщение. |
| `ModeDefinition` | `struct` | `content/model` | Правила режима: имя, версия, `kind`, слоты, access, настройки, поля прогресса; без отрисовки. |
| `ModeCheckpointDef` | `struct` * | `content/model` | Чекпоинт/звено маршрута режима. |
| `ModeTransitionDef` | `struct` * | `content/model` | Ребро маршрута чекпоинтов. |
| `ModeStageDef` | `struct` * | `content/model` | Стадия многоэтапного/многомирового режима. |
| `ModeStageTransitionDef` | `struct` * | `content/model` | Переход между стадиями режима. |
| `ModeSpawnPointDef` | `struct` * | `content/model` | Точка спавна режима. |

### 9.2. Каталог, загрузчики, реестры

| Класс | Вид | Модуль | Назначение |
| --- | --- | --- | --- |
| `ContentCatalog` | `class` | `content/catalog` | Неизменяемый read-only каталог определений и поиск по имени/id. |
| `ContentLoader` | `class` | `content/loaders` | Загрузка legacy-каталога и mod-контента, сборка и `Seal()` каталога без Lua VM. |
| `ObjectTypeRegistry` | `class` * | `content/model` | Внутренний/строительный реестр типов объектов; снаружи используется `ContentCatalog`. |
| `ModeRegistry` | `class` * | `content/model` | Внутренний/строительный реестр режимов; поиск и хеш каталога. |

---

## 10. `vangers::script` и `vangers::mods`

### 10.1. `vangers::script`

| Тип | Вид | Модуль | Назначение |
| --- | --- | --- | --- |
| `ScriptRuntime` | `class` | `script/runtime` | Планировщик скриптов: `Initialize`, `PreTick`, `PostTick`, `OnGameEvent`, `Shutdown`; владеет `ScriptEngine`, очередями интентов. |
| `ScriptEngine` | `class` | `script/runtime` | Изолированная Lua VM, песочница, лимиты, RNG, save. |
| `ScriptDependencies` | `struct` | `script/runtime` | Агрегат контрактов для скриптов: `World`/снимок/команды, `ReplicatedObjects`, `ContentCatalog`, presentation-gateway, `SaveGateway`. |
| `ScriptEventBus` | `class` * | `script/runtime` | События/таймеры скриптового слоя и очередь событий для Lua-фасадов. |
| `SaveStateDto` | `struct` * | `script/runtime` | Версионированный DTO состояния скриптов для `SaveBundle`. |
| `WorldApi` | `class` | `script/api` | Фасад `ctx.world`/`vangers.world`: снимок + команды. |
| `ContentApi` | `class` | `script/api` | Фасад `ctx.content`/`vangers.content` над `ContentCatalog`. |
| `ObjectsApi` | `class` | `script/api` | Фасад объектов/replicated-объектов над `ReplicatedObjects`. |
| `ModeApi` | `class` * | `script/api` | Фасад `ctx.multiplayer_mode`/режима над `ModeContext`/`ModeViewGateway`. |
| `InputApi` | `class` * | `script/api` | Фасад ввода/интентов (`ctx.input`). |
| `FxApi` | `class` | `script/api` | Фасад эффектов `ctx.fx` над `EffectsGateway`. |
| `AudioApi` | `class` | `script/api` | Фасад звука `ctx.audio` над `AudioGateway`. |
| `UiApi` | `class` | `script/api` | Фасад UI/текстов над `PresentationGateway`. |
| `SaveApi` | `class` | `script/api` | Фасад `vangers.save` над `SaveGateway`. |

Регистрация Lua-пространств имён выполняется свободными функциями
`PushWorldApi`, `PushContentApi`, `PushObjectsApi`, `PushModeApi`,
`PushFxApi`, `PushAudioApi`, `PushUiApi`, `PushSaveApi` (и при необходимости
`PushInputApi`) в `script/api`.

### 10.2. `vangers::mods`

| Тип | Вид | Модуль | Назначение |
| --- | --- | --- | --- |
| `ModHost` | `class` | `mods` | Фасад загрузки/валидации/компиляции модов: `Load(...) -> Result<CompiledModSet>`; schema dump/hash/CLI. |
| `ScriptHost` | `class` | `mods` | Оркестрация Lua-модулей/манифестов/зависимостей над `ScriptEngine`; переносится из `src/script/script_host.*`. |
| `BehaviorHost` | `class` | `mods` | Жизненный цикл behavior-хуков и schema 2 callback'ов модов; переносится из `src/script/behavior_host.*`. |
| `CompiledModSet` | `struct` | `mods` | Неизменяемый результат компиляции: пакеты, схемы, поведение, хеши. |
| `ModPackage` | `struct` | `mods` | Один mod-пакет с манифестом, hash'ами и статусом. |
| `CompiledModSchemaMap` | `type` (map) * | `mods` | Набор скомпилированных схем модов. |
| `CompiledModBehaviorMap` | `type` (map) * | `mods` | Набор скомпилированного поведения модов. |
| `ModHashSet` | `struct` / `type` * | `mods` | Агрегированные хеши пакетов/манифестов/схем/поведения. |

---

## 11. `vangers::net`

### 11.1. Транспорт и протокол

| Тип | Вид | Модуль | Назначение |
| --- | --- | --- | --- |
| `TransportSession` | `interface` | `net/transport` | Контракт транспорта: `Connect`, `Poll`, `Send`, `Disconnect`. |
| `ServerEndpoint` | `struct` * | `net/transport` | Адрес/параметры подключения. |
| `TransportEvents` | `struct` * | `net/transport` | События транспорта, собираемые `Poll`. |
| `ProtocolCodec` | `class` | `net/protocol` | Кодирование/декодирование wire-записей и handshake-артефактов. |

### 11.2. Репликация

| Тип | Вид | Модуль | Назначение |
| --- | --- | --- | --- |
| `ReplicationStore` | `class` | `net/replication` | Внедряемое хранилище записей репликации, события created/updated/removed, валидация свойств/access. |
| `ReplicationSession` | `final class` | `net/session` | Реализация `game::ReplicatedObjects` поверх `TransportSession`, `ProtocolCodec`, `ReplicationStore`. |
| `LocalReplicatedObjects` | `final class` | `net/replication` | In-memory реализация `game::ReplicatedObjects` для одиночной игры и headless-тестов. |
| `ReplicatedRecord` | `struct` * | `net/replication` | Внутренняя запись store: id, тип, позиция, владелец, мир, свойства (ранее `NetworkObjectRecord`). |
| `ReplicatedCreateRequest` | `struct` * | `net/replication` | Запрос создания в wire/store-формате. |
| `ReplicatedUpdateRequest` | `struct` * | `net/replication` | Запрос обновления в wire/store-формате. |
| `ReplicationSaveDto` | `struct` * | `net/replication` | Версионированный DTO replicated-состояния для `SaveBundle`. |

> В legacy-коде/части документации могут встречаться имена
> `NetworkObjectRecord`, `NetworkObjectStore`, `NetReplicatedObjectView`,
> `NetReplicatedSaveDto`. Целевые имена — `Replicated*`; старые имена
> допустимы только в адаптерах до этапа удаления legacy.

---

## 12. `vangers::presentation`

### 12.1. Фасад, ввод и мир

| Класс/тип | Вид | Модуль | Назначение |
| --- | --- | --- | --- |
| `Presentation` | `final class` | `presentation` | Фасад представления: `PollInput`, `Apply(snapshot, events)`, `Render`, доступ к `Ui`/`Audio`/`Effects`, реализация `ModeViewGateway`/`PresentationGateway`. |
| `InputMapper` | `class` | `presentation/input` | `PlatformEvent` → `PlayerIntent`/`UiIntent`. |
| `WorldPresenter` | `class` | `presentation/world` | `WorldSnapshot`/`GameEvent` → `WorldView`, отрисовка мира через `engine::Renderer`. |
| `NetObjectPresenter` | `class` | `presentation/world` | Descriptor/визуализация replicated-объектов по их свойствам (модель, подпись fallback id, масштаб, z). |
| `PassEffectPresenter` | `class` | `presentation/world` | Применение `ModePresentationDef::pass_effect` по `CheckpointPassed`. |
| `LabelRenderer` | `class` | `presentation/world` | Отрисовка подписей/текста мира (clipping/шрифт `DrawLabelText`). |
| `Ui` | `class` | `presentation/ui` | Экраны, меню, магазин, инвентарь, диалоги, карта, HUD; view-модели → `UiIntent`/команды. |
| `WorldView` | `struct` | `presentation/world` | Собираемое view-состояние мира: объекты, актёры, компас, сообщения. |
| `RenderedObject` / `RenderedActor` | `struct` | `presentation/world` | Отрисовываемые объект/актёр. |
| `RenderedObjectDescriptor` | `struct` | `presentation/world` | Описание отрисовки replicated-объекта. |
| `CompassView` / `WorldMessageView` | `struct` | `presentation/world` | View-состояние компаса и сообщений мира. |
| `UiIntent` | `variant`/`struct` * | `presentation/ui` | Намерение UI (экран, меню, диалог), обрабатывается presentation/application. |
| `ShopViewModel` / `InventoryViewModel` | `struct` * | `presentation/ui` | View-модели магазина/инвентаря из снимков. |
| `HudState` | `struct` * | `presentation/hud` | Состояние HUD локального игрока. |
| `PlatformEvent` | `struct` | `presentation/input` | Платформенное событие ввода. |

### 12.2. Гейтвеи и эффекты

| Класс/тип | Вид | Модуль | Назначение |
| --- | --- | --- | --- |
| `EffectsGateway` | `interface` | `presentation/effects` | `Apply(const EffectRequest&)`. |
| `AudioGateway` | `interface` | `presentation/audio` | `Apply(const AudioRequest&)`. |
| `PresentationGateway` | `interface` | `presentation/ui` | Сообщения, HUD, переходы экранов для скриптов/режимов. |
| `EffectRequest` | `struct` | `presentation/effects` | Запрос эффекта (kind, name, placement, координаты, мощность). |
| `AudioRequest` | `struct` | `presentation/audio` | Запрос звука/музыки (name, distance, kind). |
| `EffectsSystem` / `AudioSystem` | `class` * | `presentation/effects`, `presentation/audio` | Реализации gateway поверх `engine`/legacy-адаптеров. |

---

## 13. `vangers::engine`

Модуль: `engine/api/*`, `engine/impl/*`.

| Тип | Вид | Назначение |
| --- | --- | --- |
| `Renderer` | `interface`/фасад | Рендеринг моделей, мира и UI-примитивов для `presentation`; без `XGR_*` в `game`. |
| `AudioOutput` | `interface`/фасад | Проигрывание звуков/музыки. |
| `InputSource` | `interface`/фасад | Платформенный ввод → `PlatformEvent`. |
| `ResourceLoader` | `interface`/фасад | Загрузка моделей/текстур/звуков/ресурсов движка. |
| `PhysicsWorldAdapter` | `class` * | Реализация `game::PhysicsWorld` поверх движковой/legacy-физики. |
| `TerrainQueryAdapter` | `class` * | Реализация `game::TerrainQuery` поверх движкового террейна. |

---

## 14. Временные legacy-адаптеры

Создаются только на период миграции и удаляются на этапе 7.

| Класс | Модуль | Назначение |
| --- | --- | --- |
| `LegacyRuntime` | `app/legacy_bridge` | Единый адаптер доступа к legacy-глобалам (`CurrentWorld`, `WorldTable`, `Gamer`, `ActD`, `NetworkON`, `GlobalStationID`). |
| `LegacyAudioAdapter` | `presentation/audio` | `AudioGateway` поверх `SOUND_*`. |
| `LegacyEffectsAdapter` | `presentation/effects` | `EffectsGateway` поверх `MapD.CreateLight`/`EffD.CreateDeform`. |
| `LegacyPresentationAdapter` | `presentation/ui` | Обёртка legacy-экранов/диалогов в presentation-контракты. |
| `LegacySaveCodec` | `app/persistence` | Кодек legacy-версий сохранения (`GeneralSystemSave/Load`, `uvsLiveScriptingSave/Load`). |
| `LegacyUvsBridge` | `app/legacy_bridge` | Тонкий адаптер конвертации `uvsVanger`/`uvsShop` ↔ `MechPawn`/`PlayerState`/`ShopState` и передачи данных в контракты. |

---

## 15. Существующие типы, которые не пересоздаются

| Существующий тип | Целевое положение |
| --- | --- |
| `core::*_rules` (`armor_rules`, `combat_rules`, `device_rules`, `item_rules`, `quest_rules`, `reward_rules`, `shop_rules`, `trade_rules`, `vanger_rules`, `sensor_rules`, `bullet_rules`, `world_generation` и др.) | Чистые правила/value-типы; остаются в `game/rules` или `vangers_core` внутри слоя `game`. |
| `core::Inventory`, `core::Shop`, `core::ItemInstance` | Value/rule-модели; runtime-состояние переходит в `InventoryComponent`, `ShopState`, `World`. |
| `core::Universe` | Переносится/оборачивается в `game/world` (граф миров/городов/переходов). |
| `core::ActorState` | Заменяется `Actor`/`MechPawn`/компонентами и view-снимками. |
| `ScriptEngine`, `LuaObjectRuntime`, `ScriptHost`, `BehaviorHost`, модульные компоненты `mod_*` | Переносятся в `script/runtime`, `script/api`, `mods`; новые обёртки — `ScriptRuntime`, `ModHost`, `ContentLoader`. |
| `HeadlessWorld` | Заменяется `game::World` с тестовыми зависимостями / адаптером. |
| `GameData`, `TypeRegistry`, `GameModeRegistry`, `GameModeDefinition`, `GameModeView` | Заменяются `content::ContentCatalog`/`ContentLoader`, `ObjectTypeRegistry`, `ModeRegistry`, `ModeDefinition`, `ModePresentationDef`. |

### Не создавать заново (legacy, подлежит удалению)

`Live*Sink` (`LiveCommandSink`, `LiveEffectSink`, `LiveAudioSink`,
`LivePhysicalSink`, `LiveNetworkSink`, `LiveModeSink`), `LiveScriptSession`,
`LiveGameModeBridge`, `CheckLuaModePass`, `IsLuaMode`,
`NetworkObjectWorldQuant`, `ScriptedWorldObject`, `GameQuantRTO`,
`GameQuantReturnValue`, `gqObj`, старые `GameModeRuntime`/
`GameModeObjectBackend`, `NetworkGameMode*` API, глобальный
`network_object_store`, `GameObject`/`WorldObject`-диспетчер `hobj.cpp` —
legacy-код, заменяемый типами выше и удаляемый по мере миграции.

---

## 16. Имена и детали, требующие фиксации при срезах

1. **Точный список компонентов `MechPawn`.** `MechComponent`,
   `LocomotionComponent`, `InventoryComponent`, `EquipmentComponent`
   определены планом; вопрос — выносить ли `DamageableComponent`/`Wallet`
   отдельно или держать броню/кредиты в `MechComponent`/`PlayerState`.
2. **`BuyMech`/`SellMech` и владение кредитами.** Для игрока кредиты логично
   держать в `PlayerState`; для NPC — либо в `PlayerState`/`AIController`, либо
   в `WalletComponent`. Нужно зафиксировать при срезе экономики.
3. **Имена доменных команд/событий.** В таблице §5.3 указан минимальный
   набор; полный список создаётся при вертикальных срезах, а не заранее.
4. **`Replicated*` vs `NetReplicated*`.** Целевые имена — `Replicated*`;
   старые `NetworkObject*`/`NetReplicated*` остаются только в legacy/адаптерах.
5. **`ModeApi`/`MultiplayerModeApi` и `InputApi`.** В плане перечислены
   пространства имён Lua; нужно решить, является ли каждое отдельным
   классом-фасадом или группой функций внутри `ModeApi`/`ObjectsApi`.
6. **`SaveGateway`/`SaveManager`/`SaveCodec`.** Роли разделены (контракт для
   скриптов, координатор, кодек), но точные сигнатуры и namespace
   (`vangers::app` vs общий contracts) фиксируются на этапе 1/4.
7. **`ModeSettingsView`.** Рекомендуется read-only view над значениями
   `content::SettingDef` в `game::modes`; нужно подтвердить при переносе
   `game_mode.*`.
8. **Структуры контента с `*`.** `MusicDef`/`SoundDef`/`MessageDef`,
   `ModeCheckpointDef`/`ModeTransitionDef`/`ModeStageDef`/
   `ModeStageTransitionDef`/`ModeSpawnPointDef` переносятся из существующих
   `*Definition`/`GameMode*`; точные имена `*Def` фиксируются при переносе
   `game_data.*` и `game_mode.*`.
9. **Фасады `engine`.** Явно определены `Renderer`, `PhysicsWorld`,
   `TerrainQuery`, `AudioOutput`, `InputSource`, `ResourceLoader`; конкретные
   реализации и адаптеры (`PhysicsWorldAdapter`, `TerrainQueryAdapter`)
   уточняются при извлечении `src/3d`, `src/terra`, `src/sound`, `src/video`.
