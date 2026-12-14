# Save slots: format and reconstruction

Verified at: `84eb5dd779ff4d9d49c330f4ef40b65f30cc2c2a` · [Open with matching source lines](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/saves.md)

## When the game saves and loads

The normal single-player save points are [town sessions](flows.md#entering-and-leaving-an-escave)
(`FirstEscaveRTO` / `EscaveRTO`), not mid-drive in `GameQuantRTO`.
**Use copies for compatibility tests:** loading can rewrite both the selected
file and the autosave. The slot contains a universe plus a trade in progress,
not a dump of the running simulation.

[`savegame/`](../../../src/actint/ascr_fnc.cpp#L5545-L5550) is relative to
[the working directory](../../../lib/xtool/xstream/xsenlv.cpp#L5) chosen by
the launcher (e.g. [Flatpak](../../../packaging/flatpak/vangers-wrapper#L16)).

- **Manual: `save00.dat`–`save07.dat`** ([eight slots](../../../src/actint/acsconst.h#L3)).
  The [town button](../../../data/iscreen/scripts/escave/bt00.inc#L22) sends
  `iEXT_SAVE_GAME`. [Opening the save screen](../../../src/iscreen/iscr_fnc.cpp#L2517-L2524)
  requires `actIntLog`, no pause, no network session and no drag.
  `iPause` switches the loop to [`acsQuant`](../../../src/iscreen/iscr_fnc.cpp#L982).
  [Confirmation](../../../data/actint/save_scr.inc#L145) goes through
  [`FlushEvents`](../../../src/actint/aci_scr.cpp#L1002) to
  [`ACS_SAVE_GAME`](../../../src/actint/ascr_fnc.cpp#L5427-L5429).
- **Automatic: [`save08.dat`](../../../src/actint/ascr_fnc.cpp#L5536-L5550).**
  [`aciShowLocation`](../../../src/iscreen/iscr_fnc.cpp#L1831-L1841) calls
  [`aciAutoSave`](../../../src/actint/ascr_fnc.cpp#L6449-L6455) unless
  `NetworkON` or `WorldID == XPLO_ID`. This includes showing a loaded town.
- **Load:** the menu [selects `iSlotNumber`](../../../src/iscreen/iscr_fnc.cpp#L2488-L2490)
  and [sets `aciLoadLog`](../../../src/iscreen/iscr_fnc.cpp#L972-L973).
  [First-town startup](overview.md#session-boundaries) calls `aciLoadData` →
  [`acsLoadData`](../../../src/actint/ascr_fnc.cpp#L5614). Live actors return
  only after normal town exit.

## File header and compression

`_ACI_PACK_SAVES_` is unconditionally enabled in
[`actint.h`](../../../src/actint/actint.h#L2). Each `.dat` file has an
**uncompressed outer header** followed by an optionally **zlib-compressed payload**:

```text
[int32 packed_header] [char name[len]] [char time[time_len]] [payload ...]
  packed_header (native endian):
    bits  0..7  : len       (save slot display name length; no NUL stored)
    bits  8..15 : unused    (0)
    bits 16..23 : time_len  ("<nameID2>, <day>:<hh>:<mm>:<ss>" length; no NUL)
    bits 24..31 : flags     (bit 0 = ACI_SAVE_COMPRESSED = 1, a_consts.h:471)
```

- **Header-only scanning**:
  [`iPrepareSaveNames`](../../../src/iscreen/iscr_fnc.cpp#L2660-L2731) and
  [`acsPrepareSlotName`](../../../src/actint/ascr_fnc.cpp#L5454-L5480) read slot metadata
  directly without decompressing payloads.
- **Compressed payload envelope** (`flags & ACI_SAVE_COMPRESSED`,
  [`acsCompressData`](../../../src/actint/ascr_fnc.cpp#L6963-L7026) /
  [`acsDecompressData`](../../../src/actint/ascr_fnc.cpp#L7028-L7095)):
  - `int16 method`: `8` (DEFLATE); `0` takes a raw `memcpy` branch in `acsDecompressData`.
  - `uint32 src_sz`: uncompressed payload byte count (written/read via unaligned `*(unsigned int*)(buf + 2)`).
  - `byte[] zlib_data`: zlib `compress()` output starting at `buf + 6`.
- **In-place updates**: save writes the raw file, closes it and replaces it
  with compressed data. Load unpacks a compressed slot **on disk**, reads
  the five blocks and recompresses the file.

## XStream layout

All five payload blocks serialize sequentially onto one `XStream` ([`xstream.h`](../../../lib/xtool/xstream.h#L23-L152)):

- **Primitive layout**: `operator<` / `operator>` write/read raw host-endian bytes of
  `sizeof(T)` ([`xsinput.cpp`](../../../lib/xtool/xstream/xsinput.cpp#L3-L61),
  [`xsoutput.cpp`](../../../lib/xtool/xstream/xsoutput.cpp#L3-L61)). There is no endian
  conversion, chunk length framing, or global checksum.
- **Width assumptions**: The Linux Debug objects for the five serializers use `XStream` scalar
  overloads for `int`, `short`, `char` and `unsigned char` plus explicit byte buffers. The
  sizes here describe a little-endian host with 32-bit `int` and 16-bit `short`; the stream
  does not normalize them.
- **Three string encodings**:
  - Outer header: byte lengths in `packed_header`, raw bytes without NUL.
  - UVS ([`put_string`](../../../src/uvs/univang.cpp#L9716) /
    [`get_string`](../../../src/uvs/univang.cpp#L9703)): 1-byte `char` length `n` (signed on
    x86/x64, max 127), `0` encodes `NULL`, raw `n` bytes without NUL.
  - Diagen ([`dgRoom::save`](../../../src/uvs/diagen.cpp#L2513-L2528),
    [`DiagenDispatcher::save`](../../../src/uvs/diagen.cpp#L2960-L2961)): `uchar` (cell names)
    or `short` (room/query names) length `L`, then a `short lindex` for queries only, then
    `L + 1` bytes **including** NUL; read into fixed `char buf[256]` without bounds checks.
- **I/O error semantics**: [`XStream::open`](../../../lib/xtool/xstream/xsenlv.cpp#L18-L53)
  aborts via `ErrH.Abort` when `ErrHUsed == 1` (default for save/load), or returns `0` when
  `ErrHUsed == 0` (slot listing).
  [`XStream::read`](../../../lib/xtool/xstream/xsrdwr.cpp#L27-L56) returns `gcount()`, but the
  scalar operators ignore the return value. A short read may overwrite **part** of a field.
  [`write`](../../../lib/xtool/xstream/xsrdwr.cpp#L78) reports the requested length without
  checking the stream result.

## The five payload blocks

Before Block 1, [`acsSaveData`](../../../src/actint/ascr_fnc.cpp#L5561-L5605) clears
coordinates (`-1, -1`) if a dragged item has a UVS row and temporarily restores
`CurrentWorld = prevWorld` (resetting to `-1` after Block 5), because
[`actIntDispatcher::i_init`](../../../src/actint/actint.cpp#L4176-L4177) sets
`CurrentWorld = -1` inside a shop.

| # | Block & Owner | Entry Points | Version / Sentinel |
|---|---|---|---|
| 1 | **UVS Universe** (`src/uvs`) | [`uniVangSave`](../../../src/uvs/univang.cpp#L8934) / [`uniVangLoad`](../../../src/uvs/univang.cpp#L9067) | `uvsVersion = 14` (legacy branches, no upper-version rejection at entry) |
| 2 | **Shop / ActInt Bridge** (`src/actint` + `src/uvs`) | [`aciSaveUVSList`](../../../src/actint/ascr_fnc.cpp#L5920) / [`aciLoadUVSList`](../../../src/actint/ascr_fnc.cpp#L5949) ×6 | None (checks `uvsLoadVersion < 3` in [`uvsActInt::load`](../../../src/uvs/univang.cpp#L7495)) |
| 3 | **ActInt UI & Inventory** (`src/actint`) | [`actIntDispatcher::save_data`](../../../src/actint/actint.cpp#L8625) / [`load_data`](../../../src/actint/actint.cpp#L8658) | `aciSaveVersion = 1` (aborts if `< 0` or `> 1`) |
| 4 | **3D World State & Secrets** (`src/units`) | [`GeneralSystemSave`](../../../src/units/hobj.cpp#L3482) / [`GeneralSystemLoad`](../../../src/units/hobj.cpp#L3345) | Literal `6` (compat `0..6`); trailing ints `3791`, `11083` (`ver >= 4`) |
| 5 | **Dialogue Engine** (`src/uvs`) | [`DiagenDispatcher::save`](../../../src/uvs/diagen.cpp#L2942) / [`load`](../../../src/uvs/diagen.cpp#L2967) | `saveVersion = 3` (accepts only `2` or `3`) |

### Fields in stream order

Each versioned block starts with the version above. This is the current
layout; the [legacy branches](#compatibility-and-failure-modes) differ.

1. **Universe** (counted lists from `WorldTail` through `BunchTail`)
   - `uvsGamerWaitGame`, `WorldTail` (items, `uvsFlyFarmer` animals), `DollyTail`.
   - `EscaveTail` and `SpotTail`: stock, [modifiers and `ItemHere`](../../../src/uvs/univang.cpp#L9538),
     trade items and passenger statistics. Spots write a shop only if present.
   - `PassageTail`, `BunchTail` (stages, `uvsCultGame` state/scores, dolly index),
     then player and AI vangers (mechos, cargo, `orderT`). The [writer](../../../src/uvs/univang.cpp#L9026)
     emits `cVngNumber` but walks `ETail` to its end. The [reader](../../../src/uvs/univang.cpp#L9228)
     trusts that count. [New games](../../../src/uvs/univang.cpp#L676-L714) create
     vangers inside the shop mechos loop. Fewer spawn opportunities than
     requested actors would also break this invariant.
   - `TabuTaskTypeTail`: status, progress per objective, target index for
     nonzero-status vanger targets, [two zero integers per unused slot up to 100](../../../src/uvs/univang.cpp#L9049).
   - `CurrentWorld`, `lastMechos`, `ConTimer`, `GamerResult`,
     [`uvsMechosSave`](../../../src/uvs/univang.cpp#L10518), `uvsPoponkaID`.
2. **Shop**: six counted lists of `uvsActInt` rows (`pos_x, pos_y, type, price, sell_price, param1, param2`):
   `GItem`, `GMechos`, `GGamer`, `GGamerMechos`, `GCharItem`, `GTreasureItem`.
3. **Inventory and map**: `curMatrix` (type, count, then `ID, MatrixX, MatrixY, dropCount`
   per item; a single −1 if null), credits `cr` and, if `wMap` exists, all
   world flags followed by all `links[AS_MAX_WORLD]` rows (13 bytes/world).
   Matrix items and both map traversals run backwards. No world count is written here.
4. **World systems**: `ViewX`, `ViewY`, `GlobalFuryLevel`,
   [`SaveProtoCrypt`](../../../src/units/hobj.cpp#L282) (count per world, `z0` and `Enable` per crypt),
   `ChangeEnergy`, `ChangeArmor`, `ActD` endgame flags, `CHECK_BSIGN_INDEX`/`DATA`,
   active flags, interleaved Fostral/Glorx `TimeSecret*` entries, three
   prompt fields and the two signatures.
5. **Dialogue**: `eStatus`, `bStatus`, `zStatus`, `sStatus`, `singleRandAvailable`,
   `ClearStatus`, `wasRubeecated` and room count. Each [room](../../../src/uvs/diagen.cpp#L2499)
   has a name, `visitCounter`, `comingCounter`, a short count and cell names
   per status (`USED..EXPLODED`), then an integer count and visible queries
   (`qVtail`) with answer indices.

**Two unrelated reserves.** [`uvsGamerResult::Save`](../../../src/uvs/univang.cpp#L10237)
writes 77 named integers and 68 zero integers (580 bytes here). The latter
do not pad the earlier task records. [Loading results](../../../src/uvs/univang.cpp#L10321)
also changes values: the ELR, KER, PIP and ZYK scores map negatives to 200
and cap values above 1,000. The shop balance comes from block 3, not the
commented-out `beeb` field.

**Do not deserialize all cargo as one record type.** A [UVS item](../../../src/uvs/univang.cpp#L9603)
is six integers (`x, y, z, type, param1, param2`); an [exported row](../../../src/uvs/univang.cpp#L7485)
is seven (no Z, two prices, actint type); a matrix entry is four (actint ID,
X, Y, drop count). The loader needs the installed type mapping as well as
the coordinates. See [where content changes shift the stream](constraints.md#identity-and-capacity).

**Not stored**: live 3D actors (`VangerUnit`, bullets, particles, physics), runtime
`actintItemData` pointers, dolly trails (`tail_x`/`tail_y` reset to `-1`), dolly/fly-farmer
velocities (re-randomized via `setSpeed()`), bunch resource jitter (`randVRes()`), and terrain
deformations.

## What the loader reconstructs

### Which version of the town is loaded?

- **Routes come from the slot.** After `uniVangDelete`, [the loader](../../../src/uvs/univang.cpp#L9115-L9145)
  builds worlds, towns and passages from the stream. Both [escaves](../../../src/uvs/univang.cpp#L1721)
  and [spots](../../../src/uvs/univang.cpp#L1791) read `Ptrade` pairs (item type,
  destination name). [`link_good`](../../../src/uvs/univang.cpp#L9305-L9312)
  derives incoming goods from those pairs, not the installed town definitions.
- **Base prices come from the installation.** [`ReadPriceList`](../../../src/uvs/univang.cpp#L9357)
  reads `price.prm` into the restored shops. The slot holds the [modifiers](constraints.md#a-good-is-not-just-a-row-in-a-table).
- **Current offers come from the slot.** [Block 2](../../../src/actint/ascr_fnc.cpp#L5634-L5643)
  then restores [both quoted prices](../../../src/uvs/univang.cpp#L7495).
  Binding does not rebuild the offer. [Payment](../../../src/actint/ascr_fnc.cpp#L4591)
  uses the row, not the base price. Test a loaded shop and the next visit separately.

### What must match

- **UVS.** [`uniVangLoad`](../../../src/uvs/univang.cpp#L9086-L9167) re-reads
   `item.prm`, `car.prm`, `bunches.prm` and `tabutask.prm`. [`uvsBunch`](../../../src/uvs/univang.cpp#L3597-L3684)
   interleaves file and stream reads: cycles, games and harvest scores
   determine record size. Counts set array widths; [task order](constraints.md#identity-and-capacity)
   matters even when padding preserves alignment.
   - Worlds register by index. Names connect towns, passages and bunches;
     [world lookup arrays](../../../src/uvs/univang.cpp#L9184-L9218) are rebuilt.
     Escaves must precede spots: [`escTmax` determines whether a spot reads a shop](../../../src/uvs/univang.cpp#L1751).
   - [Dollies](../../../src/uvs/univang.cpp#L3665) resolve by `gIndex`, but
     [reading them](../../../src/uvs/univang.cpp#L4606) does not rebuild
     `DollyIndex`. [Initial generation](overview.md#session-boundaries)
     [increments it](../../../src/uvs/univang.cpp#L4588) before load.
     [Preview](../../../src/uvs/univang.cpp#L7198) and [settlement](../../../src/uvs/univang.cpp#L7070)
     scan foreign cirt below this bound. Loading in isolation with the
     [initial value 1](../../../src/uvs/univang.cpp#L263) would skip that scan.
   - [Task targets](../../../src/uvs/univang.cpp#L9267) also use `gIndex`.
     [Killers retarget the player](../../../src/uvs/univang.cpp#L9243).
     For a player order targeting a vanger, the reader borrows [the player's own
     index](../../../src/uvs/univang.cpp#L5087-L5088). [`UpdateAllTarget`](../../../src/uvs/univang.cpp#L4949-L4963)
     takes the first match in `ETail` (including the player), then resets that
     index to zero. This is not an independent ID per order.
- **Inventory.** `aInit` must supply matching templates and map order. If a
   matrix exists, [`acsLoadData`](../../../src/actint/ascr_fnc.cpp#L5646-L5723)
   inserts missing UI items and rebuilds `GGamer`. The first row per
   `(type, pos_x, pos_y)` wins, regardless of price or parameters. Extra
   matrix items can remain and fail [town binding](state.md#one-player-three-representations).
   [`aciInitShopItems`](../../../src/actint/ascr_fnc.cpp#L3029-L3124) also
   binds the matrix to `GGamerMechos` and offers to `GMechos`/`GItem`.
- **World systems.** [`LoadProtoCrypt`](../../../src/units/hobj.cpp#L295-L334)
   compares counts with [`.vlc` assets](../../../src/units/hobj.cpp#L226).
   From v3, a mismatch skips that world's records and retains defaults.
   `GeneralSystemLoad` sets `GeneralMapReload` and `GeneralLoadReleaseFlag`.
   On exit, [escave](../../../src/units/mechos.cpp#L7368) and [spot](../../../src/units/mechos.cpp#L7446)
   spawns use the entrance sensor. [Energy and armor](../../../src/units/mechos.cpp#L7012)
   are restored only if neither value is −1.
- **Dialogue.** `diagenPrepare` supplies [rooms and questions](overview.md#three-existing-data-paths).
   [Load](../../../src/uvs/diagen.cpp#L3009-L3023) propagates visible subjects
   from the slot across rooms (`qAtail` → `qVtail`). Visibility does not
   mean “asked”: [advancing a phrase](flows.md#dialogue-has-two-passes) can unlock a question.

## Compatibility and failure modes

- **In-place writes after compression errors**: `acsCompressData` and `acsDecompressData` only
  log `Z_MEM_ERROR` / `Z_BUF_ERROR` / `Z_DATA_ERROR` to `std::cout` and still overwrite the
  save file ([`ascr_fnc.cpp`](../../../src/actint/ascr_fnc.cpp#L7003-L7021),
  [`L7066-L7090`](../../../src/actint/ascr_fnc.cpp#L7066-L7090)). The uncompressed wrapper
  branch (`*(short*)src_buf == 0`) leaves `dest_sz = raw_sz + 12`, writing 12 trailing bytes.
- **Missing actor**: a nonzero-status `VANGER` task with an unmatched
  target index keeps its [null pointer](../../../src/uvs/univang.cpp#L11428)
  after the [lookup](../../../src/uvs/univang.cpp#L9267-L9281). The next
  [write](../../../src/uvs/univang.cpp#L9044) dereferences it. That write
  can be the autosave on showing the loaded town.
- **Missing UI definition**: [matrix and item lookups](../../../src/actint/actint.cpp#L3831)
  can return null. Both [matrix load](../../../src/actint/actint.cpp#L8675)
  and [row repair](../../../src/actint/ascr_fnc.cpp#L5683) clone unchecked
  templates. An interruption after decompression but before [recompression](../../../src/actint/ascr_fnc.cpp#L5729)
  leaves the selected slot unpacked.
- **`curMatrix == NULL` stream desync**: `actIntDispatcher::save_data` writes one `int(-1)`
  when `curMatrix == NULL` ([`actint.cpp`](../../../src/actint/actint.cpp#L8641-L8642)),
  whereas `load_data` unconditionally reads two ints (`*fh > n > itm_size`,
  [`L8672`](../../../src/actint/actint.cpp#L8672)), so credits would be read as the count and
  subsequent reads shifted by four bytes. [`i_init`](../../../src/actint/actint.cpp#L4133)
  creates a matrix when `GGamerMechos` exists;
  [`aciChange2Raffa`](../../../src/actint/ascr_fnc.cpp#L5802) clears it temporarily but
  replaces it before returning. The normal scripted save path was not shown to reach this
  case.
- **Unknown world-system version**: [`GeneralSystemLoad`](../../../src/units/hobj.cpp#L3345)
  has no default case outside 0–6. It bypasses the signature check.
- **Renamed dialogue data**: [`seekR`](../../../src/uvs/diagen.cpp#L2859-L2877)
  aborts on an unknown nonempty room name. Only an empty name returns
  null, leaving [the room body unread](../../../src/uvs/diagen.cpp#L3004-L3007).
  Missing [queries and cells](../../../src/uvs/diagen.cpp#L2572-L2583) instead
  lose their saved state after the record is consumed. Query lookup is
  [case-sensitive](../../../src/uvs/diagen.cpp#L2469); cell lookup is not.
- **Legacy branches**: v0 reads [64 item modifiers](../../../src/uvs/univang.cpp#L9470) and
  [64 usage counters](../../../src/uvs/univang.cpp#L10544); v<3 swaps device parameters in
  item rows. [Task loading](../../../src/uvs/univang.cpp#L9259) reads one progress value
  before v3 and also for a subset before v6. `ItemHere` is read after v9, `uvsPoponkaID` after
  v10 and `uvsGamerWaitGame` after v12. Branches in the reader are not interoperability tests.
- **Slot metadata**: `acsPrepareSlotName` and `iPrepareSaveNames` do not clamp `len`/`time_len` to target buffer sizes.

## What lives outside the slot

| Subsystem | Storage / Lifetime | Relationship to Savegames |
|---|---|---|
| **User Settings & Bindings** | `settings.toml` (`SettingsManager`, [`settings.h`](../../../src/settings/settings.h#L101-L105), [`settings_io.cpp`](../../../src/settings/settings_io.cpp#L547-L670)); one-way import from `options.dat` / `controls.dat` ([`legacy_settings_import.cpp`](../../../src/settings/legacy_settings_import.cpp#L18-L79)). | [`iSaveData/iLoadData`](../../../src/iscreen/iscr_fnc.cpp#L2172) handle settings, not slots: versioned TOML (`format_version`), atomic write, backup of broken data and read-only fallback if recovery fails or the schema is newer. |
| **Terrain Deformations** | Per-world `*.vmt` delta files (`KeepON`, `vrtMap::kmap`, [`vmap.cpp`](../../../src/terra/vmap.cpp#L164-L222), [`L800-L822`](../../../src/terra/vmap.cpp#L800-L822)). | Global per-world cache, **not** tied to save slots; shared across saves until removed by `KeepCleanUp()`. [Direct exit](overview.md#session-boundaries) can bypass the [map destructor](../../../src/terra/vmap.cpp#L297) and its [dirty-row flush](../../../src/terra/vmap.cpp#L386). |
| **Network / Multiplayer** | Connection prefs (`player_name`, `server`, `port`, proxy) live in `settings.toml`; match state (`NetworkON`, `my_server_data`, `players_list`) travels over the network. [`network-client.log`](../../../src/network.cpp#L425) is diagnostic output, not a snapshot. | Disjoint from saves: both `iEXT_SAVE_GAME` and `aciAutoSave` are disabled when `NetworkON` is set. |

## Verification boundary

The write/read pairs were traced in the source. The selected `XStream` scalar
overloads were checked in the Linux Debug objects with `objdump -drC`.
No historical slot fixture was loaded. Compare **meaning**, not just bytes,
on a round trip: town and player identity,
matrix-to-row matches, credits, task progress, world links and dialogue
history before and after exit. Randomized reconstruction, list rebuilding
and recompression can all change bytes.
