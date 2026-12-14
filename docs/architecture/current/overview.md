# How the game runs

Verified at: `84eb5dd779ff4d9d49c330f4ef40b65f30cc2c2a` · [Open with matching source lines](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/overview.md)

**The game is organized around phases, not independent layers.** UVS simulates
the universe across worlds. The player also has a physical representation in
one loaded world and a different, editable representation in a town. All three
can change gameplay. For example, selecting a shop item transfers a list node;
placing it charges money; leaving reconstructs the player's UVS inventory.
Treating any one of these as the whole transaction misses the other two.

## Dependency map

Arrows mean “calls or directly uses state of”, not directory containment, link
order or message delivery. A double arrow means there is evidence in both
directions, not that every call has a callback. These are selected paths in
the [desktop client](../../../src/CMakeLists.txt#L105), not the server or tools.

**Runtime, interface and universe.** The UI both calls UVS and supplies
state that UVS reads. Follow [a town visit](flows.md#entering-and-leaving-an-escave)
for the order of calls.

```mermaid
flowchart TD
  X[xtool runtime] <--> R[road and runtime objects]
  R <--> G[xgraph display]
  G <--> I[iscreen menus and town loop]
  R --> I
  I --> S[settings and controls]
  R --> A[actint inventory and HUD]
  R --> U[UVS universe]
  I <--> A
  I <--> U
  U <--> A
  U <--> D[Diagen]
  D <--> A
```

**Live world and network.** Repeated nodes are the same subsystems.
The active world is not an isolated physics service: it exchanges state
directly with UVS and actint.

```mermaid
flowchart TD
  R[road] --> K[units live world]
  U[UVS] <--> K
  K <--> A[actint]
  K <--> P[3D dynamics and drawing]
  K <--> T[terrain]
  P <--> T
  P --> A
  R --> T
  T <--> U
  U --> P
  K <--> N[network client and socket]
  I[iscreen] <--> N
  U --> N
  K --> F[effects and sound]
  R --> F
```

**Dependencies that are easy to miss.** In the Linux build, matching
unresolved object symbols (`nm -g`, `U`) to project definitions (`T/D/B`)
checks the arrows above at subsystem level. These references establish a
dependency, not execution frequency or reachability of a particular branch:

- iscreen ticks UVS, but UVS also references iscreen through [two](../../../src/iscreen/iscreen.cpp#L202)
  [pieces](../../../src/iscreen/iscr_fnc.cpp#L340) of [the balance](state.md#one-player-three-representations).
- [3D dynamics](../../../src/3d/dynamics.cpp#L3047) reads `aciKeyboardLocked`
  before dispatching controls and [writes jump indicators](../../../src/3d/dynamics.cpp#L2954).
- [xgraph side panels](../../../lib/xgraph/xside.cpp#L28) query iscreen
  and use `CurrentWorld`. Even the display library knows game state.
- [Network code](../../../src/network.cpp#L2579) calls into units for
  [player removal](../../../src/network.cpp#L37-L40) and [reads the UI player's name](../../../src/network.cpp#L2706).
  [UVS](../../../src/uvs/univang.cpp#L8494) can update and send the player
  body directly; [`NetworkQuant`](../../../src/units/hobj.cpp#L4706), despite
  its name, lives in units.

## Control and time

1. [xtool's application loop](../../../lib/xtool/xtcore.cpp#L203) calls
   [`xtInitApplication`](../../../src/road.cpp#L399). The latter creates and
   [registers](../../../src/road.cpp#L565) runtime objects (RTOs). An RTO gets
   `Init`, repeated `Quant` calls and `Finit`. A nonzero result selects another
   state or exits. `NextID` can be changed at runtime.
2. The [session path](#session-boundaries) depends on how play starts or
   ends. A loaded game visits a town before it opens the live world.
3. [`GameQuantRTO::Quant`](../../../src/road.cpp#L1116) gates play on pause
   and network mode, runs `gameQuant`, then consumes and clears
   `GameQuantReturnValue`. [`gameQuant` calls `iGameMap::draw`](../../../src/road.cpp#L1938);
   **drawing runs the simulation**. [20 and 60 FPS modes](../../../src/iscreen/iextern.cpp#L540)
   set `GAME_TIME_COEFF` to 1 and 3. [Separate counters](../../../src/road.cpp#L1958)
   gate actint, UVS and moving terrain every one or three calls. With a map,
   `GeneralSystemSkip` set and `ChangeWorldSkipQuant` clear, `GameD.Quant`
   runs on **each** call before map rendering and `GameD.DrawQuant`. The
   UVS counter is outside both flags.
4. [`uvsQuant`](../../../src/uvs/univang.cpp#L8826) calls `NetworkQuant`,
   can change cycle progress, and alternates early returns in `IN_SHOP`
   **before** advancing `ConTimer`. The network branch ticks the player,
   bunches and dollies rather than running the normal single-player entity
   loop. The [live dispatcher](../../../src/units/hobj.cpp#L1165) separately
   processes input, map, actors, items, other lists and effects in order.
5. In town [`iQuantSecond`](../../../src/iscreen/iscr_fnc.cpp#L937) can still
   call `uvsQuant` when not paused and `actIntLog` is set. Even
   [waiting for a game result](../../../src/uvs/univang.cpp#L9907) can run
   multiple UVS ticks synchronously. A rendered frame, a UVS tick and a change
   of location are not equivalent units of time.

## Session boundaries

| Route | Work performed, in order |
| --- | --- |
| Start or load | [`LoadingRTO1`](../../../src/road.cpp#L799) prepares UVS and crypt items when its init flag is clear, **even for load**, then initializes actint, live systems and Diagen. [`FirstEscaveRTO`](../../../src/road.cpp#L1030) loads a selected slot before presenting the town. [`uniVangLoad`](../../../src/uvs/univang.cpp#L9072) deletes the initial UVS graph and rebuilds it. |
| New first town | [`FirstShopPrepare(0)`](../../../src/uvs/univang.cpp#L10008) skips the ordinary arrival checks and exports player **before** shop. It still runs the [shop treasure roll](../../../src/uvs/univang.cpp#L2817). |
| Loaded first town | [`prepare_shop(0)`](../../../src/uvs/univang.cpp#L10026) preserves the [saved lists](saves.md#which-version-of-the-town-is-loaded), but [clears `uvsGamerWaitGame`](../../../src/uvs/univang.cpp#L8235-L8255) just [read from the slot](../../../src/uvs/univang.cpp#L9081). Neither first-town path runs the normal [dialogue preview](flows.md#dialogue-has-two-passes). |
| Leave first town normally | [`LoadingRTO2`](../../../src/road.cpp#L946) [finishes the shop](../../../src/uvs/univang.cpp#L10030) (`lastMechos = -1` only for new play), sets up the map and tables, [opens live systems](../../../src/uvs/univang.cpp#L906), [spawns actors and calls `gameQuant` three times](../../../src/road.cpp#L1001). Unlike a [later visit](flows.md#entering-and-leaving-an-escave), it does not test `uvsTownName` before spawning. |
| Return to menu | [`ACS_GLOBAL_EXIT`](../../../src/actint/ascr_fnc.cpp#L5331) requests `LoadingRTO3` while driving or flags a town abort. Both [first](../../../src/road.cpp#L922) and [later](../../../src/road.cpp#L878) town aborts finalize UI without restoring play. [`FreeAll`](../../../src/units/hobj.cpp#L4230) uses mode 0 before first world open, 2 after town entry closed it and 1 for live teardown. Only mode 1 closes the live world here. |
| Exit application | The exit key [while driving](../../../src/actint/actint.cpp#L3608) or [in town](../../../src/iscreen/iscr_fnc.cpp#L820) overrides the normal abort route with a [final image and termination](../../../src/actint/ascr_fnc.cpp#L7490). [Window close](../../../lib/xtool/xtcore.cpp#L248) still calls the current RTO's `Finit` and [application cleanup](../../../src/road.cpp#L1295); it does not schedule the remaining town or menu transitions. |

## What a replay would have to control

[Startup](../../../src/road.cpp#L608) seeds `RNDVAL` from SDL ticks. A network
game [sets it from the server](../../../src/uvs/univang.cpp#L460) during world
generation but [mixes in local ticks afterwards](../../../src/uvs/univang.cpp#L774).
A common initial seed does not give peers a common runtime stream.
In [`uvsQuant`](../../../src/uvs/univang.cpp#L8846) both `RND(1024)` calls
precede their network predicates and the alternating shop return. Even a
tick that leaves the clock unchanged advances the generator. Moving a
predicate or running one extra tick can change later [shop offers](../../../src/uvs/univang.cpp#L5796).

## Where to follow a dependency

The source tree supplies [task definitions](../../../data/tabutask.prm),
interface scripts and selected assets, not the complete game data set
([resource requirements](../../../README.md#L22)). For tables like `item.prm`,
`worlds.prm` and `price.prm` the evidence here is the [file list and readers](../../../src/uvs/univang.cpp#L204),
not the contents of a particular installed edition.

| Area | Inputs, responsibilities and calls out |
| --- | --- |
| UVS | [`uniVangPrepare`](../../../src/uvs/univang.cpp#L438) reads parameter tables and links worlds, towns, passages, actors and tasks. [`uvsVanger::Quant`](../../../src/uvs/univang.cpp#L6021) advances orders/status and can request an RTO switch or call the live world. |
| Live world (also called Kron in the code) | [`GeneralSystemOpen`](../../../src/units/hobj.cpp#L541) initializes per-world systems; [`VangerUnit`](../../../src/units/mechos.cpp#L5870) interprets sensors. [`uvsapi.h`](../../../src/units/uvsapi.h) declares cross-calls, but code also dereferences UVS objects directly. |
| Map, simulation and output | [`vrtMap`](../../../src/terra/vmap.cpp#L858) loads the selected map; [dynamics](../../../src/3d/dynamics.cpp#L3021) and [rendering](../../../src/road.cpp#L1982) use terrain. [Moving terrain](../../../src/units/moveland.cpp), [particles](../../../src/particle/particle.cpp), [dast](../../../src/dast/poly3d.cpp), [sound](../../../src/sound/sound.cpp#L444) and palette code participate in world or frame lifetimes. Display and audio backends live in [xgraph](../../../lib/xgraph/xgraph.cpp) and [xsound](../../../lib/xsound/xsound.cpp). |
| Menus and inventory | [`ParseScript`](../../../src/iscreen/iscript.cpp#L415) builds iscreen menus and town screens. [`aParseScript`](../../../src/actint/ascript.cpp#L594) creates both the HUD/inventory dispatcher and the location animation dispatcher. Actint sends [live item events](../../../src/actint/item_api.h#L265) and directly edits UVS rows. |
| Town animation vs pause screens | In a [town tick](../../../src/actint/ascr_fnc.cpp#L2020), actint handles input and events, then [AML](../../../src/actint/actintml.cpp#L819) runs scene timers, sequences and events before redraw. Pause and save use a separate [ACS screen dispatcher](../../../src/actint/sscript.cpp#L170) and [event queue](../../../src/actint/aci_scr.cpp#L980), not AML. |
| Dialogue | UVS [checks a session](../../../src/uvs/univang.cpp#L8262); Diagen [evaluates conditions](../../../src/uvs/diagen.cpp#L1567) via `uvsgetDGdata` and [executes commands](../../../src/uvs/diagen.cpp#L1901) that can change luck, money and the requested town. |
| Multiplayer | [World open/close](../../../src/units/hobj.cpp#L3972) call [client world/session operations](../../../src/network.cpp#L2134) over [XSocket](../../../src/xsocket.cpp). [Protocol identifiers](../../../src/multiplayer.h) are shared contracts, not local pointers. See the existing [NetID notes](../../../multiplayer-netid-architecture-notes.md), [desync investigation](../../../multiplayer-desync-investigation-2026-05-17.md) and [refactor proposal](../../../multiplayer-network-refactor-plan.md); the proposal is not a description of shipped behavior. |
| Settings and input | [Controls](../../../src/iscreen/controls.cpp#L204), [gamepad](../../../src/xgamepad.cpp) and [settings I/O](../../../src/settings/settings_io.cpp#L657) have a different persistence lifetime from a save slot. [`vangers_settings`](../../../src/CMakeLists.txt#L7) is a separate library. |

## Three existing data paths

- **Parameter tables.** [`PrmFile::init`](../../../src/uvs/univang.cpp#L315)
  uses the [3D parser](../../../src/3d/3dgraph.cpp#L93) for plain or packed
  input, then splits its buffer into tokens. [Terrain](../../../src/terra/vmap.cpp#L766) calls the
  same UVS reader, despite having a [second class definition](../../../src/terra/vmap.cpp#L84)
  without the [UVS constructor](../../../src/uvs/univang.h#L443).
  Changing that layout in only one file would break a cross-module contract.
- **UI events.** In [default binary mode](../../../CMakeLists.txt#L13), [iscreen](../../../src/iscreen/iscr_fnc.cpp#L514)
  loads `oftr.scb` or `oftr2.scb`; [actint](../../../src/actint/ascr_fnc.cpp#L621)
  normally loads `aci_hi*` and `acs_low*` after the [desktop menu](../../../src/road.cpp#L771)
  clears `actintLowResFlag`. [`compile_iscreen_scripts`](../../../src/CMakeLists.txt#L156)
  builds the two `oftr` files, not the actint set. A source `.inc` edit
  alone does not change a binary-mode session. In [text mode](../../../src/iscreen/iscript.h#L8),
  [`aInit`](../../../src/actint/ascr_fnc.cpp#L640) supplies binary output
  paths as well as source names.
- **Dialogue.** With `DIAGEN_TEST` off, [`FileBox`](../../../src/uvs/diagen.cpp#L3067)
  loads [`diagen.text` or `diagen_eng.text`](../../../src/uvs/diagen.cpp#L129).
  [Named entries](../../../src/uvs/diagen.cpp#L806) supply each [room's
  text, cell grid and queries](../../../src/uvs/diagen.cpp#L2126).
  [Commands are a fixed C++ vocabulary](../../../src/uvs/diagen.cpp#L1911);
  execution depends on the [phase of the visit](flows.md#dialogue-has-two-passes).
