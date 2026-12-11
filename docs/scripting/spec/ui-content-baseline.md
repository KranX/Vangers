# UI content baseline

Status: pinned for iScreen/ACS; ActInt baseline still to be verified. The ACS
pause and save screens are converted.

This document records the exact legacy sources and parser used to convert the
old UI DSL into the new layout/TOML/Lua content. See
[`ui-content-conversion-plan.md`](ui-content-conversion-plan.md) for the
conversion plan.

## Baseline table

| Dialect | Source revision | Parser revision | Compiler | Verification |
| --- | --- | --- | --- | --- |
| iScreen | `9f37f69d^` (`47c0c555`) | `9f37f69d^` (`47c0c555`) | `vangers_ui_content_ir --emit-lua iscreen` | generated graph round-trip; `ui_harness` plus the UI suite pass without `.uib` |
| ACS | `9f37f69d^` (`47c0c555`) | `9f37f69d^` (`47c0c555`) | `vangers_ui_content_ir --emit-ir acs` | parsed object graph; `acs_low.scr`/`acs_low2.scr` byte-identical to `.uib` as a pipeline sanity check |
| ActInt | `source/master` / `9f37f69d^` (unchanged by porting) | `9f37f69d^` plus a dev-only quote-aware preprocess | `vangers_iscreen_compiler` + `--compile-actint` | old parser object graph; `.uib` is a porting artifact, not a parity target |

Verified file hashes:

| File | Size | Result |
| --- | ---: | --- |
| `resource/iscreen/oftr.uib` | 258 702 | removed; baseline for the generated iScreen TOML |
| `resource/iscreen/oftr2.uib` | 259 490 | removed; baseline for the generated iScreen TOML |
| `resource/actint/acs_low.uib` | 18 871 | removed; baseline for the source-first ACS screens |
| `resource/actint/acs_low2.uib` | 18 906 | removed; baseline for the source-first ACS screens |

These matches were pipeline sanity checks. The old scripts remain the source of
truth; the `.uib` files were generated porting artifacts and are now removed.
The two `acs_low*.uib` hashes above record the removed pause/save containers;
their parity is checked by `script_ui_acs_parity` against the layout TOML and
the source IR. The iScreen `.uib` hashes are kept only as the historical
compiler baseline; the game now reads `scripts/data/iscreen/oftr_{en,ru}.lua`.

## iScreen source closure and EN/RU delta

`scripts/data/iscreen/oftr_en.lua` is generated from
`data/iscreen/oftr.scr`; `oftr_ru.lua` is generated from
`data/iscreen/oftr2.scr`. Both are pinned to `9f37f69d^` (`47c0c555`). The
generated graph is **not** reconstructed from `oftr*.uib`, and
`data/iscreen/temp.scr` is a generated test concatenation, not an input.

Includes resolve from the `data/` root (`#include "iscreen/..."` and
`#include "actint/..."`). The full closure is:

| Entry | Files | Source bytes | Source lines |
| --- | ---: | ---: | ---: |
| `iscreen/oftr.scr` (EN) | 68 | 434,230 | 21,420 |
| `iscreen/oftr2.scr` (RU) | 68 | 434,233 | 21,422 |

Sixty-four files are shared and byte-identical. The four locale-specific pairs
are:

| EN | RU |
| --- | --- |
| `iscreen/oftr.scr` | `iscreen/oftr2.scr` |
| `iscreen/scripts/strings1.inc` | `iscreen/scripts/strings2.inc` |
| `iscreen/scripts/mmenu1.inc` | `iscreen/scripts/mmenu2.inc` |
| `iscreen/scripts/cr_main1.inc` | `iscreen/scripts/cr_main2.inc` |

`iscreen/scripts/strings.inc` is the shared base string table; `strings1.inc`
and `strings2.inc` add the EN/RU strings. `iscreen/scripts/mainmenu.scr` is in
the closure through `main.inc`; `mainmenu.inc` is the screen template around
it.

The ActInt inputs are compile-time headers only:
`actint/aci_ev.inc` (ActInt event command codes), `actint/a_consts.h` (server,
button, matrix and color-scheme constants), `actint/mlconsts.h` (ML event
startup types and IDs), and `actint/aci_ml.inc` (ML names and macros). The
iScreen side also includes `iscreen/ext_evnt.h` (external event codes).
`iscreen/scripts/vkeys.inc` is included for key names but is not UI content;
the runtime key-name table stays in C++.

Generated output for the same revision:

| File | Bytes | Lines |
| --- | ---: | ---: |
| `scripts/data/iscreen/oftr_en.lua` | 1,189,283 | 87,182 |
| `scripts/data/iscreen/oftr_ru.lua` | 1,202,008 | 87,336 |

The RU graph is 13,725 bytes / 154 lines larger. The difference is dominated by
the localized strings; object/event structure is generated from the same
templates and the shared source files.

To reproduce the closure manually, check out `9f37f69d^` in a separate
worktree and follow every `#include "..."` from the entry file relative to
`data/`; add the file to the set and repeat. The development target
`vangers_ui_content_ir` does not currently expose a `--list-inputs` mode, so
the closure above is the documented input list.

## Source IR tool

The main tree keeps a development-only target `vangers_ui_content_ir`
(`EXCLUDE_FROM_ALL`). It links the same sources as the game plus the retained
text parser and native graph loaders; the game target has no binary-script or
text-parser path. The old `.scr`/`.inc`
sources were deleted by `9f37f69d`; check them out in a separate worktree and
run the tool from that worktree's `data/` directory because includes and assets
are relative to it:

```text
git worktree add ../Vangers-old-sources 9f37f69d^
cmake --build build-nobinary --target vangers_ui_content_ir
cd ../Vangers-old-sources/data
../../Vangers/build-nobinary/src/vangers_ui_content_ir \
  --emit-ir acs actint/acs_low.scr out/acs_low.json
```

