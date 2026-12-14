# UTF-8 text in actint

Actint stores display text in UTF-8: HUD and shop panels, inventory labels and
comments, menu entries, dialogue lines and topics, world/location labels,
mouse-prompt sources, animated messages and full-screen text pages. The bitmap
renderer and old scripts remain supported. See also [iscreen](iscreen-ttf.md),
[ACS and save metadata](acs-ttf.md) and [Diagen](diagen-utf8.md).

## Input and output boundaries

- Actint, ACS and iscreen use `settings::decode_text` for source and binary
  display strings. The default is CP866. Resource paths, location lookup keys,
  screen/object IDs and animation names remain opaque.
- New scripts can put `utf8_text` before their display strings. The flag is
  serialized as a new trailing option without renumbering existing options;
  source and binary readers then validate and retain UTF-8 directly. The flag
  applies to subsequent display strings in that parse, including included files.
  There is no encoding autodetection or rewrite of existing resource files.
  Mixing a CP866 include after this flag is an error, not an implicit reset.
  Invalid UTF-8 is reported through `handle_error` / `ErrH.Abort`, including the
  input resource, option and source-line/binary-offset diagnostic. The new
  `alloc_utf8` / `add_utf8_str` input boundaries also report invalid text through
  `ErrH.Abort`, with the API name, instead of leaking an exception into the game.
- Diagen phrases/topics now cross a UTF-8 boundary in both directions; see
  [Diagen resources and save compatibility](diagen-utf8.md). Compass captions
  now stay UTF-8, with independent opaque selection keys and no encoding-back
  round trip; see [UVS/compass boundaries](uvs-compass-utf8.md). Player names
  are decoded at the [negotiated network boundary](chat-player-utf8.md).
- `aciPromptData::add_str` and `aciScreenText::alloc` retain their legacy CP866
  input contracts. New producers use `add_utf8_str` / `alloc_utf8` directly;
  copying and storage preserve characters absent from the old fonts.
- Actint uses explicitly named `*Utf8` width/draw entry points. They create a
  temporary bitmap view through the existing UTF-8 to CP866 codec when the
  bitmap backend is selected. With `video.ttf_text = true`, the same entry points
  lay out and draw Unicode directly; see [the TTF backend](actint-ttf.md).
  Low-level bitmap functions such as `aPutStr` still accept CP866.
  Width and drawing share the same glyph mapping, including the smaller
  numeric-only font: unrepresentable characters/out-of-range glyph indices use
  `?`, or a space when `?` is unavailable. Fonts with no space glyph (32 or fewer
  glyphs) produce an empty bitmap view, never an embedded NUL or an invalid index.
- Bitmap-mode XGR mouse-prompt copies encode at the presentation boundary.
  Iscreen mechos captions and ACS labels now remain UTF-8 after their follow-up
  migrations. Save metadata encoding is explicit; see [ACS save compatibility](acs-ttf.md).
  XGR's `set_text` borrows storage, so the actint adapter uses `init_text` to
  own the converted CP866 bytes. Repeated updates release the previous copy;
  unchanged hover text reuses it. XGR also owns the active displayed snapshot,
  since its source can be replaced while the mouse remains stationary.
  Active prompts are refreshed before capturing their background, so text and
  geometry change together. TTF-mode actint prompts own UTF-8 and select per-prompt
  measure/draw callbacks; other XGR callers retain the global CP866 callbacks.
  No hit, empty text, or a list switch clears stale
  state. A list switch never dereferences the old list: it may already be freed.

The `$` currency glyph, arrow/control glyphs, palettes and numeric highlighting
are unchanged. Look up interface labels in the active [catalog](localization-packages.md)
at the point of use. Do not keep global pointers into a replaceable catalog.

## Text operations

[Measured layout](text-flow.md) handles dialogue and full-screen pages.
Prompt clipping changes only the presentation copy: a wider redraw can show the
full original. Reveal counts Unicode scalars, not bytes.

Each prompt owns its rows with their colour and duration. Scripted AI messages
keep their original row mask and independent expiry times. Catalog notifications
cache only the current message's wrapped rows and widths. New text, a different
font/backend, available width or row count, fallback or reveal budget requires
new layout. Position and reveal advance independently. Show the complete message
within its original lifetime, try the English fallback if necessary, or log and
skip it; do not add scrolling or change game timing.

Scalar-boundary helpers live in the neutral `text/utf8` module. Bitmap adapter
declarations live in `actint/raster_text.h`, separate from text utilities.
The animated help-text overlay lives in actint rather than the particle-lighting
module; lighting no longer includes or calls the actint text APIs.

## Validation

After building out of tree with `BUILD_TESTING=ON`:

```sh
ctest --test-dir "$build" --output-on-failure -R '^(actint_.*|text_encoding|text_layout|compass_.*)$'
```

- `actint_script_roundtrip` runs the production writer and binary reader in
  separate processes. It checks option 157, includes, CP866 compatibility and
  Unicode labels, plus diagnostics for mixed encodings, damaged SCBs and
  invalid API input. Only expected-abort subprocesses disable leak-at-exit
  checks; successful parsing and cleanup must pass with leak checking on.
- `actint_text`, `actint_mouse_prompt` and `actint_runtime_regressions` cover
  glyph limits, ownership, stationary updates, list switches, independent
  expiry, narrow/wide redraws, ML lifetimes and unaligned packed I/O.
- The render and compass fixtures exercise both backends, notification
  wrapping, fallback, timer changes, AI row masks and Unicode player names.
  Test entry points link the runtime without starting the game. Desktop
  executables compile the SDL entry point directly for MinGW startup.
