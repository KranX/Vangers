# ACS: UTF-8, TTF and save titles

The pause and save screens use the existing `video.ttf_text` setting (default
false, restart required), embedded fonts and XGR native text layer. See
[font coverage and fallback](font-language-coverage.md) for supported scripts.

## Text and presentation

- ACS strings are UTF-8, including localized toggle/slot labels and loaded save
  titles. Old source/SCB display strings decode from CP866 once at construction.
- A bare `utf8_text` directive selects validated UTF-8 for subsequent display
  strings, including includes. Its opcode is appended; old opcode numbers and
  binary scripts are unchanged. Filenames, IDs and commands are not display text.
- Fixed buffers reserve four bytes per Unicode scalar plus cursor/NUL.
  `MaxStrLen` counts scalars, not bytes. Full SDL text events are handled;
  backspace removes a scalar, Escape restores the backup, Enter removes only
  the cursor. Centering reserves a constant cursor width while blinking.
  Invalid UTF-8 and input control characters are rejected.
- Toggle state is independent of the visible ON/OFF labels, which may coincide
  or be truncated. Slot selection and `ACS_INPUT_STRING` are separate events:
  the dispatcher backs up the field when editing actually starts. Escape
  restores that field, not a label from a previously selected slot.
- `ifont` uses the existing Display TTF at the ACS cell dimensions (20x39/16x31).
  Its fixed cell pitch is preserved instead of using proportional TTF advances.
  ACS uses palette ranges, NOT iscreen height-map relief. Its TTF material now
  reproduces a raised face, projected dark body and grain from the
  glyph mask (see below). Colour states and centered alignment share the same layout. Control/icon cells stay bitmap.
  `font` fields reuse the existing actint UTF-8/TTF entry points.
- Bitmap mode encodes at presentation only and retains the existing drawing
  algorithm. Missing TTF glyphs affect presentation, never stored text.
- Background capture/restoration uses the existing XGR/native layer transport.
  Rectangle erasure also clears native text coverage, preventing stale overlays.
  Each field retires its own previous native draw before repainting. This removes
  layout padding/overhang outside the restored background without clipping glyphs
  or erasing neighbouring text. Weak handles do not extend font/run lifetimes.
  This change does not replace decorative images or text baked into images.

Editing operates on Unicode scalars, not grapheme clusters. It does not
implement shaping, bidirectional layout or IME composition.

## Save compatibility

The new game reads both old and new saves. **Opening new saves in older game
versions is not supported.** In particular, old fixed-size title buffers were not
UTF-8-aware.

The existing four-byte packed header retains its layout:

- bits 0..7: name byte length;
- bits 16..23: description byte length;
- bit 24: existing payload-compression flag;
- bit 25 (`0x02000000`): new explicit UTF-8 flag for BOTH text fields.

New manual saves and autosaves write validated UTF-8 names and location/time
labels with bit 25 set. Files without this flag are decoded as CP866; valid-looking
UTF-8 bytes in an old file are not autodetected. The gameplay payload, its offset
calculation and compression format do not change. Compression/decompression
preserve the encoding flag. Unaligned packed-size accesses in those routines
now use byte copies rather than undefined typed accesses.

The existing 255-byte limit per metadata field remains and is checked before the
destination is opened, not enforced by truncation. Shipped editable save titles
allow 15 scalars (at most 60 UTF-8 bytes). New resources must respect these header
limits. ACS and the main-menu load screen share one bounded header reader;
truncated headers and malformed flagged UTF-8 are rejected instead of overflowing
UI buffers or guessing another encoding. No sidecar or trailing metadata block
is used.

An unnamed manual save (empty or ASCII spaces only) has a zero-length title.
Both menus display the current translation of `actint.aciSTR_UNNAMED_SAVE` for
that slot. Missing or unreadable slots use the screen's empty-slot label. Nonempty
titles are literal, even when they match either label. This preserves old names
across locale changes without guessing whether a name was generated.

## Tests

Production-linked tests cover source/SCB parsing of old and explicit UTF-8
resources, includes and contextual invalid-resource errors; both field editing
and full four-byte input at limits 0/1/20/511; toggle strings; aliased copies;
bitmap width/centered pixel parity; native-layer output and palette range;
Unicode metadata round trips and real compression/decompression cycles with
unchanged gameplay bytes. Header tests include legacy/explicit encoding,
255-byte boundaries, missing/truncated files, embedded NUL and malformed UTF-8.

Successful paths retain ASan/UBSan and leak checks. The deliberately fatal parser
subprocess disables leak-at-exit reporting, following the existing parser-test
convention; production error diagnostics and exit status are still required.

Run the focused checks after building with `BUILD_TESTING=ON`:

```sh
ctest --test-dir <build> --output-on-failure -R '^(acs_.*|loading_.*|save_text|actint_ttf|glyph_surface|compass_.*)$'
```

