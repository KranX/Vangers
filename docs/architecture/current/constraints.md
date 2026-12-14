# What limits an extension today?

Verified at: `84eb5dd779ff4d9d49c330f4ef40b65f30cc2c2a` · [Open with matching source lines](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/constraints.md)

This is a list of constraints on the [player paths](flows.md), not a list
of every numeric literal. A count read from a file does not make the rest
of a subsystem variable-sized. Conversely, a reserved count need not be a
hard maximum.

## Identity and capacity

| Domain | What the implementation assumes | What else depends on it |
| --- | --- | --- |
| Universe | [`WORLD_MAX = 10`, `MAIN_WORLD_MAX = 4`, `BIOS_MAX = 3`](../../../src/uvs/univang.h#L18). [`WorldTable` and `ChainMap`](../../../src/uvs/univang.cpp#L254) have different dimensions. [World creation](../../../src/uvs/univang.cpp#L1147) assigns IDs in file order and aborts beyond the table. [`uvsWorldToCross`](../../../src/uvs/univang.cpp#L12845) treats world 7 specially. | [`buildWay`](../../../src/uvs/univang.cpp#L6661) routes outer worlds via `pssT[0]`, then decodes four-bit hops from a 4 × 4 table. [Lighting](../../../src/units/hobj.cpp#L2663) has three entries per world. Adding a map does not add a route or a cycle. |
| UI and network worlds | [`AS_MAX_WORLD = 13`](../../../src/actint/a_consts.h#L205); [NetID](../../../src/multiplayer.h#L116) extracts four bits for world, five for station and six for object type. | [UI links](../../../src/actint/actint.cpp#L857) are also [saved as fixed-width rows](../../../src/actint/actint.cpp#L8652). [World filtering](../../../src/network.cpp#L1620) uses encoded identity. Even IDs differ: [actint](../../../src/actint/a_consts.h#L191) numbers Glorx/Fostral 0/1, [world constants](../../../src/zmod_common.h#L7) use 1/0. [`world_ids`](../../../src/actint/ascr_fnc.cpp#L2672) translates at the boundary. |
| Terrain | [X power 11](../../../src/common.h#L13) means width 2,048. [Map loading](../../../src/terra/vmap.cpp#L648) checks X; [Y size](../../../src/terra/vmap.cpp#L225) is computed from a power. | Wrapping by `size - 1` masks assumes powers of two; changing just the dimensions in data is insufficient. |
| Bunch cycles | The parser only checks [`cycleN > 0`](../../../src/uvs/univang.cpp#L3520), but [each stage](../../../src/uvs/univang.cpp#L3554) needs a dolly in [another main world](../../../src/uvs/univang.cpp#L429). Only [one per world and bios](../../../src/uvs/univang.cpp#L1326) can be created. | For a main-world escave there are at most **three** destinations. A fourth stage leaves generation retrying forever. Cirt also [packs](../../../src/uvs/univang.cpp#L7013) a marker in bit 31 and [three bits per dolly](../../../src/uvs/univang.cpp#L7430) at `3 × gIndex`. Only [indices](../../../src/uvs/univang.cpp#L4588) 1–9 fit intact. |
| Actor simulation | [`ORDER_V_MAX = 8`, `V_MAX_VANGER = 200`, `EMU_MAX = 2`](../../../src/uvs/univang.h#L24). | Eight [serialized order slots](../../../src/uvs/univang.cpp#L5190) and a [literal eight-hop loop](../../../src/uvs/univang.cpp#L6690). 200 is a [race score allocation](../../../src/uvs/univang.cpp#L3498), not a proven population cap. Two [emulation passes](../../../src/uvs/univang.cpp#L8896) precede single-player entity ticks. |
| Screen IDs | [`I_MAX_ID = 2048`](../../../src/iscreen/iscript.cpp#L67) sizes the object table, separate from actint events. | [Registration](../../../src/iscreen/iscript.cpp#L1168) increments the size and reports overflow **at** the limit, not just beyond it. |
| UI events and live slots | [`AS_MAX_EVENT = 50`](../../../src/actint/actint.h#L1143) is queue capacity, not the item-event enum. [`MAX_ACTIVE_SLOT = 8`](../../../src/network.h#L53) sizes client player arrays. | [`actEventHeap::put`](../../../src/actint/actint.cpp#L5618) aborts on overflow. Slot count is also used in [active player setup](../../../src/units/mechos.cpp#L8995). |
| Live items | [`MAX_ITEMS_OBJECT = 3`](../../../src/units/hobj.h#L26) counts **pool kinds**, not item definitions or instances. [`ItemsDispatcher::Init`](../../../src/units/items.cpp#L354) preallocates each from `NumItems` ([desktop startup](../../../src/road.cpp#L787) disables the `RAM16` reduction). | If [a pool is empty](../../../src/units/hobj.cpp#L990), [`addDevice`](../../../src/units/items.cpp#L2228) with an owner tries to reclaim an eligible item of the same kind and retries once. [Rebuilding cargo](../../../src/units/mechos.cpp#L8398) aborts if this still fails. Adding definitions does not increase capacity. |
| Mechos | [Main, raffa and constructor counts](../../../src/uvs/univang.cpp#L531) define ordered ranges. [Constructor UI type](../../../src/uvs/univang.cpp#L2518) is `first + ((type - first) << 2) + stage`. | [Decoding](../../../src/uvs/univang.cpp#L2376) takes two low bits; stage 3 and price 1 have special meanings. [Dialogue](../../../src/uvs/univang.cpp#L10947-L10974) inspects indices 19–23 directly. Reordering also changes the meaning of [saved arrays](../../../src/uvs/univang.cpp#L10518). |
| Tasks and passengers | [Town headers](../../../src/uvs/univang.cpp#L11363) create contiguous task ranges. A task token uses `param2` for index and result bits; a passenger uses it for two town range starts. | [Task save padding](../../../src/uvs/univang.cpp#L9038) fills up to [100 entries](../../../src/uvs/univang.cpp#L23) with pairs of zero integers. **Not a parser cap.** Real records vary by objective count and target. Inserting an entry can renumber towns even if byte length stays constant. |
| Town definitions | [Escaves](../../../src/uvs/univang.cpp#L1401) and [spots](../../../src/uvs/univang.cpp#L1504) accept `none` for treasure. A spot only [creates a shop](../../../src/uvs/univang.cpp#L1470) in a world with an escave. | A town **with** a shop needs a treasure record: [entry](../../../src/uvs/univang.cpp#L8273) and [exit](../../../src/uvs/univang.cpp#L8450) read its type unconditionally. A spot **without** a shop cannot safely take a [price row](../../../src/uvs/univang.cpp#L9972). |
| Dialogue | [Nine rooms, six secret-world names, four poponka variants](../../../src/uvs/diagen.h#L141); [cycle names](../../../src/uvs/diagen.h#L469) use two language slots and a 3 × 3 grid. | [Initialization](../../../src/uvs/diagen.cpp#L2675) reads fixed counts. [Saved room names and query subjects](../../../src/uvs/diagen.cpp#L2997) are lookup keys, not purely display text. |

**The task reserve is already exceeded in the checked-in data.**
[`tabutask.prm`](../../../data/tabutask.prm#L7) has seven groups of 20
entries. Their starting indices are Podish 0, Incubator 20, VigBoo 40,
Lampasso 60, Ogorod 80, ZeePa 100 and B-Zone 120. At 140 entries neither
the [write](../../../src/uvs/univang.cpp#L9049) nor the
[read](../../../src/uvs/univang.cpp#L9285) padding loop runs. There are two
independent compatibility problems:

- **Length.** 135 tasks have one objective, four have two and one has three.
  That is 140 [statuses and 146 progress integers](../../../src/uvs/univang.h#L960)
  (1,144 bytes in the current Linux layout), plus one index per nonzero-status
  `VANGER` target. Appending a single one-objective `ITEM` task adds eight
  bytes. [Loading](../../../src/uvs/univang.cpp#L9252) uses the installed
  definitions, not a schema stored in the slot.
- **Meaning.** Insert a task before Incubator and its start becomes 21.
  Even if the stream layout is repaired, an old passenger destination of
  20 now [resolves by range](../../../src/uvs/univang.cpp#L12146) to
  [Podish](../../../src/uvs/univang.cpp#L1555) for dialogue, but no longer
  [matches either town's start](../../../src/uvs/univang.cpp#L3050) for payment.

## A good is not just a row in a table

Follow NYMBOS through the code before adding an ordinary trade good:

1. [`MAX_ITEM_TYPE`](../../../src/uvs/univang.cpp#L483) is read at runtime.
   `uvsItem::type` indexes a definition; `uvsItemType::type` is a
   [category](../../../src/uvs/univang.h#L250) such as `GOODS`. Named
   [UVS constants](../../../src/uvs/univang.h#L306) assume a particular order.
2. Actint has a [different enum](../../../src/actint/item_api.h#L56) and
   [script-side numbers](../../../data/actint/actint.inc#L55) (`ACI_NYMBOS = 27`).
   [`ActIntType`](../../../src/uvs/univang.cpp#L9579) selects a display variant;
   [`ActInt_to_Item`](../../../src/uvs/univang.cpp#L9792) handles task results,
   scans full IDs before empty IDs and returns −1 on a miss. Collisions can
   resolve to another type. [Shop import](../../../src/uvs/univang.cpp#L1955)
   uses the result as an index. [`ExcludeItems`](../../../src/actint/actint.cpp#L906)
   has [`ACI_MAX_TYPE`](../../../src/actint/item_api.h#L137) (79) entries but the [script assignment](../../../src/actint/ascript.cpp#L1733)
   indexes it directly.
3. [`game.lst`](../../../src/units/hobj.cpp#L439) supplies capacities;
   [`device.lst`](../../../src/units/items.cpp#L357) supplies live definitions.
   [`StuffItemLink`](../../../src/units/items.cpp#L417) matches `UvsDeviceName`
   to UVS names. [Repeated device definitions](../../../src/units/items.cpp#L443)
   overwrite the link for the first matching UVS name. An unknown name
   aborts, but the **reverse** mismatch leaves
   `0x83838383` in the table. [`addDevice`](../../../src/units/items.cpp#L2228)
   dereferences it before checking pool capacity. A good can reach the
   shop without being safe to carry into the world.
4. [Town trade lists](../../../src/uvs/univang.cpp#L1417) and
   [price input](../../../src/uvs/univang.cpp#L9942) already use data.
   Put the town first in each price section: [item names take precedence](../../../src/uvs/univang.cpp#L9957)
   over town names, and the parser has no initial town.
   `Ptrade` describes outgoing goods. [`link_good`](../../../src/uvs/univang.cpp#L1536)
   derives `Pgood` at the named **destination**. [Escaves](../../../src/uvs/univang.cpp#L5751)
   and [spots](../../../src/uvs/univang.cpp#L5896) stamp the origin world in
   the high half of `param1`. [Origin cycles](../../../src/uvs/univang.cpp#L9812)
   advance the age in the low half, even for cargo carried elsewhere.
5. For `N = MAX_ITEM_TYPE`, `Price[i]` and `Price[N+i]` are buy/sell
   inputs; `Price[2N+i]` is a [modifier](../../../src/uvs/univang.cpp#L1375).
   The [save](../../../src/uvs/univang.cpp#L9538) writes N modifiers and N
   availability bytes, not all three bands. [Items](../../../src/uvs/univang.cpp#L9603)
   store numeric indices. In the current Linux slot layout, increasing N
   by one costs **five bytes per serialized shop** ([one integer and one
   char](../../../src/uvs/univang.h#L902)), plus a [usage integer](../../../src/uvs/univang.cpp#L10529)
   for the universe, even if nobody owns the new good. Reordering can
   silently change meaning without changing length.
6. [Per-good statistics](../../../src/uvs/univang.h#L1350),
   [delivery and bonus logic](../../../src/uvs/univang.cpp#L8471),
   [dialogue queries](../../../src/uvs/diagen.h#L100) and
   [the result stream](../../../src/uvs/univang.cpp#L10237) name specific goods.
   A new good need not participate in all of them. A new scripted rule
   would not by itself remove any of these structural constraints.

**A quote depends on the direction of trade.** Shop export makes [one random
draw](../../../src/uvs/univang.cpp#L2655) for the whole list and [scales both
prices](../../../src/uvs/univang.cpp#L2738) of goods by 95–105%. On the
[player side](../../../src/uvs/univang.cpp#L3089), a destination doubles
the base resale price of fresh ordinary cargo; at ages one and two the
factors are 1 and ½. Elsewhere [`GetCoef`](../../../src/uvs/univang.cpp#L9612)
uses the first matching [producer's cycle](../../../src/uvs/univang.cpp#L1567)
or returns 2, which cancels the division by 2. These are inputs to the
[final adjustments](../../../src/uvs/univang.cpp#L3131), not the payout.
A [saved quote](saves.md#which-version-of-the-town-is-loaded) is different again.

## UI contracts beyond item IDs

[High-resolution sources](../../../data/actint/aci_hi.scr#L7) combine item
and mechos definitions with the [world map](../../../data/actint/main_h.inc#L884)
and [location scenes](../../../data/actint/main_h.inc#L1057). C++ looks up
[`Button04` and `Button01`](../../../src/iscreen/iscr_fnc.cpp#L2148) to lock
the shop and exit. [B-Zone speech repair](../../../src/actint/actintml.cpp#L762)
even patches unlock events for specific numeric scene IDs. A replacement
UI must account for both names and event timing. Script headers are not
generated from the C++ headers: compare the [FPS commands](../../../src/actint/aci_evnt.h#L41)
with [the script copy](../../../data/actint/aci_evnt.h).

## Rules hidden in other operations

| Operation that looks local | Observable effect to preserve or explicitly change |
| --- | --- |
| [Enter a town](flows.md#entering-and-leaving-an-escave) | First visit changes dominance. [Escave treasure handling](../../../src/uvs/univang.cpp#L8273) can pay, change dominance and remove cargo. [Spots](../../../src/uvs/univang.cpp#L8310) exclude `NOBOOL` and `PIPKA`. |
| [Prepare dialogue statistics](../../../src/uvs/univang.cpp#L8230) | `_checkDolly_` and `_sellCirt_` report potential deliveries. Their similarly named counterparts commit them. In an escave [`checkDolly`](../../../src/uvs/univang.cpp#L7323) can pay [20,000](../../../src/uvs/univang.cpp#L21), add 10 luck (cap 100), remove the CONLARVER item, disable its dolly and [tick the bunch immediately](../../../src/uvs/univang.cpp#L7346). |
| [Build player price rows](../../../src/uvs/univang.cpp#L3174) | In worlds with escaves, both escaves and spots check deliveries and set the game result. Only escaves credit `sellCirt() * 400`. [Accepted cirt](../../../src/uvs/univang.cpp#L7098) increases cycle progress, can signal `END_CYCLE` and empties the container in the UI and UVS. See [what dialogue can veto](flows.md#dialogue-has-two-passes). |
| [Reconstruct items](../../../src/uvs/univang.cpp#L2358) | [`uvsDomChangeFromItem`](../../../src/uvs/univang.cpp#L11241) can mark first use and grant dominance. `where = 0` skips equipped bonuses, not the first-use branch. |
| [Calculate a mechos quote](../../../src/uvs/univang.cpp#L2542) | The normal and [raffa](../../../src/uvs/univang.cpp#L2614) branches use `/2.0` vs integer `/2` and different clamp/disabled-world guards. The [player quote](../../../src/uvs/univang.cpp#L2952) includes armor; [constructor assembly](flows.md#selling-an-item) can retain price 1. No caller of [`uvsActIntSellMechos`](../../../src/uvs/univang.cpp#L12209) was found; its formula is not evidence of a live recalculation. |
| [Close the UI](../../../src/actint/actint.cpp#L4274) | A held paid item can be sold, an unpaid one returned. [Sale](flows.md#selling-an-item) can abandon a task or change a faction's attitude. Exit statistics depend on what remains. |
| Change artifact ownership | [Live pickup and removal](../../../src/units/mechos.cpp#L8494) adjust [bonuses per event](../../../src/uvs/univang.cpp#L11196). [Town exit](../../../src/uvs/univang.cpp#L8670) instead compares presence before and after for LEEPURINGA, MECHANIC_MESSIAH, PROTRACTOR and BOORAWCHICK. A second copy need not have the same effect in both paths. |
| [Discard live objects](../../../src/units/items.cpp#L629) | [`uvsKronDeleteItem`](../../../src/uvs/univang.cpp#L12246) can recreate a part, artifact or treasure in a shop in a randomly chosen world among 0–2 other than the player's. BOORAWCHICK instead sets a waiting flag. Passenger losses and task cancellation use this same function. |
| [Remove a carried item](../../../src/units/mechos.cpp#L8516) | Losing PHLEGMA can change WEEZYK into its dead variant, update the icon and [deduct luck](../../../src/uvs/univang.cpp#L12770). The [live update path](../../../src/units/items.cpp#L2725) also counts protective cargo against [`SAFE_STUFF_MAX = 3`](../../../src/units/mechos.h#L641). |
| [Run dialogue commands](../../../src/uvs/diagen.cpp#L1950) | Besides luck, credits and requested town, commands can [block or end shopping](../../../src/uvs/diagen.cpp#L1973), [open map links](../../../src/uvs/diagen.cpp#L2021), [request RUBBOX events](../../../src/uvs/diagen.cpp#L2071), [open secrets or reset world 9 visits](../../../src/uvs/diagen.cpp#L2089). |
| [Process a dialogue event](../../../src/actint/actintml.cpp#L123) | `AML_EXPROPRIATION` [marks cargo unpaid and runs the sale path](../../../src/actint/ascr_fnc.cpp#L5786), removing it without income. `AML_CHANGE_TO_RAFFA` can replace the matrix and the player's mechos. |
| [Export treasure](../../../src/uvs/univang.cpp#L2817) | Luck and RNG can mark treasure as in the shop. [If it is missing on return](../../../src/uvs/univang.cpp#L2441), reconstruction can mark the bunch hostile and subtract 15 dominance. |
| [Finalize town results](../../../src/uvs/univang.cpp#L8739) | Clears [local counters](../../../src/uvs/univang.cpp#L10199), calls `start_race` and can reward a new mechos type. A type change also clears the armor handoff. |
| [Advance the UVS clock](../../../src/uvs/univang.cpp#L1075) | Rolling over an odd hour subtracts one dominance down to −100. At a day divisible by four, [sleeping tasks become available again](../../../src/uvs/univang.cpp#L12414), subject to offer conditions. |
| [Offer ELEECH](../../../src/actint/ascr_fnc.cpp#L4269) | The UI can [run UVS synchronously](../../../src/uvs/univang.cpp#L9907). The bunch can [replace](../../../src/uvs/univang.cpp#L3908) or [clear](../../../src/uvs/univang.cpp#L4174) `GCharItem` during a visit. |
| [Advance a bunch cycle](../../../src/uvs/univang.cpp#L4536) | [Goods aging](../../../src/uvs/univang.cpp#L11301) can update task outcomes, UI icons and live items while the player is in town or driving. |
| [Show the location](../../../src/iscreen/iscr_fnc.cpp#L1841) | Autosave can run after load. [Loading itself](saves.md) can rewrite the source slot and reconcile items. |
| [Transition worlds](flows.md#crossing-worlds) | The switch touches random state, network identity, visuals and live systems; visit counters and first-visit rewards depend on update order. |
