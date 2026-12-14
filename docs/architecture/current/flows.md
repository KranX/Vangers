# Following the player across subsystem boundaries

Verified at: `84eb5dd779ff4d9d49c330f4ef40b65f30cc2c2a` · [Open with matching source lines](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/flows.md)

These are source traces of the ordinary single-player paths. “Town” means
an escave or a spot; a spot need not have a shop. Actint is both the in-world
HUD and the editable inventory in town. See [ownership](state.md) before
following a pointer across any arrow. The [save and load trace](saves.md)
follows the same representations onto disk.

```mermaid
sequenceDiagram
    participant L as Live world
    participant U as UVS
    participant R as Runtime
    participant A as Actint and iscreen
    L->>U: Go2Universe, then ESCAVE_ARRIVAL
    U->>R: SHOPPING timer expires, request EscaveRTO
    R->>U: uvsPrepareQuant
    U->>L: Close live systems
    U->>A: Export rows, apply arrival rules
    R->>A: Initialize location and dialogue
    loop Town
        A->>A: Move rows and settle credits
        A->>U: iQuantSecond can tick UVS
    end
    R->>A: Finalize location and cursor
    R->>U: uvsCloseQuant on normal exit
    U->>L: Reopen world systems
    U->>U: get_shop reconstructs inventory
    U->>L: Restore player and eligible units
```

## Entering and leaving an escave