For a game smoke test, switch the pause toggles, cancel an edit after changing
slots, then save once without a name and once with a title identical to the
empty-slot label. Restart with a different locale and verify that only the
unnamed title changes and that both slots load. Compare TTF against bitmap at
the same logical size, including the green controls, the pause heading and the
save list. Software-renderer captures do not exercise GPU output or IME input.

## Procedural ACS surface

The original FNC letters contain varying palette levels, not a uniform silhouette:
bright edges, darker faces and a small dark offset. Filling the TTF mask with the
maximum ramp level flattened this material. `FontStyle::embossed` is opt-in and
is enabled for ACS `ifont` only; bitmap mode, icons, ordinary actint text and the
iscreen terrain/relief renderer retain their existing presentation.

### Layout and material

- `fixed_pitch` restores the ACS advance to `cell_width + spacing` per Unicode
  scalar, including spaces/cursor and fallback characters. It does not stretch
  individual outlines. Both ACS sizes (20x39 and 16x31), measuring and centering
  share this layout. Other TTF roles remain proportional; bitmap icons keep their
  existing bearing/advance rules.
- Optical dilation within the TTF ink box reaches 0.2 logical pixels at 30
  output pixels per em and tapers to zero at 20. The actual em matters: a
  fallback glyph in a 20×39 fixed cell is only 20 pixels high at 1×. Expanding
  it into adjacent pixels would close narrow gaps. Before generating heights,
  apply the [same coverage lift as flat text](actint-ttf.md) at half the ACS
  edge contrast strength. This updates the returned glyph surface, never the
  font asset or SDL_ttf's glyph cache.
- The shared two-pass chamfer transform has an opt-in fractional-coverage seed.
  Partial pixels start at `alpha/255`; opaque pixels start at their distance to
  the image boundary. The existing two sweeps propagate fractional edge distances
  into solid neighbours too. Default thresholded seeding is unchanged for iscreen.
  This is an antialias-aware edge approximation, not an exact signed-distance field.
  ACS uses a one-logical-pixel linear bevel:
  `min(1, distance/min(scale_x,scale_y))`.
- Height is multiplied by `1 + 0.1 * smooth_grain(x/scale_x,y/scale_y)`.
  With depth 4 this is absolute grain amplitude 0.4. Shading darkens
  away-facing slopes without brightening the flat face.
- Central height differences at +/-0.5 logical pixels, multiplied by 4, give the
  surface slopes. Light is normalized `(-1,-0.1,0.45)`. A fixed half-vector
  highlight has exponent 16 (four squarings). Tone is
  `clamp(round(6 + 10.8*clamp(height,0,1) + 12.96*max(0,N.L)
  + 12*max(0,N.H)^16 - 12.96*shade),2,31)` before the existing palette shift,
  where `shade=clamp(flat_incidence-N.L,0,1)` and
  `flat_incidence=0.45/length(light)`. Flat faces and slopes with at least that
  incidence keep their old brightness. Less-lit slopes darken inside the glyph
  instead of extending the silhouette. This is a stylized contrast treatment,
  not a physically traced self-shadow or a general material engine.
- Sixteen bounded height samples project a dark body down-left, with offsets
  `(3.25*z,-1.25*z)` in logical pixels and a 0.125-height-unit transition.
  Tone 2 and the 15% opacity boost are retained. Coverage comes from the height
  intersection, not a second multiplication by source alpha. This is a stylized
  oblique extrusion, **not** a physically traced cast shadow towards the light.
  An exact early rejection skips rays entirely outside bilinear field support;
  full occlusion also exits early. No extra cache or language-specific rule is used.
- For small native glyphs, only the **front coverage** gets the existing S-curve:
  `a' = a + strength*a*(1-a)*(2*a-1)`, where `a=alpha/255` and
  `strength=clamp((64-native_cell_height)/24,0,1)`. A second curve uses strength
  `strength*clamp((local_peak-128)/127,0,1)`, where the peak is read from the
  original 3x3 alpha neighbourhood. Thus extra edge contrast fades out where
  fine strokes have no opaque core; blindly repeating the curve weakened thin
  CJK glyphs. No alphabet, font-name or codepoint rule is used.
  Transparent/opaque values stay unchanged; partial values remain 1..254 and
  the half-coverage support is preserved. Height, lighting and body generation
  use the mask before these coverage adjustments. Large text retains ordinary
  antialiasing; other TTF roles are unaffected.
- Five logical pixels of layout padding retain the short body without changing
  advances or hit boxes. Per-field image replacement removes it on redraw without
  clipping overhanging letters or neighbouring fields.

The small noise and distance helpers are shared with iscreen in `text/grain.h`
and `text/inside_distance.h`; its material constants and arithmetic are unchanged.
The surface is generated from the TTF mask alone, including fallback glyphs.
No original letter pixels or per-alphabet height maps are used.

### Cost and lifetime

Each immutable text run caches its most recent native-size raster. The XGR
layer reads it through `rasterize_cached` without copying the pixel vector.
Palette indices resolve at presentation, so fades do not require regenerating
the material. A new run or a size change still pays the rasterization cost.