For ACS, `LoadNativeAcsScreens` parses the `.scr`/`.inc` sources into the same
`aciScreen` graph the runtime uses. The emitter resolves the startup
`set_resource` commands into effective object/background geometry and prints
resource IDs, object IDs/types, input strings/colors/fonts, scroller art,
frame sequences, events and commands. Multi-line quoted strings keep their
authored line breaks through the dev parser via marker bytes; the JSON output
restores them. The tool is not linked into the game or shipped in artifacts.

The converted pause layouts were derived from this IR, not from the `.uib`
bytes. `scripts/ui/layouts/pause.lua` is `ACS_PAUSE_SCREEN2` (800x600 escave)
and `pause_game.lua` is `ACS_PAUSE_SCREEN1` (640x480 in-game). The
`ui_escave_pause` and `ui_game_pause` goldens verify the converted screens.

The save layouts use the same IR: `save.lua` is `ACS_SAVE_SCREEN0` (scr00),
`save_scr01.lua` is `ACS_SAVE_SCREEN1` and `save_scr02.lua` is
`ACS_SAVE_SCREEN2`. They share the `save_scr.inc` object graph (title, eight
slot fields, OK/Cancel frame sequences) and differ only in the background
asset and offsets. `ui_save` verifies the initial frame, an edited slot name,
the save path and the cancel path. The native object dump
(`acsDumpScreenState`) matches between the layout and the compiled screen.
`script_ui_acs_parity` compares every EN/RU pause and save layout against
`tests/fixtures/acs/parity.toml`, a compact signature generated from the IR.

The four ActInt `.uib` resources were removed after every data block became
source-first. Their historical baseline was:

| File | Size | Compression |
| --- | ---: | --- |
| `resource/actint/aci_low.uib` | 23 690 | raw deflate, expanded 252 782 |
| `resource/actint/aci_low2.uib` | 253 360 | none |
| `resource/actint/aci_hi.uib` | 253 017 | none |
| `resource/actint/aci_hi2.uib` | 253 578 | none |

The historical `data/actint/aci_low.scb` at `9f37f69d^` is 8 851 bytes and does
not match the current `.uib` data; it cannot be used as the ActInt baseline.

## ActInt: the old scripts are the source of truth

`source/master` and `9f37f69d^` have no diff for `items.inc`, `vkeys.inc` or
`actint.inc`. The old ActInt scripts are the upstream originals; the Lua port
did not change their content. They are the source of truth.

The `.uib` files were generated during the Lua port and are **not**
authoritative. They may differ from the old scripts for any reason. In fact
all four ActInt payloads differ from a fresh compile of the old scripts:

- `mode_key`: the source has `VK_F1 = 0x3A`; the `.uib` payload has `0x70`;
- paths: the source has `resource/actint/640x480/...`; the `.uib` payload has
  `RESOURCE\ACTINT\640X480\...` (upper case, backslashes);
- multi-line strings: the `.uib` payload preserves `CRLF` inside the string;
  the current parser splits the line.

These differences are evidence that the `.uib` is a porting artifact, not a
reason to change the new content. The converted TOML/Lua must use the values
from the old scripts: `0x3A`, the original path strings and the authored text.

Consequences:

- iScreen and ACS happen to match the current `.uib`, but that is a pipeline
  sanity check, not the definition of truth.
- ActInt content is converted from the old scripts and verified against the
  old parser object graph. Do not chase `.uib` byte parity for ActInt.
- The dev compiler needs a quote-aware preprocess for the multi-line CP866
  strings; it should preserve the authored string content, not copy the
  `.uib` encoding.
- The generated TOML is the only runtime source; no `.uib` fallback remains.
  The removed containers are kept only as historical compiler baselines.

## Environment rules

- Reproduce the original line endings and encoding. Do not normalise files
  before compiling.
- The compiler needs `resource/iscreen/fonts/sfont00.fnt` and the other
  `sfont*.fnt` files. They are runtime assets, not tracked sources; point the
  compiler at `vangers/bin/resource/iscreen/fonts`.
- The compiler is a development tool. It is not linked into the game and is
  not shipped in runtime artifacts.

## ActInt verification procedure

1. Check out `9f37f69d^` (or `source/master`) and build the compiler with the
   post-`3cf449e9` parser. The pre-fix parser is CRLF-only and cannot handle
   the mixed LF/CRLF include tree.
2. Add a dev-only quote-aware preprocess that keeps a quoted string in one
   token. Several `items.inc` strings span source lines. Preserve the
   authored text; do not copy the `.uib` byte representation.
3. Compile all four ActInt scripts and keep the resulting object graph / IR
   as the baseline.
4. Verify the converted TOML/Lua against that object graph: screen IDs,
   geometry, strings, events, commands, timings and ML data.
5. Do not require `.uib` byte parity for ActInt. The current `.uib` was
   generated during the port and is only a temporary runtime fallback.
6. Record the source/parser pair and the IR hashes in this document.

## Post-baseline changes

| Change | Type | Action |
| --- | --- | --- |
| `3cf449e9` line-ending parser changes | parser | Do not port; the new loader replaces the parser |
| `9f37f69d` native `.uib` resources | packaging | Not a content change |
| B-Zone `ml_data6.inc` speech unlock fix | data | Port to `scripts/ui/ml/bzone.toml`; remove the runtime repair after parity |
| Migration edits that inlined `.inc` data | source structure | Re-evaluate against the frozen baseline; port only real data changes |
| Upstream text/geometry fixes after the baseline | data | Port to the new layout/text content with a regression test |

Add a row for every later data change that must be applied to the converted
content.