1. [`TouchSensor`](../../../src/units/mechos.cpp#L5650) records the contact.
   [`SensorQuant`](../../../src/units/mechos.cpp#L5870) reacts to a changed,
   unlocked sensor, locks the transition and sets a timer. On expiry,
   [`EXTERNAL_MODE_ESCAVE_IN`](../../../src/units/mechos.cpp#L6294) resolves the entrance's UVS owner,
   sets `Pescave`, clears `Pspot` and calls [`Go2Universe`](../../../src/units/mechos.cpp#L8140).
   For a normal active player it drops the cursor, rebuilds `Pitem` from
   devices, their actint data and matrix coordinates, and clears links.
   It then sends `ESCAVE_ARRIVAL`, marks the unit for disconnection and
   carries armor/energy over. `SPOT_IN` uses the other town pointer.
2. [`uvsVanger::Event`](../../../src/uvs/univang.cpp#L6409) calls
   [`homeArrival`](../../../src/uvs/univang.cpp#L7581) or
   [`spotArrival`](../../../src/uvs/univang.cpp#L7770). Arrival checks tasks;
   the player's first visit adds two dominance points (cap 100) and the
   town visit counter advances. NPCs sleep; the player enters `SHOPPING`.
   When `locTimer` expires, [`Quant`](../../../src/uvs/univang.cpp#L6393)
   sets `IN_SHOP` and requests `RTO_ESCAVE_ID`. This is **not** a direct
   call from a sensor into the shop.
3. [`EscaveRTO::Init`](../../../src/road.cpp#L1170) calls
   [`uvsPrepareQuant`](../../../src/uvs/univang.cpp#L10436).
   Unless `ChangeWorldSkipQuant` is set it closes live dispatchers first.
   [`prepare_shop(1)`](../../../src/uvs/univang.cpp#L8234) selects the town,
   [previews deliveries](../../../src/uvs/univang.cpp#L8230), checks the
   dialogue session and conditionally calls [`checkDolly`](../../../src/uvs/univang.cpp#L7323).
   It locks the shop, adds offers, exports stock, handles
   treasure and exports the player's rows. **Arrival can consume items and
   pay money before the screen opens** (see below).
4. UVS resets moving terrain, releases the map, temporarily sets
   `CurrentWorld = -1`, may tick until a game ends, updates rating, then
   restores the world index. [Location preparation](../../../src/actint/ascr_fnc.cpp#L2034)
   enters [`i_init`](../../../src/actint/actint.cpp#L4176), which separately
   saves `prevWorld`, sets the sentinel again and starts Diagen. While in
   town `Gamer->Pworld` still identifies the world.
5. On the normal exit [`EscaveOutRTO::Finit`](../../../src/road.cpp#L891)
   runs [location cleanup](../../../src/actint/ascr_fnc.cpp#L2086).
   [`i_finit`](../../../src/actint/actint.cpp#L4274) cancels a pending
   second matrix, restores the world, ends dialogue and routes a held item
   through `aciSell_Item`. Abort skips `uvsCloseQuant`.
6. [`uvsCloseQuant`](../../../src/uvs/univang.cpp#L10471) reopens world
   systems and updates cycle/palette state **before**
   [`get_shop(1)`](../../../src/uvs/univang.cpp#L8403) rebuilds stock,
   unlocks the shop, reconstructs player items and updates statistics.
   [`uvsRestoreVanger`](../../../src/uvs/univang.cpp#L914) normally spawns
   the player. A [dialogue-requested town](../../../src/uvs/univang.cpp#L8772)
   instead changes `Pescave`/`Pspot` and sets `SHOPPING` with a one-step
   timer. It does **not** switch `Pworld` or load a map. `uvsCloseQuant`
   clears `uvsTownName` and skips that spawn.
   [`Go2World`](../../../src/units/mechos.cpp#L8311) recreates devices and
   rebinds the matrix. In the [ordinary active path](../../../src/units/mechos.cpp#L8411),
   failure both to rebind by coordinates and to place an item can remove it.

[First entry and reload](overview.md#session-boundaries) bypass this
arrival path. [`get_shop`](../../../src/uvs/univang.cpp#L8403) itself ignores
`how`; it is the **caller** that decides whether to spawn after a town
transfer. [`TRANSITION2*`](../../../src/uvs/diagen.cpp#L2056) can request one.

### Dialogue has two passes

1. **Before export**, UVS [previews the session](../../../src/uvs/diagen.cpp#L2770).
   [Command dispatch](../../../src/uvs/diagen.cpp#L1923) suppresses normal
   actions and records `ABORT` in `dgAbortStatus`. Even `CONTINUE` is
   suppressed, so it cannot trigger [`explodeState`](../../../src/uvs/diagen.cpp#L2445)
   here. [Rollback](../../../src/uvs/diagen.h#L400) covers only the cell grid.
   Advancing phrases can [expose questions across rooms](../../../src/uvs/diagen.cpp#L2798)
   and [answer variants](../../../src/uvs/diagen.cpp#L2831) can [queue
   `EV_SHOW_QUESTS`](../../../src/actint/actintml.cpp#L125) for [actint](../../../src/actint/actint.cpp#L5361).
2. **In the UI**, [starting the actual session](../../../src/uvs/diagen.cpp#L2740)
   resets the abort flag; a load suppresses the usual visit increments.
   [Requesting text](../../../src/actint/ascr_fnc.cpp#L3970) can [run cell
   commands](../../../src/uvs/diagen.cpp#L2445). Even [ending a session](../../../src/uvs/diagen.cpp#L2368)
   in a non-repeatable, nonempty, live room can run start and post commands
   for eligible waiting cells. Skipping text is not equivalent to skipping
   gameplay.

**`ABORT` is selective.** It skips [`checkDolly`](../../../src/uvs/univang.cpp#L8264),
[passenger payouts](#delivering-a-passenger) and [positive cirt delivery](../../../src/uvs/univang.cpp#L7077),
but not [bad cirt events](../../../src/uvs/univang.cpp#L7129) or item delivery
checks. In worlds with escaves it [zeros the game result](../../../src/uvs/univang.cpp#L3180)
so UVS [does not wait for the game](../../../src/uvs/univang.cpp#L10449).
This is distinct from [leaving the game](overview.md#session-boundaries).
Even normal exit can wait for an [AML scene shutdown](../../../src/iscreen/iscr_fnc.cpp#L1028)
before the UI releases the inventory.

## Buying an item

The existing scripts already participate. A [town event](../../../data/iscreen/scripts/escave/escave03.inc#L353)
sends [numeric code 20](../../../data/actint/aci_ev.inc#L35). [iscreen](../../../src/iscreen/iscreen.cpp#L3175)
adds `ACI_MAX_EVENT` and [queues the actint event](../../../src/actint/actint.cpp#L5173);
[`EventQuant`](../../../src/actint/actint.cpp#L5224) consumes it. In the
[town loop](../../../src/iscreen/iscr_fnc.cpp#L950) actint runs before
iscreen dispatch, so this is not one synchronous call. A script can also
[check credits for a mechos](../../../data/iscreen/scripts/escave/bt15.inc#L22)
and [stop an event](../../../src/iscreen/iscreen.cpp#L3197); this is distinct
from the placement check for ordinary cargo.

| Point | What actually changes |
| --- | --- |
| Select | [`EV_BUY_ITEM`](../../../src/actint/actint.cpp#L5345) → [`aciBuyItem`](../../../src/actint/ascr_fnc.cpp#L3149). With no drag and a selected ordinary item, clone the UI item, set `curItem` and move the **same** `uvsActInt` node from `GItem` to `GGamer`. Set `INV_ITEM_NO_PAY` and `INV_ITEM_NEW`, coordinates −1, refresh the offer. **No debit.** |
| Place | [Left](../../../src/actint/actint.cpp#L6214) and [right](../../../src/actint/actint.cpp#L6335) mouse paths check fit. For an unpaid town item [`aciCheckItemCredits`](../../../src/actint/ascr_fnc.cpp#L4031) checks the cursor row. Insufficient funds leave it unpaid. [`aciPay4Item`](../../../src/actint/ascr_fnc.cpp#L4591) subtracts `price` and clears the flag **before** [`put_item_xy`](../../../src/actint/actint.cpp#L6121) rechecks fit and writes matrix coordinates to the row. |
| Swap | [`change_items`](../../../src/actint/actint.cpp#L6514) removes the occupant, restores it on fit/credit failure, otherwise pays if necessary and swaps which item is held. A paid item can move again without another debit. |
| Return or leave | Returning an unpaid item goes through sale code **without income**. Location teardown also settles the cursor. The durable UVS player list is reconstructed only on exit. Mechos preview/confirmation uses a [second matrix](../../../src/actint/actint.cpp#L5295), not this item path. |

**Other ways into `GGamer`.** [`aciGetEleech`](../../../src/actint/ascr_fnc.cpp#L4284)
and [`aciStealItem`](../../../src/actint/ascr_fnc.cpp#L6236) transfer a row
from `GCharItem` or `GTreasureItem` to the cursor without marking it unpaid.
Both first sell or return an existing held item. Actint can even create a
row itself: [`aciGetRubox`](../../../src/actint/ascr_fnc.cpp#L5738) puts a
new RUBOX on the cursor; [`aciAddRubox`](../../../src/actint/ascr_fnc.cpp#L5766)
leaves it in the matrix.

**Why a mechos trade differs:** [`aciCheckCredits`](../../../src/actint/ascr_fnc.cpp#L3991)
rejects an incomplete matrix and compares the quote with cash plus the
[old mechos sell price](../../../src/actint/ascr_fnc.cpp#L4077), not the
value of its cargo. [`EV_DEACTIVATE_MATRIX`](../../../src/actint/actint.cpp#L5304)
calls `aciBuyItem` before `aciSwapMatrices`. [Confirmation](../../../src/actint/ascr_fnc.cpp#L3184)
debits the replacement and resets armor/energy handoff values.
The [iscreen transition](../../../src/iscreen/iscr_fnc.cpp#L1576) calls
[`swap_matrices`](../../../src/actint/actint.cpp#L8312), which sells
[remaining cargo and the old mechos](../../../src/actint/ascr_fnc.cpp#L2272)
and reverses the old mechos credit for a replacement priced at most 1.
[Cancellation](../../../src/actint/actint.cpp#L8333) restores the backup
and row coordinates instead.

## Selling an item

1. [`EV_SELL_MOVE_ITEM`](../../../src/actint/actint.cpp#L5394), or a buy
   action while dragging, calls [`aciSellMoveItem`](../../../src/actint/ascr_fnc.cpp#L3248).
   **Assembly precedes the paid/unpaid check.** The cursor clone retains
   [`partData`](../../../src/actint/actint.cpp#L1939) from the [item script](../../../data/actint/actint.inc#L2620).
   In an enabled world, a [matching matrix](../../../src/actint/ascr_fnc.cpp#L3265)
   sends even an unpaid part into [assembly](../../../src/actint/ascr_fnc.cpp#L3320),
   not ordinary return. This consumes the row without a debit or resale and
   changes the offer's type, **not its price**. A [price of 1](../../../src/uvs/univang.cpp#L2529)
   for an unfinished constructor can still apply when bought immediately
   after completion, including the trade-in reversal above. The shop
   [decodes the stage](../../../src/uvs/univang.cpp#L1940) on return to UVS.
2. [`aciSell_Item`](../../../src/actint/ascr_fnc.cpp#L2242) transfers
   `GGamer → GItem`. For a paid row it calls
   [`uvsActIntSell`](../../../src/uvs/univang.cpp#L12167) **before** adding
   `sell_price` to the shared balance. It updates the offer link when
   permitted and frees the UI item, not necessarily the UVS row. Unpaid
   returns skip both the rule callback and the credit.
3. Display and stock are different. An excluded paid item can be removed by
   [`aciRemoveUvsItem`](../../../src/actint/ascr_fnc.cpp#L7282), with named
   exceptions, in the [explicit sale path](../../../src/actint/ascr_fnc.cpp#L3301).
   [Closing with a held item](../../../src/actint/actint.cpp#L4308) calls
   `aciSell_Item` without that extra removal.
4. [Shop reconstruction](../../../src/uvs/univang.cpp#L1955) restores **no
   `GOODS` rows** to stock, though passenger rows clear the local
   `PassagerWait`. Other items use new defaults, copying `param1/param2`
   only for CONLARVER or a disabled world. [Local treasure and BOORAWCHICK](../../../src/uvs/univang.cpp#L8420)
   can be removed again and their status reset.
   [Player reconstruction](../../../src/uvs/univang.cpp#L2338)
   calls `uvsDomChangeFromItem` and restores parameters and positions.
5. [`get_shop`](../../../src/uvs/univang.cpp#L8471) compares earlier
   [arrival counts](../../../src/uvs/univang.cpp#L8144) with remaining inventory.
   Positive differences for local trade goods can advance totals and bonuses;
   Mechosoma has town-specific player-body updates. This is **net inventory
   change**, not a sale log: buying back or automatic consumption can change
   the result.

**Shopless spot edge case.** The [trade list pointer](../../../src/uvs/univang.cpp#L8406)
is assigned only for an escave or [a spot with a shop](../../../src/uvs/univang.cpp#L8439).
A [positive difference](../../../src/uvs/univang.cpp#L8480) without either
would read an uninitialized pointer. Whether that combination occurs with
the installed town data was not established.

## Delivering a passenger

* **Offer.** The [escave](../../../src/uvs/univang.cpp#L5782) and
  [spot](../../../src/uvs/univang.cpp#L5916) generators choose routes in code,
  not from goods trade lists. For example, the [world 1 spot branch](../../../src/uvs/univang.cpp#L5965-L5975)
  assumes a second spot: from slot 0 it can send the passenger to slot 1.
  Offers require single-player `may_tabu > 1` (two local delivery totals),
  `TabuTaskGood > 0` and no `PassagerWait`, then set that flag. The origin
  world goes in the upper half of `param1`. `param2` packs the **town's
  starting task index** for origin (low) and destination (high). These are
  neither world IDs nor pointers. For example, in the [checked-in data](constraints.md#identity-and-capacity)
  a Podish → Incubator passenger packs 0 and 20, not two world numbers.
  Acquisition follows the item path. `PassagerWait` is a [saved cooldown](../../../src/uvs/univang.cpp#L1857);
  [resource updates](../../../src/uvs/univang.cpp#L3732) can clear it even
  without a delivery.
* **Count.** Before the session check, [`prepare_diagen_statistic`](../../../src/uvs/univang.cpp#L8118)
  calls [`uvsPassagerFromStatistic`](../../../src/uvs/univang.cpp#L12591).
  It resets counts, increments `PassagerFrom` at origins and increments
  `passagerOk` by comparing the resolved destination **name** with the town.
  This is a dialogue statistic, not proof of payment.
* **Settle.** During [player row creation](../../../src/uvs/univang.cpp#L3049)
  in a world with escaves, an unblocked session (`!dgAbortStatus`) and
  matching destination **index** trigger automatic delivery. UVS asks actint
  to [remove one item by ID and coordinates](../../../src/actint/ascr_fnc.cpp#L3420),
  credits ELEEPOD 6,000 / BEEBOORAT 2,000 / ZEEX 5,000, deletes the pending
  row and clears it. The matrix removal result is not checked. The original
  list is freed at the end of export. Wrong destination or aborted dialogue
  does not trigger this payout. On abort the passenger instead reaches
  [ordinary goods pricing](../../../src/uvs/univang.cpp#L3089), even if
  `passagerOk` has already increased.
* **Sale versus loss.** [Selling away from both endpoints](../../../src/uvs/univang.cpp#L12187)
  can randomly mark the origin bunch hostile. [Live loss](../../../src/uvs/univang.cpp#L12286)
  increments the origin town's `PassagerStatistic[CurrentWorld]`, a
  [saved counter](../../../src/uvs/univang.cpp#L1853) used by
  [dialogue](../../../src/uvs/univang.cpp#L12556). Neither is delivery.

## Completing a task

Example: [Podish, deliver 30 PHLEGMA](../../../data/tabutask.prm#L19).
This is zero-based task 11 in the checked-in file: 2,000 cash, 7 luck and a cycle value of 2.

1. [The parser](../../../src/uvs/univang.cpp#L11363) assigns each town a
   contiguous range of task indices. [Stock generation](../../../src/uvs/univang.cpp#L5795)
   skips [disabled towns](../../../src/uvs/univang.cpp#L5706) and shares
   the single-player `may_tabu > 1` gate with passengers. It searches
   eligible inactive entries and creates a `TABUTASK` item.
   [`is_able`](../../../src/uvs/univang.cpp#L11453) checks a world visit and
   [cycle availability](../../../src/uvs/univang.cpp#L12740), not whether
   the player owns enough goods. This priority-2 task in world 0 requires
   a 0–1 map link, not current travel permission. **Every** `DELIVER_OR`
   offer is blocked when mechos 20 reaches stage 3, not just the [existing
   parts task](../../../data/tabutask.prm#L156).
   An unresolved token [activates on exit](../../../src/uvs/univang.cpp#L2404),
   not on selection. [Already active tasks](../../../src/uvs/univang.cpp#L2297)
   keep their progress.
2. On arrival, [after building the player rows](../../../src/uvs/univang.cpp#L3174),
   UVS checks tasks in worlds with escaves, even if `dgAbortStatus` is set.
   [`ITEM` targets](../../../src/uvs/univang.cpp#L11966) must be in this town's
   range. [`ESCAVE` and `SPOT` targets](../../../src/uvs/univang.cpp#L12017)
   may be issued anywhere: the **destination** must match. Examples are
   [Podish → Incubator, 12 NYMBOS](../../../data/tabutask.prm#L18) and
   arrivals without damage or grib.
   For deliveries, [`ItemCount`](../../../src/uvs/univang.cpp#L9875) adds
   the carried quantity to `real_count`. [Removal](../../../src/uvs/univang.cpp#L12692)
   takes at most the outstanding number of **instances** from the UVS list
   and separately from full-type rows and the matrix. For PIPETKA and KERNOBOO
   the count instead sums `param2`, so these units can differ.
   `DELIVER` accumulates: 12 then 20 PHLEGMA meet 30 and only 18 are
   needed on the second visit. `DELIVER_OR` accepts any completed requirement.
   Success [zeros the first counter](../../../src/uvs/univang.cpp#L12010);
   `DELIVER_ONE` clears all counters after the check, even on failure.
3. [`uvsChangeTabuTask`](../../../src/uvs/univang.cpp#L12089) signals the
   result, changes matching tokens (high bits of `param2`), adjusts luck
   for matching player rows, updates icons and refreshes the sell quote.
   It also notifies [live items](../../../src/units/items.cpp#L5044) if active
   and walks [world item lists](../../../src/uvs/univang.cpp#L3773). Those
   paths can [also change luck](../../../src/uvs/univang.cpp#L9823) **per
   matching token**; the table transition alone does not enforce one reward.
   [`uvsChangeTownTabuTask`](../../../src/uvs/univang.cpp#L12336) increments
   the issuing town's success count. The table state becomes `OK`; the
   token result is `GOOD`. Those are separate fields.
4. **Cash is separate.** [Quote refresh](../../../src/uvs/univang.cpp#L11275)
   assigns the specified cash in the issuing range. Selling the token pays
   the quote. Do not assume the quote elsewhere is always zero: during
   [fresh export](../../../src/uvs/univang.cpp#L3041) the later
   [minimum-price and disabled-world rules](../../../src/uvs/univang.cpp#L3153)
   can override it.
5. Other paths include [actor events](../../../src/uvs/univang.cpp#L11604),
   [live-world and race events](../../../src/uvs/univang.cpp#L11714),
   [cycle changes](../../../src/uvs/univang.cpp#L4536) that
   [age tokens in their origin world](../../../src/uvs/univang.cpp#L9812),
   and [`Erase`](../../../src/uvs/univang.cpp#L2116) on selling or
   [losing an unresolved token](../../../src/uvs/univang.cpp#L12286).
   For an active delivery [expiry](../../../src/uvs/univang.cpp#L2189)
   is **age > cycle**, not equality. It marks the token `BAD`, deducts
   luck and puts the task to sleep. [The clock](../../../src/uvs/univang.cpp#L1098)
   can later return sleeping entries to the offer pool.

## Crossing worlds

**Permission comes partly from the UI.** [`PassageEngine::Link`](../../../src/units/sensor.cpp#L1507)
binds a sensor to a UVS passage by name. [Diagen commands](../../../src/uvs/diagen.cpp#L2021)
can open [actint map links](../../../src/actint/ascr_fnc.cpp#L2668).
Opening a link stores one direction and clears the reverse for distinct
worlds. A [recharge sensor](../../../src/units/mechos.cpp#L5810) can directly
[enable linked neighbors](../../../src/actint/ascr_fnc.cpp#L2614).
Actint recalculates accessibility [before draining events](../../../src/actint/actint.cpp#L5221)
and even on [map redraw](../../../src/actint/actint.cpp#L6728).
[`aciWorldMap::quant`](../../../src/actint/actint.cpp#L6719) reacts to a changed
[live jump count](../../../src/units/mechos.cpp#L3284) or an invalidated
previous count. [Opening a link](../../../src/actint/ascr_fnc.cpp#L2688)
and [town exit](../../../src/actint/actint.cpp#L4354) both set it to −1.
[`SensorQuant`](../../../src/units/mechos.cpp#L5975)
uses the [default check](../../../src/actint/item_api.h#L280): a link in
either direction **and** an [accessible endpoint](../../../src/actint/ascr_fnc.cpp#L2691).
Without a usable link the player is pushed back. With access and the passage
delay clear it decrements `PassageCount` and locks the interface.

1. At the end of [`EXTERNAL_MODE_PASS_IN`](../../../src/units/mechos.cpp#L6357)
   the active unit sets `Ppassage`. [The last reverse match](../../../src/units/mechos.cpp#L6394)
   by world supplies `NewWorldX/Y` for [the camera](../../../src/units/hobj.cpp#L2736).
   The unit exports devices, preserves armor/energy, sends
   `PASSAGE_ARRIVAL` and disconnects. [`Event`](../../../src/uvs/univang.cpp#L6450)
   sets `PASSAGE_GAP`; the player timer is one UVS step, unlike NPCs.
2. [`Quant`](../../../src/uvs/univang.cpp#L6389) calls
   [`makeJump`](../../../src/uvs/univang.cpp#L6874). The player branch takes
   `Poutput`, takes [the first reverse match](../../../src/uvs/univang.cpp#L1339)
   to the old world, switches `Pworld`, increments visits and selects cycle,
   disabled state and town label. NPCs have separate lock and world checks.
3. [`ChangeWorld`](../../../src/units/hobj.cpp#L2700) closes live systems
   and palettes, switches `CurrentWorld`, camera, station counters and network
   environment, releases/reloads the map, sound and moving terrain, and
   reopens tables and systems. In multiplayer this also crosses
   [leave/set-world boundaries](../../../src/units/hobj.cpp#L3972).
4. [`addVanger`](../../../src/units/mechos.cpp#L7133-L7141) spawns at the
   **sensor** of that first reverse passage. Two return passages can put
   the camera and player at different exits. No return passage leaves a
   null origin that spawn dereferences. [`uvsWorldReload`](../../../src/uvs/univang.cpp#L967)
   restores eligible NPCs. The [dominance check](../../../src/uvs/univang.cpp#L6919)
   follows the visit increment, so a normal 0 → 1 transition fails it.
5. **Not all transitions use a passage.** [`GO_NEW_WORLD`](../../../src/uvs/univang.cpp#L6306)
   uses explicit coordinates. [`GO_NEW_ESCAVE`](../../../src/uvs/univang.cpp#L6354)
   calls [`ChangeWorld(world, 0)`](../../../src/uvs/univang.cpp#L6368),
   delaying live reopening via `ChangeWorldSkipQuant` and going into shopping.
   Both also increment visits before checking for zero.

**Death is not always a transition to another town.** Without SPUMMY the
[single-player destruction path](../../../src/units/mechos.cpp#L1339)
requests `RTO_LOADING3_ID` with `GAME_OVER_EXPLOSION`. [Teardown](../../../src/road.cpp#L1265)
frees the bridge lists and selects the end screen and menu, not `get_shop`.

**Recovery reverses the order.** For [network death](../../../src/units/mechos.cpp#L1285)
or [single-player SPUMMY rescue](../../../src/units/mechos.cpp#L1322),
[`EXTERNAL_MODE_EARTH_PREPARE`](../../../src/units/mechos.cpp#L6331)
sends `GO_NEW_ESCAVE` or a local arrival event **before** `Go2Universe`.
[When `ChangeWorldConstraction != -1`](../../../src/units/mechos.cpp#L8225),
`SpummyRunner` causes devices to be removed instead of exported. The
[`what = 0` path](../../../src/uvs/univang.cpp#L11019) replaces the mechos
with a raffa, not the player pointer. Compare the [Boot Sector handoff](state.md#one-player-three-representations).
