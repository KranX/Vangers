# ACS: UTF-8, TTF and save titles

Pause and save screens use [embedded fonts](fonts.md) on indexed buffers.
ACS labels and titles are UTF-8. [UI script decoding](actint-text.md#input-boundaries)
is shared with actint and iscreen.

## Text and presentation

- Fixed buffers reserve four bytes per Unicode scalar plus cursor/NUL.
  `MaxStrLen` counts committed scalars, not bytes. Outside [IME composition](fonts.md#ime-input),
  backspace removes a scalar, Escape restores the backup, Enter removes only
  the cursor. Centering reserves a constant cursor width while blinking.
  Invalid UTF-8 and input control characters are rejected.
- Toggle state is independent of the visible ON/OFF labels, which may coincide
  or be truncated. Slot selection and `ACS_INPUT_STRING` are separate events:
  the dispatcher backs up the field when editing actually starts. Escape
  restores that field, not a label from a previously selected slot.
- `ifont` uses Display with the original fixed pitch and palette material,
  not iscreen terrain relief. `font` uses [actint](actint-text.md).
  Control cells stay bitmap. Bitmap mode converts only at presentation.
- A field records only pixels changed by its TTF ink. Before drawing a new
  label it restores those pixels if they still have the written colour and
  the target buffer and dimensions match. This covers overhang outside the
  original background sprite without clearing the whole enclosing rectangle.
  The backup is discarded on field initialization.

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
UTF-8 bytes in an old file are not autodetected. This flag does not affect
payload offsets or compression. [Diagen progress](diagen.md#saves) has a
separate version inside the payload. Compression/decompression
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

## Verification

```sh
ctest --test-dir "$build" --output-on-failure -R '^(acs_.*|loading_.*|save_text|actint_ttf|glyph_surface|compass_.*)$'
```

For a game smoke test, switch the pause toggles, cancel an edit after changing
slots, then save once without a name and once with a title identical to the
empty-slot label. Restart with a different locale and verify that only the
unnamed title changes and that both slots load. Compare TTF against bitmap at
the same logical size, including the green controls, the pause heading and the
save list. Synthetic IME events test the field, not the system candidate picker.

## Procedural ACS surface

A uniform mask loses the original FNC letters' bright edges, dark slopes and
offset body. `FontStyle::embossed` generates these from TTF coverage alone,
including fallback glyphs. Only ACS `ifont` opts in.

- `fixed_pitch` restores the ACS advance to `cell_width + spacing` per displayed
  glyph, including spaces/cursor and fallback characters. It does not stretch
  individual outlines. Both ACS sizes (20x39 and 16x31), measuring and centering
  share this layout. Other TTF roles remain proportional; bitmap icons keep their
  existing bearing/advance rules.
- Optical dilation within the TTF ink box reaches 0.2 logical pixels at 30
  output pixels per em and tapers to zero at 20. The actual em matters: a
  fallback glyph in a 20×39 fixed cell is only 20 pixels high at 1×. Expanding
  it into adjacent pixels would close narrow gaps. Before generating heights,
  apply the [same coverage lift as flat text](actint-text.md#measuring-and-painting) at half the ACS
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
- For small glyphs, only the **front coverage** gets the existing S-curve:
  `a' = a + strength*a*(1-a)*(2*a-1)`, where `a=alpha/255` and
  `strength=clamp((64-cell_height)/24,0,1)`. A second curve uses strength
  `strength*clamp((local_peak-128)/127,0,1)`, where the peak is read from the
  original 3x3 alpha neighbourhood. Thus extra edge contrast fades out where
  fine strokes have no opaque core; blindly repeating the curve weakened thin
  CJK glyphs. No alphabet, font-name or codepoint rule is used.
  Transparent/opaque values stay unchanged; partial values remain 1..254 and
  the half-coverage support is preserved. Height, lighting and body generation
  use the mask before these coverage adjustments. Large text retains ordinary
  antialiasing; other TTF roles are unaffected.
- Five logical pixels of layout padding retain the short body without changing
  advances or hit boxes. Per-field background restoration removes it on redraw without
  clipping overhanging letters or neighbouring fields.

The [material](../src/text/glyph_surface.h) shares `text/grain.h` and
`text/inside_distance.h` with iscreen, not its lighting or height profiles.
The TTF run provides its mask without a vector copy via `rasterize_cached`.
The front coverage scales the palette intensity. The dark body uses a
half-coverage cutoff. XGR presents the indexed result as part of the frame;
resizing the window does not regenerate the material.
