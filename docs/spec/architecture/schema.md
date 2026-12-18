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

Подробное описание ролей, жизненного цикла, порядка тика и миграции — в
[plan.md](plan.md); реестр классов и типов — в [classes.md](classes.md).
