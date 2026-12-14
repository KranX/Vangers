# Iscreen: UTF-8 text and procedural TTF relief

This stage covers iscreen's menu, settings/controls, history, credits, text pages,
load-slot/server-list labels, static mouse prompts and editable fields. It builds
on actint's shared SDL3_ttf implementation rather than replacing the game UI.
[ACS pause/save editing](acs-ttf.md) now has its own UTF-8/TTF path.
See [chat](chat-player-utf8.md), [Diagen](diagen-utf8.md) and the
[Japanese pilot](japanese-localization-pilot.md) for their separate contracts.

## Enable

Use the existing setting and restart:

```toml
[video]
ttf_text = true
```

The default remains `false`. UTF-8 storage works in either renderer; disabling
TTF encodes only at bitmap presentation. Neither setting rewrites game resources,
saves or network packets. The approved Menu and Display faces are embedded next
to Text, so existing data installations need no separately copied TTF files.
See [font provenance](../data/resource/actint/fonts/README.md).

## Relief and clicks are not a flat shadow

- `hfont01` selects **Menu**; `hfont00` selects **Display**. The smaller
  `hfont03/04` roles use Display with their original dimensions.
  The icon-only `hfont02` and control cells remain bitmap.
- TTF coverage generates heights directly: a 4x mask, a two-pass chamfer
  distance field and a rounded bevel. Smooth shape variation and deterministic
  glyph-local grain produce the surface; grain is added after downsampling so
  it is not averaged away with contour antialiasing. Menu/Display use two style
  calibrations of the same algorithm, never per-language/per-letter rules.
  Grain amplitude is 2.1 height units for Menu and 0.945 for Display: 30% below
  the initial grain version, with the same pattern, bevel and broad variation.
- Menu uses optical stroke compensation (up to ¾ of a logical pixel per
  side inside the existing glyph box) and a raised face with a shorter bevel.
  Thin strokes, including those from the fallback face, then catch enough
  terrain lighting to stand out against the textured background when not
  selected. No extra shadow, overlay, layout adjustment, or language-specific
  font branch is needed. Display keeps its previous quarter-pixel compensation
  and relief profile.
- No original letter height profile is read, copied, interpolated or filled in
  the TTF path. The generic terrain renderer still provides lighting and shadows;
  this does not replace them with a flat colour-noise/shadow overlay.
- Existing glyph advances, spacing and hit boxes remain tied to the original
  resources; newly supplied glyphs use TTF metrics where the old cell was blank
  or CP866 cannot represent the codepoint. CP866's replacement `?` is never used
  as a new letter's source metric.
- Output still uses `scale_buf`, `smooth_buf`, `put_buf`/`put_tbuf` and
  `iregRender`: terrain, illumination, shadows, masks, negative scale, hide mode
  and background restoration retain their existing meanings. The TTF object
  redraw also copies the exact relit scanline spans outside the nominal object,
  including wrapped shadow tails, without copying stale pixels in a larger
  rectangular bounding box. Bitmap-mode redraw remains unchanged.
- No click script, event command or timing is changed. This includes the
  seven-tick press/release and blur schedule in `buttons.inc`; it is not replaced
  with a new interpolation/easing function.

**Resolution boundary:** flat iscreen text and prompts use the existing native
output companion layer. Relief is rasterized into the original logical height
map before terrain illumination. Enlarging the window therefore still enlarges
that relief map. This is not a fully native-resolution relief renderer; that
requires a separate height/lighting/compositing change, not a fake shadow overlay.
Original `.fnh` assets are still needed for compatibility metrics, the bitmap
fallback and non-text icons, but not as a source of TTF letter heights.

### Cache and cost

Generation is linear in mask area and runs once per glyph/size. Cached height
vectors are returned by const reference; cache lookup precedes any output-buffer
allocation. Inserting another size does not invalidate existing references.
Unclipped drawing consumes the cached vector directly; only actual clipping or
animation needs temporary buffers. Cache lifetime follows the font/interface.
There is no per-frame random generation, new dependency or general material engine.

A standalone regression counts allocations during 1,000 warmed height lookups:
zero allocations, no copies and no additional rasterization. This is a cache-path
check, not an FPS benchmark or a claim that a whole frame allocates nothing.

## Encoding boundaries

Inside iscreen, display strings, prompts, page data and editable fields are
canonical UTF-8. Fixed buffers reserve four bytes per character plus cursor/NUL;
limits count complete Unicode scalars, not UTF-8 bytes. This is not grapheme-aware
editing or an IME implementation.

Old script/text resources remain CP866 and are decoded when loaded. New scripts
can put the same directive used by actint before their display text:

```
utf8_text
```

It also applies to included source text, `text`/`s_text` files and subsequent
`text_object` resources. Those bytes are validated as UTF-8, never transcoded
through CP866. Paths, identifiers and script commands are not display strings.
The flag is appended to the SCB opcode table; existing opcode numbers and old
SCB files are unchanged. The compiler stores resource bytes plus the explicit
encoding flag, and the runtime decodes once when constructing its model.

- SDL text-input events are consumed in full. Backspace/left remove one scalar;
  Enter removes only the cursor; Escape restores the UTF-8 backup.
- Page and static text loaders share one decoder. Catalog resources use the
  encoding of their owning package. `iTextData` owns decoded source and
  [layout rows](text-flow.md); blank page lines, CRLF/LF and the last line
  without a newline survive. Static element lists still skip blank lines.
- `iGetOptionText` / `iSetOptionText` are canonical UTF-8 APIs, including the
  settings adapter. Unsupported glyphs must survive a settings round-trip.
- `iGetOptionValueCHR` / `iSetOptionValueCHR` remain explicit CP866 compatibility
  boundaries for network and other legacy consumers. Cached legacy name views
  are refreshed when values or linked options are committed.
- [Save headers](acs-ttf.md) and [player names](chat-player-utf8.md) have
  explicit compatibility boundaries. Multiplayer result labels are already
  UTF-8; only legacy fields such as the default password use CP866.
- [Fallback](font-language-coverage.md) selects glyphs by coverage, not locale.
  U+E000 (present in TTF, absent from CP866) exercises independent TTF metrics
  and procedural relief. Glyph coverage alone does not provide shaping,
  bidirectional text or grapheme editing.

## Verification

The out-of-tree CTest suite includes production source/SCB parser round-trips,
legacy and explicit UTF-8 resource/page loading, complete SDL input events for
both field types, scalar deletion/cancel/commit, canonical settings versus legacy
network views, procedural relief, signed bitmap relief, original scale/blur operations and the actual
14-frame button command sequence. Tests generate their own assets outside the
repository; private game data is not required.

Relief tests also cover missing legacy height maps, non-CP866 glyphs, empty
masks, solid-glyph edges, cache reference stability and wrapped shadow spans.
For visual QA, compare normal, focused, pressed and restored menu frames against
the original bitmap renderer. Check the intermediate blur and lighting, not
just the final frame. Recheck settings, credits, history and load slots in
both modes after resizing. Software event injection is not physical-input QA.
