# Dialogue sources

One scenario, many translations. Russian is the reference for structure and meaning.
Only the **offline** compiler combines them. The game still reads the same UTF-8
`DU` archives, under the same logical `data/<name>` entry names.

- `*.dil` and `room.lst`: shared conditions, actions, lookup names and room metadata
  (historical CP1251). Do not translate.
- `scenario/*.query` and `scenario/*.text`: shared UTF-8 Diagen script, including
  question IDs, order of answers and links, moods, choices, action codes and
  required variables. The first line is `utf8_text`.
- `<locale>/<name>.query.toml` and `<locale>/<name>.text.toml`: UTF-8 strings
  only. Keep the quoted keys stable. Order does not matter.

For example, in `scenario/Spobs.query`:

```text
utf8_text
@l10n:prefix @l10n:postfix
[#topic.mechos] [@l10n:topic.mechos.title] @l10n:topic.mechos.0
```

In `en/Spobs.query.toml`:

```toml
[dialogue]
"prefix" = "What is"
"postfix" = "counselor?"
"topic.mechos.title" = "mechos"
"topic.mechos.0" = "Mechos..."
```

Each `@l10n:key` consumes one field. A suffix like `:B` in a title belongs to
the script, not to the translated title. Keep `@? 2 6 0` and its label/comment
pair for each action in the script. Slots are named explicitly, not matched
by line number. Inserting a reply does not require renaming other keys.
For substitutions, declare each name once in a quoted script field, e.g.
`"@l10n:good_cirt_delivery.1 $(Cirt Delivery)"`. The translation must use
the same names but may move or repeat them. Escape intentional line breaks
as `\r\n` or `\n` in TOML. Text is inserted **after** tokenization.

RU and EN must each be complete. Other locales may supply just the keys they
translate; absent files and keys fall back to EN with diagnostics. Unknown,
empty or invalid entries are errors. See `ja/` for a complete example. To build
a third language, stage the common files, `scenario/`, `en/` and the new
locale directory under `data/`, then run `diagen_source_test pack <locale>`.
Do not copy the scenario into each locale. Historical flat and per-language
script inputs remain supported when the scenario directory is absent.

## Rebuilding archives

Configure an **external** build with `BUILD_TESTING=ON`, then build
`diagen_source_test`. From the repository root, generate reviewed outputs without
writing into the source tree:

```sh
mkdir -p "$HOME/tmp"
OUT=$(mktemp -d "$HOME/tmp/vangers-diagen-XXXXXXXX")
cmake \
  -DSOURCE_PARSER=/absolute/build/src/diagen_source_test \
  -DSOURCE_ROOT="$PWD/data/data" \
  -DARCHIVE_ROOT="$PWD/data" \
  -DTEST_ROOT="$OUT" \
  -DVERIFY_ARCHIVES=OFF \
  -P tests/diagen_shipped_roundtrip.cmake
```

After reviewing the change, copy `$OUT/ru/diagen_new.text` to `data/diagen.text`
and `$OUT/en/diagen_new.text` to `data/diagen_eng.text`. When English changes,
also [rebuild the Japanese archive](../../docs/japanese-localization-pilot.md)
to refresh its fallback text. Run:

```sh
cmake --build /absolute/build
ctest --test-dir /absolute/build --output-on-failure -R 'diagen|localization_japanese_pilot'
```

`diagen_shipped_roundtrip` recompiles both locales and requires byte-identical
archives, so an edit cannot silently leave a stale packaged resource. The
shipped-runtime tests compare Russian with the immutable historical corpus plus
the two choice-markup fixes, the P19 typo (#720), the VigBoo correction (#725)
and the Podish `Cirt Story Add` access fix.
English structure must match Russian; wording is checked separately, including
T1–T34, O3 and the terminology update. See [the audit](../../docs/diagen-english-audit.md).
New translations need an explicit update to the wording expectation, never a
rewrite of historical compatibility fixtures.
