# Iscreen: UTF-8 text and procedural TTF relief

For renderer selection, fallback and visual setup see [fonts](fonts.md).
ACS pause/save labels use a [different material](acs-ttf.md).

## Relief and clicks

`hfont01` selects Menu; `hfont00` and the smaller `hfont03/04` select Display.
Keep the original `.fnh` assets for metrics, bitmap mode and icons (`hfont02`
and control cells), **not** as height profiles for TTF letters. Existing cells
retain their advances, spacing and hit boxes. For non-space glyphs with blank
cells or no CP866 equivalent, use TTF metrics rather than a blank cell or
the replacement `?` width.

[Relief generation](../src/iscreen/relief_font.cpp) uses one algorithm for all
outlines, including fallback:

1. Rasterize a 4× mask. Thicken strokes inside the glyph box by up to ½ of a
   logical pixel per side for Menu and ¼ for Display. A broad bevel alone
   leaves thin, unfocused strokes almost flat against textured terrain.
2. Compute inside distances with a two-pass chamfer transform. A rounded
   sine bevel raises Menu from 15 to 36 height units and Display from 12 to 27.
   Bevel widths scale with height. Apply broad smooth variation and average
   the coverage-weighted heights back to the logical grid.
3. Add deterministic glyph-local grain **after** downsampling so antialiasing
   cannot erase the texture. Amplitudes are 2.1 (Menu) and 0.945 (Display),
   fading towards the background at low heights.
4. Use the original `scale_buf`, `smooth_buf`, `put_buf`/`put_tbuf` and
   `iregRender` for terrain lighting, shadows, masks, negative scale and hiding.
   Draw recessed TTF Menu text at a quarter of the signed depth to keep the
   shadows out of adjacent strokes. Raised text and bitmap depths are unchanged.
   Copy exact relit scanline spans outside the nominal object, including wrapped
   shadow tails. A larger rectangle would copy stale pixels over neighbours.

The [menu script](../data/iscreen/scripts/mainmenu.scr) aligns objects, not
just their string elements. The six centres form a diagonal, while settings
labels align to the right before a shared value column. The same anchors drive
all languages, including the clickable bounds and shadow margins.

The `buttons.inc` press/release and blur commands keep their original timing
(seven ticks each). There is no separate easing or flat shadow overlay.
Cache heights per glyph and size for the interface lifetime. Lookup precedes
allocation; returned references stay valid when another size is inserted.
Only clipping or animation needs temporary buffers on the warm drawing path.

## Encoding boundaries

[UI script decoding](actint-text.md#input-boundaries) also applies to included
files, `text`, `s_text` and subsequent `text_object` resources. SCB stores the
resource bytes and encoding flag. For `@resource:` roles the owning
[package](localization-packages.md) supplies the encoding.

- Fields reserve four bytes per scalar plus cursor/NUL. Consume whole SDL text
  events. Backspace/left remove one scalar; Enter removes only the cursor;
  Escape restores the UTF-8 backup.
- `iTextData` owns decoded source and [layout rows](text-flow.md). LF/CRLF and
  an unterminated final line survive. Static lists skip blanks.
- `iGetOptionText` / `iSetOptionText` preserve UTF-8 through settings, even if
  the font lacks a glyph. `iGetOptionValueCHR` / `iSetOptionValueCHR` remain
  CP866 boundaries for legacy fields such as the default password. Refresh
  those views on value or linked-option commit. Multiplayer results use UTF-8;
  [player names](chat-player-utf8.md) and [save titles](acs-ttf.md#save-compatibility)
  have separate compatibility rules.

## Verification

Compare unfocused, focused, pressed and restored menu frames with bitmap mode.
Inspect intermediate blur, lighting and shadow tails across the full 14-frame
button sequence. Recheck settings, credits, history and load slots after
resizing. `iscreen_relief_cache` checks warmed lookups, not whole-frame FPS.
