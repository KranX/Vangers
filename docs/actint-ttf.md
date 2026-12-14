# Native-resolution actint TTF text

This stage builds on actint's UTF-8 storage. It replaces the **actint output
paths**, not just one screen: HUD/info panels, inventory/menu labels and counts,
shop descriptions/prices, escave dialogue/topics, world-map letters, mouse
prompts, animated messages, racing labels and full-screen text pages.

## Enable / disable

In the game's `settings.toml`, set the existing `[video]` table's field:

```toml
[video]
ttf_text = true
```

Restart the game. The default is **false**, retaining the original bitmap
renderer. This setting does not convert resources, saves, or network data.

Builds require **SDL3_ttf 3.2+** and **HarfBuzz** in addition to SDL3/SDL3_net. The
Linux, macOS, MSYS2 and vcpkg build configurations include both. `INSTALL` describes
the platform prerequisites. The TTF is embedded at build time: users do not need
to copy a new font into an existing private game-data installation.

## Font and text contract

Actint uses the embedded Vangers Text face. [Iscreen](iscreen-ttf.md) also uses
Menu and Display for procedural relief. The same [font fallback](font-language-coverage.md)
applies to all three: select by glyph coverage, then try Noto Sans JP Medium,
then a presentation-only `?`. Neither fallback changes the stored UTF-8.

- Canonical UTF-8 reaches SDL3_ttf without a CP866 round trip.
- Layout and drawing share font-unit advances. The face's included one-pixel
  tracking is removed before applying each caller's spacing. Historical cell
  sizes, line spacing and fixed per-letter vertical placement remain explicit.
- FreeType receives both native-output scales through SDL3_ttf, including narrow
  and wide legacy cell variants. Window resizing does not change wrapping or
  hit boxes. Neither axis of a rendered letter is stretched from an 800×600 image.
- Narrow proportional range cells keep their baseline and line height but fit
  the primary outlines uniformly. Counters fit to the cell width. Below design
  size, use the midpoint of the width and height fits (13.3 px for 7×14
  `cfont01`), so letters are not cramped and figures do not stretch upwards.
  Drawing and advances use the same scale. Spaces and NBSP take the range
  font's space advance (5 px for `cfont01`) before caller spacing. Colour
  highlighting does not affect metrics. Fallback glyphs keep their own scale.
- Drawing at 18 pixels per cell or below uses light vertical hinting for small-text
  clarity. Larger output and all layout metrics remain unhinted. This does not
  change the font asset, advances, wrapping, or the legacy bitmap control icons.
- Thin strokes split between pixels get a coverage lift, not a wider outline:
  for coverage `a` in [0,1], add `4 * weight * (a * (1-a))²`. The weight fades
  from 1 at 14 output pixels per cell (shop prices) to 0 at 18. The fixed
  16-pixel description panel gets half strength. Empty gaps and solid pixels
  stay unchanged, including on the fallback face. Compact figures only need
  this lift below 14 output pixels; it reaches full strength at 10.
- Standard-font borders are an output effect, not baked into the outlines.
  Packed numeric/price colours and the currency sign remain supported.
  Range fonts select the existing palette bank/intensity; antialiasing coverage
  is separate from palette colour, so palette fades still work.
- Original control/icon cells remain bitmap images with their old bearings.
  They are not interpreted as alphabetic Unicode glyphs.

## Why companion text layers

Actint does not draw only to the screen. It paints temporary indexed buffers,
retained panel bitmaps and the iscreen colour map; those are then copied,
scrolled, clipped and overlaid by inventory art, gates, cursor and prompts.
Drawing one late SDL text overlay would lose that ordering. Drawing TTF into
those low-resolution indexed buffers would lose native-resolution contours.

`xgraph/text_layer` therefore retains a small companion layer only for registered
buffers. A draw owns its text/image; buffer copies own visibility snapshots.
Bitmap writes invalidate the affected logical cells; transparent writes leave
unwritten cells intact. Copies and terrain-height masks carry the text along.
These logical masks determine **occlusion**, not the contours of the glyphs.

At presentation the two XGR layers are composited at the actual SDL output size,
using the current palette and existing scene aspect/letterbox rectangle. The
cursor/prompt background is restored after presentation, including its text
snapshot. Resizing and buffer destruction discard stale companion state.

Each texture has its own presentation cache, independent of cursor save/restore.
New textures and geometry changes require a full render. Otherwise XGR checks
occlusion only at visible text cells. A mask change updates their affected area
with a one-output-pixel margin for fractional rounding. A new draw list or
palette change covers both the old and new text bounds. Empty layers skip
presentation without forgetting the old contents.

Recompose intersecting draws in their original order and at their full glyph
scale. Compare the result in bands (1 MiB of scratch pixels per layer) against
the last upload. SDL receives at most one rectangle per layer and nothing if
the pixels match. Distant changes can still span a large rectangle.

[Iscreen](iscreen-ttf.md) uses native output for flat text and tooltips, but
draws relief on the logical height map. [ACS](acs-ttf.md) and [chat](chat-player-utf8.md)
also share the backend. Original bitmap entry points retain their CP866 contracts.

## Validation

Run the normal out-of-tree CMake build and CTest suite. `actint_ttf` checks:

- embedded/source font metrics and complete pixel equality;
- real RU/EN strings, Ёё, spacing, CR/LF, missing glyphs and invalid UTF-8;
- native detail at 2× resolution, fractional scales and narrow/wide cells;
- palette changes, premultiplied alpha, borders and numeric/currency highlighting;
- original control-icon bearings/pixels and safe missing-icon fallback;
- clipping, top-layer/terrain masks, partial transparent erasure, self-copies,
  ownership after source release, resize and buffer deregistration;
- replay of partial texture updates against full composition, including
  fractional scales, overlapping translucent draws and cursor restoration.

`actint_mouse_prompt` additionally checks owned canonical UTF-8 and per-prompt
callbacks without changing the shared legacy XGR callbacks. The settings test
checks bitmap-by-default and TTF-setting persistence. The existing source/binary
script and runtime regressions remain in the suite.

The `actint_menu_{bitmap,ttf}` and `actint_counter_{bitmap,ttf}` integration
tests use real production widgets and generated BML fixtures (no private assets).
They check question-menu centering, selection changes, scrolling and clearing,
plus range/standard counter origins at 1×/2× output. The composed question
must keep the end of its prefix (the `ь` in `А что иль кто есть`): only the menu
set clears the shared canvas. A child's allocation may overlap its neighbour
to accommodate longer topics.
The glyph test checks complete soft-sign and digit coverage, light hinting at
1×, unhinted outlines at 2×, a return to 1× without changing layout metrics
and compact RU/EN shop rows against bitmap reference advances.

For visual checks, use separate game-data copies. Compare RU/EN dialogue,
question selectors, shop prices, hover prompts and inventory at 800×600 and
1600×1200, plus a letterboxed window. Distinguish software-renderer checks
from physical input and GPU/HiDPI tests. The full game also loads legacy
assets outside these fixtures: a previous strict UBSan game run reported an
unaligned read in `aciCHTree::load` (`chtree.cpp`).
