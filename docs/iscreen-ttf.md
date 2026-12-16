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

[Relief generation](../src/iscreen/relief_font.cpp) uses the selected face
and role, not the language:

1. Rasterize a 4× mask. Leave primary Menu outlines (including Kiba) alone.
   For Menu fallback, expand sparse strokes by up to 1¼ logical pixels per
   side, tapering to ¼ for dense glyphs. Display always uses ¼. This leaves
   advances and hit boxes intact. Compute inside distances by a two-pass
   chamfer transform.
2. Menu estimates stroke radius from nearby distances. Narrow strokes get a
   shorter bevel, less grain and a shallower cut. Across stroke widths of
   4–6 pixels the nominal peak rises from 13 to 24 height units. Display
   retains its 12–27 profile.
3. A nonzero height paints a whole terrain cell. Menu averages only covered
   samples and rejects pixels below a coverage threshold that rises from
   25% for fine strokes to 50% for wide ones. Display averages over the full pixel. Add
   deterministic glyph-local grain on the final grid.
4. Use the original `scale_buf`, `smooth_buf`, `put_buf`/`put_tbuf` and
   `iregRender` for terrain lighting, shadows, masks, negative scale and hiding.
   Use the same signed scale for both faces of the button. Reducing only
   the negative scale can lift the rim above the surrounding terrain.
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
