# Diagen: dialogue resources, identity and saves

Russian is the reference for structure and meaning. The offline compiler
inserts UTF-8 TOML fields into one tokenized scenario. See the
[authoring and rebuild instructions](../data/data/README.md) and
[English audit, including #725](diagen-english-audit.md). Translate strings,
not question IDs, order, links, commands or action codes.

## Archive and text boundaries

- The game reads `diagen.text` / `diagen_eng.text` or the [package's](localization-packages.md)
  `diagen` resource. `DU` means UTF-8. Historical `DG` is decoded once from
  CP1251, even for EN (the shared room table contains Cyrillic). Preserve
  embedded NUL separators; undefined CP1251 byte `0x98` becomes U+FFFD.
- After the signature: entry count (`int32`), then per entry name byte length
  (`uint8`), NUL-terminated name, payload byte length (`int32`) and NUL-separated
  tokens. `Parser` handles legacy compression/encryption. `FileBox` validates
  signature, count, bounds, token termination and UTF-8. Empty question files
  can have zero-length payloads; negative lengths are invalid.
- `DIAGEN_TEST` writes `DU` to `diagen_new.text`. A first-line `utf8_text` marks
  single-language source; unmarked historical input uses CP1251 and bilingual
  filtering. Room/world/cycle labels are distinct from lookup names.
- ASCII grammar (`[]`, `{}`, `$()` and commands) is independent of encoding.
  Substitution uses a per-molecule `std::string` so a replacement may expand.
  Getters return borrowed UTF-8. A handled phrase lives until the next handled
  phrase on that molecule or dispatcher destruction. Resource-backed strings
  and borrowed token buffers live with the dispatcher.
- Inventory/Threall messages use `aciPrepareTextUtf8` and final screens use
  `aciScreenText::alloc_utf8`. Legacy `aciPrepareText` and `alloc` take CP866;
  [actint](actint-text.md) converts only for bitmap presentation.

## Question and choice IDs

In the compiled token stream, `[#topic.mechos]` precedes the localized
header, for example `[мехос:B]`. Mood suffixes `:G` / `:B` belong to the
second header, not the ID. IDs must be 1–32767 printable ASCII bytes,
excluding `#[]{}:`, and unique **within a room**. `variant/` is reserved. A link such as
`{#topic.mechos}` can open that topic in several rooms with different answers.
Unknown links and duplicate or invalid IDs fail at load time.

`dgQuery::id` is independent of `subj`. Resolve links to `dgAtom::question_ids`
once after loading all rooms. Visibility, selection and progress use IDs.
`fncMenuItem` owns `dialogue_id`; `aciAskQuestion` calls `getAnswerById`.
Two identical labels can therefore select different answers. `fnc_code` retains
its menu meaning. The text-based `getAnswer` is for the legacy debug console.

A choice uses `variant/<index>` within its active atom, not a persistent ID.
The atom associates each label/comment with an action code. Invalid choices
neither consume a choice nor send events. Pending selection is not saved.

`src/uvs/legacy_topics.inc` freezes historical RU/EN headers and canonical IDs.
Do not translate these aliases. Unknown old mod topics use `legacy/<EN header>`.
In mixed archives only legacy topics accept links by active-language label.
Explicit-only archives reject unkeyed links. Empty legacy question sets ignore
unresolvable old labels; unknown explicit IDs still fail. The old English
article no longer splits `topic.creature_soup`.

## Saves

The nested Diagen version is **5**. Each visible question stores its stable
ID and answer-progress index. Room/molecule keys and grid layout are unchanged:
grid progress is keyed by molecule name, not cell index. Old executables need
their original resources and need not read v5 saves. For the outer save header
see [ACS](acs-ttf.md#save-compatibility).

Versions 2/3 (CP1251 labels) and 4 (UTF-8 labels) load in either language.
Import per room, preferring historical headers and frozen aliases over current
display labels so a new translation cannot steal progress. Ambiguous fallback
labels, missing v5 IDs and negative answer indices fail. String reads validate
length (signed short, at most 32767 bytes), terminators and UTF-8 where flagged.

Historical English split 18 Russian answers into multiple progress slots.
`legacy_answer_indices.inc` maps old EN v2–4 fragments to canonical indices;
Russian indices already match. Known legacy EN answer arrays are joined once
on input, with strings owned by the question. Both old ZeePa `Chomper` fragments
map to answer 0: simply clamping would unlock later replies too early.
Explicit resources and v5 bypass this mapping. For incomplete custom resources
the display index is bounded without discarding the actual saved progress.

## Verification

```sh
ctest --test-dir "$build" --output-on-failure -R 'diagen|localization_japanese_pilot|actint_menu'
```

Rebuild and compare shipped archives byte for byte. Keep historical fixtures
immutable. The RU reference allows two choice-markup fixes (Lampasso and
Ogorod), two wording fixes (P19 in #720 and VigBoo in #725), and one ACCESS
correction: Podish's `Cirt Story Add` requires the same progress as `Cirt Story`
as well as a missing Glorx key. Keep the two progress checks in sync.
The continuation can already be `WAITING` in a save, so check progress in
ACCESS, not just in the grid layout. Diagen evaluates AND/OR left to right
and does not support nested parentheses.

EN structure must match RU; reviewed EN wording changes are checked separately.
Load old saves in both languages, save again as v5 and switch back. For
[visual checks](fonts.md#visual-checks) open the question menu, ask a question
and compare rare choices in both rendering modes.
