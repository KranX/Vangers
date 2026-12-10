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
| ActInt | candidate `20572143` | parser before `3cf449e9` | `vangers_iscreen_compiler` + `--compile-actint` | to verify against all four ActInt `.uib` token streams |

Verified file hashes:

| File | Size | Result |
| --- | ---: | --- |
| `resource/iscreen/oftr.uib` | 258 702 | compiler output identical |
| `resource/iscreen/oftr2.uib` | 259 490 | compiler output identical |
| `resource/actint/acs_low.uib` | 18 871 | compiler output identical |
| `resource/actint/acs_low2.uib` | 18 906 | compiler output identical |

ActInt resources are not yet reproduced from the current sources:

| File | Size | Compression |
| --- | ---: | --- |
| `resource/actint/aci_low.uib` | 23 690 | raw deflate, expanded 252 782 |
| `resource/actint/aci_low2.uib` | 253 360 | none |
| `resource/actint/aci_hi.uib` | 253 017 | none |
| `resource/actint/aci_hi2.uib` | 253 578 | none |

The historical `data/actint/aci_low.scb` at `9f37f69d^` is 8 851 bytes and does
not match the current `.uib` data; it cannot be used as the ActInt baseline.

## Environment rules

- Reproduce the original line endings and encoding. Do not normalise files
  before compiling.
- The compiler needs `resource/iscreen/fonts/sfont00.fnt` and the other
  `sfont*.fnt` files. They are runtime assets, not tracked sources; point the
  compiler at `vangers/bin/resource/iscreen/fonts`.
- The compiler is a development tool. It is not linked into the game and is
  not shipped in runtime artifacts.

## ActInt verification procedure

1. Check out the candidate source revision and the parser before
   `3cf449e9` in a dev worktree.
2. Build `vangers_iscreen_compiler` and compile all four ActInt scripts.
3. Decompress `aci_low.uib` and compare the token stream with the compiler
   output; compare the other three directly.
4. If they differ, bisect `20572143..9f37f69d^` over commits touching
   `data/actint/**` and `src/actint/{ascript,sscript}.cpp`.
5. Record the first matching source/parser pair here, including the compiler
   command and SHA-256 of the outputs.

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
