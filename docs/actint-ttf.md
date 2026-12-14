# Actint TTF text on indexed surfaces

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
- FreeType rasterizes at the logical cell size. SDL scales the finished frame,
  including text, to the window. Resizing does not change advances, wrapping
  or hit boxes, but enlarged text is softer than a native-resolution overlay.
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
- Packed numeric/price colours, the currency sign and bitmap control/icon
  cells keep their original meaning. Icons are not alphabetic Unicode glyphs.

## Indexed output

`TextLayout::paint` clips the ink bounds against the destination's width,
height and optional parent clip. For a range font, the opacity scales the
intensity within the glyph's palette bank. A single-colour font or border
uses a half-coverage cutoff. Empty pixels leave the destination intact.
Only palette indices are written, so fades still use the current game palette.

Text then travels with the existing pixels through panels, terrain masks,
self-copies, scrolling, inventory art and cursor background restoration.
XGR has no text registry, extra textures or upload cache. [ACS](acs-ttf.md)
keeps a local backup of overwritten pixels for editable labels that extend
beyond the background sprite. [Iscreen relief](iscreen-ttf.md) still uses
the logical height map. Original bitmap entry points retain their CP866 contracts.

## Validation

Run the normal out-of-tree CMake build and CTest suite. `actint_ttf` checks:

- embedded/source font metrics and complete pixel equality;
- real RU/EN strings, Ёё, spacing, CR/LF, missing glyphs and invalid UTF-8;
- fractional and supersampled glyph masks and narrow/wide cells;
- palette ramps, borders, highlighting and transparent pixels;
- original control-icon bearings/pixels and safe missing-icon fallback;
- clipping at negative origins, parent clips, offscreen writes and guard bytes.

`actint_mouse_prompt` additionally checks owned canonical UTF-8 and per-prompt
callbacks without changing the shared legacy XGR callbacks. The settings test
checks bitmap-by-default and TTF-setting persistence. The existing source/binary
script and runtime regressions remain in the suite.

The `actint_menu_{bitmap,ttf}` and `actint_counter_{bitmap,ttf}` integration
tests use real production widgets and generated BML fixtures (no private assets).
They check question-menu centering, selection changes, scrolling and clearing,
plus range/standard counter origins on the actual indexed canvas. The composed question
must keep the end of its prefix (the `ь` in `А что иль кто есть`): only the menu
set clears the shared canvas. A child's allocation may overlap its neighbour
to accommodate longer topics.
The glyph test checks complete soft-sign and digit coverage, light hinting at
1×, unhinted outlines at 2×, a return to 1× without changing layout metrics
and compact RU/EN shop rows against bitmap reference advances.

For visual checks, use separate game-data copies. Compare RU/EN dialogue,
question selectors, shop prices, hover prompts and inventory at 800×600 and
in letterboxed Full HD and 4K windows. Distinguish software-renderer checks
from physical input and GPU/HiDPI tests. The full game also loads legacy
assets outside these fixtures: a previous strict UBSan game run reported an
unaligned read in `aciCHTree::load` (`chtree.cpp`).
