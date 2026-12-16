# Text rendering and font coverage

Build with SDL3_ttf 3.2+ and HarfBuzz (also required for bitmap mode;
see [INSTALL](../INSTALL)). The fonts are embedded and TTF is enabled by
default. To switch back to the original bitmap fonts, edit the existing
`[video]` table in `settings.toml` and restart:

```toml
[video]
ttf_text = false
```

This switch affects presentation, not resource, save
or network encodings. [Shop descriptions](item-descriptions.md) always use TTF.
The game renders at logical resolution. XGR presents the indexed frame, not
a separate text overlay. SDL scales the finished image to the window: enlarged
text can look softer, but resizing alone cannot change line breaks or hit boxes.

## Faces and fallback

- [Actint](actint-text.md) uses Text; [iscreen](iscreen-ttf.md) generates
  terrain heights from Menu and Display; [ACS](acs-ttf.md) uses Display for
  embossed labels. Control icons retain their original bitmaps.
- For each glyph try the chosen Vangers face, embedded **Noto Sans JP Medium**,
  then `?`. Warn once per missing scalar; never change the stored UTF-8.
  Selection and relief depend on glyphs and styles, not language.
- The Vangers faces cover Latin with European accents and Cyrillic. Menu also
  includes hand-drawn Kiba outlines for Japanese menu labels. See
  [font sources and construction](../data/resource/actint/fonts/README.md).
  Noto covers kana, common kanji and punctuation, not every ideograph or emoji.
  Medium keeps small strokes visible. Its square em is 84% of the line cell
  height, capped at the cell width for fixed pitch. The shared fallback is
  opened lazily; metrics and drawing use separate handles.
- Distribute the OFL and Unicode notices with the locale catalogs.

## Unicode boundaries

HarfBuzz's default Unicode functions provide canonical pairs and mark categories
(Mn, Mc, Me) independently of SDL3_ttf shaping support. Measurement and drawing
compose adjacent pairs such as `e` + acute or kana + dakuten **for display only**.
This is not full NFC, grapheme editing, OpenType shaping or bidi. Editing counts
Unicode scalars.

[Horizontal layout](text-flow.md) avoids opening brackets at line ends and
closing punctuation, small kana, iteration/prolonged sound marks and half-width
dakuten at line starts. Folding Japanese lines adds no ASCII space. Combining
marks stay attached. This is a subset of [Japanese layout rules](https://www.w3.org/TR/jlreq/),
not full JIS X 4051/UAX #14, vertical writing or ruby.

## IME input

Save titles, player names and chat show the uncommitted reading underlined,
with a thicker line under the active conversion segment. SDL positions the
system candidate picker at the caret. Only committed text counts against the
field limit or replaces a chat selection.

To check Japanese input, keep TTF enabled (the default) and use a Japanese system IME. Type `にほん`,
use Space to select `日本` and press Enter. The field should still be open.
Press Enter again to finish or send. Also check cancellation and resize the
window during conversion: the candidate picker should follow the caret.

## Check a translation

From the repository root, with `build` set to an external build directory:

```sh
"$build/src/vangers_font_check" data/locales ja
"$build/src/vangers_font_check" data/locales ja --text data/locales/ja/prehist.txt
"$build/src/vangers_font_check" data/locales ja --dialogue data/data/ja/Podish.query.toml
ctest --test-dir "$build" --output-on-failure -R 'font_|glyph_surface|actint_ttf|iscreen_relief|acs_render'
```

The checker inspects the resolved catalog and optional UTF-8 file or dialogue
table in all three roles. It reports the locale, key/file, role and missing
scalar. Exit 0 means covered, 1 missing glyphs, 2 invalid input or package
(including a missing manifest or NUL in plain text). English fallback can
pass this check; it does not prove completeness, fit or correct meaning.

## Visual checks

Use separate copies of the complete data, with [rebuilt interface scripts](localization-packages.md#контракт-исходников-и-сборка-ресурсов)
and separate saves. Compare RU/EN bitmap and TTF at identical logical sizes
(640×480 and 800×600), then check the [Japanese translation](japanese-localization-pilot.md)
in TTF. Recheck palette fades, cursor restoration and overlap in a scaled
Full HD or 4K window. See each renderer's page for specific scenes.
Distinguish software captures, synthetic events and debugger previews from
physical input, IME, GPU/HiDPI tests and campaign progression.
