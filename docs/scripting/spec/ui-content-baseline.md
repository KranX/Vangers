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
| ActInt | no matching source found yet | `9f37f69d^` parser plus a dev-only quote-aware preprocess | `vangers_iscreen_compiler` + `--compile-actint` | lengths match, bytes differ; see the mismatch section below |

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

## ActInt source mismatch (2026-12-10)

The current ActInt sources compile only after a dev-only preprocess that keeps
quoted strings in one token: `items.inc` contains CP866 prompt strings wrapped
across source lines. With that fix all four ActInt scripts compile, but the
token stream still does not match the current `.uib`:

- `mode_key`: the source has `VK_F1 = 0x3A`; the `.uib` payload has `0x70`;
- paths: the source has `resource/actint/640x480/...`; the `.uib` payload has
  `RESOURCE\ACTINT\640X480\...` (upper case, backslashes);
- multi-line strings: the `.uib` payload preserves the original `CRLF` inside
  the string; the current parser splits the line.

The payload lengths match for all four files, but the bytes differ. This means
the current `.inc` files are not the exact source of the ActInt `.uib`. The
`.uib` is most likely the original game binary data, or it was produced by a
different toolchain that normalised paths and key codes.

Consequences:

- iScreen and ACS remain source-first: their compiler output is byte-identical.
- ActInt `.uib` is the runtime authority until the original source/toolchain is
  found. Do not claim ActInt parity or delete those resources yet.
- The conversion must reconcile the `.inc` object graph with the `.uib`
  differences (key codes, path normalisation, CRLF in strings), or keep ActInt
  on the legacy path longer.
- The dev compiler must preserve `CRLF` inside quoted strings. Replacing line
  breaks with spaces changes the payload and is not acceptable.

## Environment rules

- Reproduce the original line endings and encoding. Do not normalise files
  before compiling.
- The compiler needs `resource/iscreen/fonts/sfont00.fnt` and the other
  `sfont*.fnt` files. They are runtime assets, not tracked sources; point the
  compiler at `vangers/bin/resource/iscreen/fonts`.
- The compiler is a development tool. It is not linked into the game and is
  not shipped in runtime artifacts.

## ActInt verification procedure

1. Check out `9f37f69d^` and build the compiler with the post-`3cf449e9`
   parser. The pre-fix parser is CRLF-only and cannot handle the mixed
   LF/CRLF include tree.
2. Add a dev-only quote-aware preprocess that keeps a quoted string in one
   token and preserves embedded `CRLF`. Several `items.inc` strings span
   source lines.
3. Compile all four ActInt scripts and compare the payload with the `.uib`
   data; decompress `aci_low.uib` with raw deflate first.
4. If bytes differ, classify each diff as source data (key code, path, text)
   or toolchain transform (path normalisation, line endings). Search the
   original game data or an older source/toolchain for the matching values.
5. Record the first matching source/parser pair here, including the compiler
   command and SHA-256 of the outputs. Until then, do not delete the ActInt
   `.uib` resources.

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
