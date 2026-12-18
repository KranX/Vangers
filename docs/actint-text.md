# Actint text

HUD, inventory, shop, prompts, dialogue, maps and full-screen pages store
UTF-8 independently of the [selected renderer](fonts.md).

## Input boundaries

- Actint, [ACS](acs-ttf.md) and [iscreen](iscreen-ttf.md) use `settings::decode_text`
  for source and SCB display fields. Default CP866; the appended `utf8_text`
  opcode selects validated UTF-8 for subsequent fields, including those in included files.
  It neither renumbers old opcodes nor guesses encodings. A CP866 include
  after the flag is an error. Resource paths, lookup keys, object IDs and
  animation names are not display text.
- Mixed or malformed input reports resource, option and line or binary offset
  through `handle_error` / `ErrH.Abort`. `aciPromptData::add_utf8_str` and
  `aciScreenText::alloc_utf8` also report invalid input with the API name.
  Legacy `add_str` and `alloc` still take CP866.
- [Diagen](diagen.md) supplies UTF-8 text and separate question IDs.
  [Compass labels](uvs-compass-utf8.md) also have opaque selection keys.
  Decode [player names](chat-player-utf8.md) at the negotiated network boundary.
  Look up [catalog labels](localization-packages.md) at use, not via global
  pointers into a replaceable catalog.

## Measuring and painting

Use the `*Utf8` entry points in `actint/raster_text.h` for width and drawing.
Only bitmap presentation converts to CP866. Low-level `aPutStr` still takes
CP866. Measurement and drawing map unsupported or out-of-range characters
to `?`, then space. A bitmap font with no space (≤32 glyphs) gets an empty
view, never an invalid index. Preserve `$`, control icons and packed numeric
highlight colours in both backends.

TTF layout subtracts the face's built-in tracking before applying caller
spacing. Drawing and measurement share advances. Narrow proportional range
cells fit uniformly to width while keeping the line box and baseline. Below
design size, average the width and height fits (13.3 px for 7×14 `cfont01`):
width alone crowds letters, height alone stretches figures. Space and NBSP
use the range font's space advance (5 px here) before spacing.

At up to 18 output pixels per cell (fallback: per em) use light vertical
hinting for drawing only. To strengthen thin strokes split across pixels,
add `4 * weight * (a * (1-a))²` to normalized coverage `a`. Weight fades
from 1 at 14 pixels to 0 at 18 (10 to 14 for compact figures). This keeps
gaps open and solid areas unchanged. The 16-pixel description uses half strength.

`TextLayout::paint` clips ink to the destination and optional parent clip.
Coverage scales intensity in a palette range; single colours and borders use
a half-coverage cutoff. Transparent pixels leave the destination intact.
Text travels with the indexed pixels through palette fades, scrolling,
masks, self-copies and cursor restoration.

## Prompts and pages

XGR's `set_text` borrows storage. The adapter uses `init_text` for an owned
CP866 bitmap copy, reusing unchanged text. TTF prompts own UTF-8 and provide
per-prompt callbacks without changing the global CP866 callbacks. XGR owns
the displayed snapshot too: a stationary hover's source can change. Refresh
before capturing the background; clear on empty text, no hit or list switch
without dereferencing a potentially freed old list.

[Measured layout](text-flow.md) handles dialogue and full-screen pages.
Clip only a presentation copy so wider redraws recover the source. Reveal
counts scalars. Scripted AI prompts retain row masks, colours and independent
expiry. Catalog notifications cache rows and widths until text, font/backend,
width, row capacity, fallback or reveal budget changes. The whole message
must fit and appear within the original timer. Only HUD notifications allow
emergency punctuation breaks. Try English if needed, then log and skip rather
than add scrolling or change timing.

## Verification

```sh
ctest --test-dir "$build" --output-on-failure -R '^(actint_.*|text_encoding|text_layout|compass_.*)$'
```

For [visual QA](fonts.md#visual-checks) compare shop prices and digits,
inventory, stationary hover updates and question scrolling. Check the arrows
and final `ь` in `А что иль кто есть`. Only the menu set clears the shared
canvas: child allocations can overlap to accommodate longer topics.
A previous full-game UBSan run reported an unaligned read in `aciCHTree::load`
(`chtree.cpp`), outside the generated fixtures.
