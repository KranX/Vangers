# Who owns the state?

Verified at: `84eb5dd779ff4d9d49c330f4ef40b65f30cc2c2a` · [Open with matching source lines](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/state.md)

Here “owner” means the code that maintains or reconstructs a value during
a phase. It does not imply private access. The [global index](globals.md)
separately locates storage. In particular, `Gamer` is not `ActD.Active`,
`CurrentWorld` is not always an index, and credits have two representations.

## One player, three representations

| Phase | Authoritative for this phase | Other references and handoff |
| --- | --- | --- |
| UVS, between representations | `Gamer` points into the `ETail` simulation list. `Pworld` and `Pescave`, `Pspot` or `Ppassage` describe location. `Pitem` and `Pmechos` carry possessions across transitions. | [New game](../../../src/uvs/univang.cpp#L824) selects the player; [load](../../../src/uvs/univang.cpp#L9227) finds the player again. Do not retain either pointer across a rebuilt universe. |
| Driving | `ActD.Active` is the active `VangerUnit`; `uvsPoint` links back to UVS. Its `DeviceData` chain holds live items with `ActIntBuffer`. The matrix knows placement. | [`Go2World`](../../../src/units/mechos.cpp#L8311) consumes `Pitem`, not a synchronized copy. [`Go2Universe`](../../../src/units/mechos.cpp#L8140) clears that list and rebuilds it; normally `data0/data1` become `param1/param2` and coordinates come from actint. Special player-replacement paths differ. |
| Town | [UVS exports](../../../src/uvs/univang.cpp#L2468) stock to `GItem/GMechos` and [the player](../../../src/uvs/univang.cpp#L2851) to `GGamer/GGamerMechos`. Rows carry prices, parameters and positions; `curMatrix` and `curItem` control placement and unpaid status. | The player export [deletes the original mechos and frees the list](../../../src/uvs/univang.cpp#L3186). The shop retains non-exported stock. `GCharItem` and `GTreasureItem` are separate rows for special offers and treasure. [All six lists](../../../src/actint/ascr_fnc.cpp#L5593) and the matrix are serialized separately. |
| Return to play | [`get_shop`](../../../src/uvs/univang.cpp#L8403) consumes bridge rows via **two different** `get_list_from_ActInt` implementations. The shop and player do not restore the same fields. | Newly created UVS objects replace the rows. [`uvsRestoreVanger`](../../../src/uvs/univang.cpp#L914) can then instantiate the live player. A row pointer is not an item identity. |

**Even the player pointer can change during play.** The [teleport menu](../../../src/units/mechos.cpp#L14057)
selects a target. [`vSetVangerFlag`](../../../src/units/mechos.cpp#L4711)
controls a [special export](../../../src/units/mechos.cpp#L8172) that handles
the Boot Sector separately. With flag zero, [`uvsMakeNewGamerInEscave`](../../../src/uvs/univang.cpp#L10992)
can promote a sleeping vanger, assign it a raffa and demote the former player
to `GAMER_SLAVE`. For an existing slave, [`uvsMakeGamerFromSlave`](../../../src/uvs/univang.cpp#L10980)
transfers the player role and index zero, then [`MOVE_TO_MECHOS`](../../../src/uvs/univang.cpp#L6383)
[rebuilds the live representation](../../../src/units/hobj.cpp#L2683).
A cached `Gamer` pointer can now refer to a former player, even though
the universe was never torn down.

**Two bridges, not one.** [`invItem`](../../../src/actint/actint.h#L415)
has both `item_ptr` (live `actintItemData`) and `void *uvsDataPtr` (town).
[Live → UI](../../../src/actint/ascr_fnc.cpp#L1754) and
[UI → live](../../../src/units/mechos.cpp#L9045) use event codes plus data
pointers, but in different ways. The first [queues the pointer](../../../src/actint/actint.cpp#L5618),
not a copy. [`EventQuant`](../../../src/actint/actint.cpp#L5224) drains the
queue, including events appended during dispatch. The reverse path can
act immediately. For example, activating an empty cirt container on the
ground calls `uvsPoint->gatherCirt`, changes the device's display type and
calls back into actint. [`aciReInitItemXY`](../../../src/actint/ascr_fnc.cpp#L2133)
rebinds both directions and can trigger activation while restoring a slot.
[`aciKillLinks`](../../../src/actint/ascr_fnc.cpp#L2151) breaks
live associations. [`aciInitShopItems`](../../../src/actint/ascr_fnc.cpp#L3029)
binds shop templates by type, but player items by **type and matrix coordinates**;
an unpaired matrix item aborts initialization. These references are not
interchangeable. [Loading](saves.md) even repairs one side before binding.

**Jump charges travel with the mechos, not the UI map.** On [live export](../../../src/units/mechos.cpp#L8170),
`teleport` holds `PassageCount | (Armor & 0xffffff00)`. The player's town row
[carries this word](../../../src/uvs/univang.cpp#L2915) in `param2` and [returns
it](../../../src/uvs/univang.cpp#L2393). [Live setup](../../../src/units/mechos.cpp#L8019)
reads the low byte and clamps to the vehicle limit. [Player replacement](../../../src/units/mechos.cpp#L8354)
can use the high bits for armor. Ordinary [town exit](saves.md#what-must-match)
uses separate `ChangeArmor` and `ChangeEnergy` values.

**Money.** [`aciGetCurCredits/aciUpdateCurCredits`](../../../src/actint/credits.h#L11)
combine/split eight four-bit pieces stored in eight actint/iscreen source
files. The shop, dialogue and UVS all write this balance. On spawning,
[`ActionDispatcher::CreateActive`](../../../src/units/mechos.cpp#L8975)
copies it into the live [`aiGetHotBug/aiPutHotBug`](../../../src/units/mechos.h#L1232)
representation (`aiHotBugData*` and `aiHotBugAdd*`). Live
[earnings](../../../src/units/mechos.cpp#L4090) change that representation;
[`ActionDispatcher::Quant`](../../../src/units/mechos.cpp#L3263) copies it
back to actint. The [save](../../../src/actint/actint.cpp#L8625) stores the
assembled actint integer. Updating only the HUD balance during play can be
undone by the next synchronization.

## Live membership and destruction

**Collision does not transfer ownership immediately.** [`Touch`](../../../src/units/items.cpp#L1499)
records a prospective `Owner` and sets `SOBJ_LINK`. [`ItemsDispatcher::Quant`](../../../src/units/items.cpp#L704)
can reject the pickup, including while awaiting confirmation. On normal
acceptance [`DeviceIn`](../../../src/units/items.cpp#L1129) unlinks the same
object from the world and item lists and adds it to the carrier; the active
player's HUD update is queued. [`DeviceOut`](../../../src/units/items.cpp#L1463)
reverses list membership and only clears `Owner` after drop notifications.
A non-null pointer alone does not tell you where the object is.

| Operation | What happens to identity |
| --- | --- |
| [`DeleteItem`](../../../src/units/items.cpp#L750) or [`DeleteUnit`](../../../src/units/mechos.cpp#L3639) | Unlink and return the slot to [storage](../../../src/units/hobj.cpp#L990). Its address can be reused. [Freeing the pool](../../../src/units/items.cpp#L462) is separate. |
| [Actor disconnect](../../../src/units/mechos.cpp#L3326) | The dispatcher calls `DeleteUnit` then [`ObjectDestroy`](../../../src/units/mechos.cpp#L14032), which also clears active/view references and invalidates AI events. Disconnect is used for travel as well as death. |
| [`uvsVanger::destroy`](../../../src/uvs/univang.cpp#L7941) | The player requests a runtime transition. An NPC notifies tasks, becomes a sleeping slave, returns its mechos, frees cargo and resets orders **in place**. The [unlink calls](../../../src/uvs/univang.cpp#L7996) are commented out. Same pointer, different role. |
| [Universe teardown](../../../src/uvs/univang.cpp#L9365) | Deletes actors through `ETail`, then definition tables and world/town lists. Loading a slot crosses this boundary even if it returns to the same town. |

## Returning to the menu is not a full reset

[`LoadingRTO3`](../../../src/road.cpp#L1265) clears [shop rows](../../../src/actint/ascr_fnc.cpp#L6149)
and [deletes `aScrDisp` and `acsScrD`](../../../src/actint/ascr_fnc.cpp#L5433),
but still needs
`dgD` for [ending text](../../../src/actint/ascr_fnc.cpp#L7346). UVS teardown
comes at [next preparation](../../../src/uvs/univang.cpp#L452); [`diagenPrepare`](../../../src/uvs/diagen.cpp#L703)
assigns a new dispatcher without deleting the old one here. Similarly,
[AML cleanup](../../../src/actint/actintml.cpp#L925) releases scene resources;
[parsing actint again](../../../src/actint/ascript.cpp#L604) replaces `aciML_D`.
Iscreen [frees screen memory](../../../src/iscreen/iscr_fnc.cpp#L1008) but
[guards parsing](../../../src/iscreen/iscr_fnc.cpp#L515) with `iFirstInit`.

Two process-lifetime flags deserve a second-session test. No new-game reset
was found for [`iTheEND`](../../../src/actint/actintml.cpp#L158), which changes
[forced exit](../../../src/iscreen/iscr_fnc.cpp#L811), or [`wasRubeecated`](../../../src/uvs/diagen.cpp#L1970),
which affects a [dialogue condition](../../../src/uvs/diagen.cpp#L1723).
[Loading Diagen v3](../../../src/uvs/diagen.cpp#L2993) explicitly replaces the latter.

## Lifetime and write authority

**Reading the lists:** despite the name, the pointer passed as `tail` to
[`listElem::link`](../../../src/uvs/univang.cpp#L372) points at the first
node. Its `prev` points at the last. `uvsElement::elink` uses separate
`enext/eprev` links. Thus a [dolly](../../../src/uvs/univang.cpp#L4606)
can participate in both a typed list and the simulation chain without being
two owned objects. A traversal is not necessarily a deletion boundary.

| State roots | Lifecycle owner and other writers | What survives |
| --- | --- | --- |
| `XRObjTable`, `GameQuantReturnValue`, `Pause`, frame counters | [xtool](../../../lib/xtool/xtcore.cpp#L268) registers runtime objects created by road. UVS and units can request transitions; [road](../../../src/road.cpp#L1164) consumes the request. | Process/phase control; not a saved program counter. |
| `WorldTail`, `EscaveTail`, `SpotTail`, `PassageTail`, `BunchTail`, `DollyTail`, `ETail` | [UVS setup](../../../src/uvs/univang.cpp#L438) links objects. `WorldTable` and per-world `escT/sptT/pssT` are lookup views, not independent worlds. `ETail` is a simulation chain, not a list of only vangers. [`uniVangDelete`](../../../src/uvs/univang.cpp#L9365) tears down UVS storage. | Persisted in sections, links rebuilt on load. Physical objects come and go while this graph remains. |
| `uvsItemTable`, `uvsMechosTable`, `TabuTaskTypeTail`, `TabuTable`, `MAX_*` | UVS reads definitions [on prepare](../../../src/uvs/univang.cpp#L483) and [on load](../../../src/uvs/univang.cpp#L9086). Type entries also contain mutable usage, constructor and task progress. | Static data and saved counters are combined by position. Changing table order changes meaning. |
| `ConTimer`, `GamerResult`, `uvsCurrentCycle`, `uvsCurrentWorldUnable` | [UVS tick](../../../src/uvs/univang.cpp#L8826) advances time; [bunches](../../../src/uvs/univang.cpp#L4489) drive cycles. Trade, arrivals, tasks and dialogue change results. `aiCutLuck/aiCutDominance` are clamped sums of base and bonus, refreshed on [world open](../../../src/units/hobj.cpp#L541), [player creation](../../../src/units/mechos.cpp#L8984) and [live updates](../../../src/units/mechos.cpp#L3270). | Clock and selected result fields are saved; cycle/availability are derived again from the player's world. |
| `aScrDisp->wMap`, `aciCurJumpCount`, `aciPrevJumpCount` | [Dialogue](../../../src/uvs/diagen.cpp#L2021), [live item effects](../../../src/units/items.cpp#L864) and [network world setup](../../../src/units/hobj.cpp#L4005) can open links. Actint maintains accessibility from the live player's remaining jumps; [passage entry](flows.md#crossing-worlds) reads it back. | Flags and links are in the actint save block, distinct from UVS passage topology and the live sensor. |
| `CurrentWorld`, `prevWorld`, `NewWorldX/Y`, `ChangeArmor/Energy` | [World switch](../../../src/units/hobj.cpp#L2700) selects the live map. [Actint](../../../src/actint/actint.cpp#L4176) temporarily parks its index; [saving](../../../src/actint/ascr_fnc.cpp#L5589) swaps it back. Sensors write handoff values. | UVS saves the restored index; world-system save includes armor/energy, not the active unit. |
| `GameD`, `ActD`, `ItemD`, `MapD`, `EffD`, `uvsKronActive`, `vMap`, `curGMap` | [Units](../../../src/units/hobj.cpp#L541) open and [close](../../../src/units/hobj.cpp#L869) per-world systems and set the UVS live flag. [Terrain](../../../src/terra/vmap.cpp#L257) allocates the map. [`FreeAll`](../../../src/units/hobj.cpp#L4230) distinguishes teardown modes. | World release/reload differs from freeing backing objects. Terrain cache is separate from slot persistence. |
| `iScrDisp`, `aScrDisp`, `aciML_D`, `acsScrD` | [Iscreen](../../../src/iscreen/iscript.cpp#L419) runs the town loop. [Actint, AML and ACS](overview.md#where-to-follow-a-dependency) own inventory, scene sequences and pause/save screens respectively. | Matrix, credits and world links persist, not pending UI events. |
| `dgD`, `dgAbortStatus`, `aci_curLocationName` | UVS selects the town and previews [Diagen](../../../src/uvs/diagen.cpp#L704); actint [starts and ends the real session](flows.md#dialogue-has-two-passes). | Room progress persists, not the session or its pointers. |
| `NetworkON`, `events_in/out`, `main_socket`, `players_list`, `my_server_data`, `my_player_body` | [Client](../../../src/network.cpp#L1938) manages connection/session; [units](../../../src/units/hobj.cpp#L3982) join worlds; [UVS](../../../src/uvs/univang.cpp#L8492) can publish score changes. | Session/wire lifetime. Not a single-player save block. |
| `RNDVAL`, `realRNDVAL` | [Road](../../../src/road.cpp#L284) defines both. [`RND`](../../../src/common.h#L66) mutates `RNDVAL`; [network setup and update order](overview.md#what-a-replay-would-have-to-control) matter. [`realRND`](../../../src/common.h#L92) uses `rand()` like [actint events](../../../src/actint/actintml.cpp#L1027); [effects](../../../src/units/effect.cpp#L46) also have their own generator. | The slot does not capture a complete random stream. Adding calls can change later outcomes. |
| Settings | [`settings_manager()`](../../../src/settings/settings_io.cpp#L705) owns a function-local static, deliberately outside the global index. | Separate TOML file, not restored by choosing a slot. |
