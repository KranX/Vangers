# UVS display names and compass captions

## Identities are not translations

UVS `name`, `uvsGetNameByID`, tabutask numeric ranges, first-character Diagen
lookup tags, passenger comparisons, world/resource paths and compass `Name`
remain opaque game identifiers. In particular, do not replace `NameFrom` or
`NameTo` with a translated town name: their first bytes select inventory dialogue.
Identical captions must not merge targets or change the selected destination.

Each compass target now owns an opaque `key` separately from its owned UTF-8
`aciName`. `GetCompasTarget` returns the borrowed **key**, not the caption.
`fncMenuItem::compass_id` carries that key through selection, refresh, clone and
removal. An empty menu key means OFF; the translated word OFF is not an action ID.
Deleting the selected destination clears it by identity, even while another row
is hovered. UI labels never enter route/quest lookup.

Keys retain the original semantic deduplication groups: static and artifact
caption-role IDs, task role plus numeric task index, and a checkpoint role. Thus
this does not add a new target for every physical artefact or change target order.
Network phantom targets retain name-based grouping. Their captions already
contain UTF-8; [the connection](chat-player-utf8.md) handles legacy CP866.

## UTF-8 display boundaries

- [Catalog](localization-packages.md) keys `compass.*` hold display captions.
  World targets share one language-independent switch. Sensor names and
  passage tags such as `ArmorUpdate1` and `F2G` are not translated.
- `aciGetLocationNameUtf8` resolves an opaque UVS lookup through the existing
  location's UTF-8 `nameID2`. Unknown legacy/mod lookup names retain their explicit
  CP866 display fallback; there is no encoding guessing. New display fields use
  the existing script `utf8_text` / catalog contract directly.
- Teleport, item and successful-tabutask captions use the display name
  (e.g. Подиш rather than the Podish lookup tag). The task and reward
  remain unchanged.

`uvs.task_complete` is a whole template with `{location}` and `{reward}`, each
required exactly once. A translation can reorder them; inserted values are data,
not recursively executed templates. Invalid/missing/duplicate fields fail at
catalog loading. The task caption uses the existing single-integer formatter
(`%d`), so its number can also move. This is a narrow notification formatter, not
a new general text engine; old item-format contracts are unchanged.

Catalog compass captions must be single-line (including Unicode line/paragraph
separators). Oversized captions produce a key/width diagnostic at menu creation;
the model is not truncated. The fixed menu does not scroll or shrink text to fit.

## Tests and visual QA

The compass tests include identical Japanese captions for several destinations
and OFF. Check that selection, cloning and removal use the key, even when the
hovered row differs from the active target. For [visual checks](fonts.md#visual-checks),
compare RU/EN in both modes and synthetic Japanese captions in TTF.
A GDB preset may exit the initial escave using the existing `aciExitShop` routine,
then open the real target submenu via existing menu methods. Label those frames
as an engine/UI preset, not evidence of physical driving, arrival, teleport use,
network interoperability or IME input. Original private assets/saves must not be
changed. No rendering parameters are modified for captures.

World backgrounds vary with time and random state. Compare captions, centering
and panel geometry rather than requiring byte-identical gameplay frames.
