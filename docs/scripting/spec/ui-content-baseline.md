# UI content baseline

Status: pinned for iScreen/ACS; ActInt baseline still to be verified.

This document records the exact legacy sources and parser used to convert the
old UI DSL into the new layout/TOML/Lua content. See
[`ui-content-conversion-plan.md`](ui-content-conversion-plan.md) for the
conversion plan.

## Baseline table

| Dialect | Source revision | Parser revision | Compiler | Verification |
| --- | --- | --- | --- | --- |
| iScreen | `9f37f69d^` (`47c0c555`) | `9f37f69d^` (`47c0c555`) | `vangers_iscreen_compiler` | `oftr.scr`/`oftr2.scr` byte-identical to `oftr.uib`/`oftr2.uib` |
| ACS | `9f37f69d^` (`47c0c555`) | `9f37f69d^` (`47c0c555`) | `vangers_iscreen_compiler` + `--compile-acs` | `acs_low.scr`/`acs_low2.scr` byte-identical to `acs_low.uib`/`acs_low2.uib` |
| ActInt | `source/master` / `9f37f69d^` (unchanged by porting) | `9f37f69d^` plus a dev-only quote-aware preprocess | `vangers_iscreen_compiler` + `--compile-actint` | old parser object graph; `.uib` is a porting artifact, not a parity target |

Verified file hashes:

| File | Size | Result |
| --- | ---: | --- |
| `resource/iscreen/oftr.uib` | 258 702 | compiler output identical |
| `resource/iscreen/oftr2.uib` | 259 490 | compiler output identical |
| `resource/actint/acs_low.uib` | 18 871 | compiler output identical |
| `resource/actint/acs_low2.uib` | 18 906 | compiler output identical |

These matches are pipeline sanity checks. The old scripts remain the source of
truth; the `.uib` files are generated porting artifacts.

ActInt resources are not yet reproduced from the current sources:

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
- The current ActInt `.uib` can stay as a temporary runtime fallback until the
  converted content is ready, but it is never used to derive content.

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
