# Scripting security review (internal)

Status: internal review of the `--ext-types` scripting surface. This is not an
independent audit; external review and the network handshake remain open.

## 1. Scope

In scope:

- TOML content packs (`mods/<name>/mod.toml`, `content/*.toml`).
- Lua behavior modules and `vangers.*` host APIs.
- Live commands queued by scripts and applied by the C++ bridge.
- Type-aware save headers/footers and scripted-entity snapshots.
- Resource limits, error isolation and deterministic hashing.

Out of scope:

- The legacy network protocol and transport. The handshake is deferred with the
  network work.
- The base game asset decoders and the legacy `.prm` loaders beyond the
  validation added for pack data.
- Mods are trusted local content once enabled; the sandbox prevents accidental
  damage, not a determined local attacker with file-system access.

## 2. Assets and trust boundaries

| Asset | Boundary | Notes |
| --- | --- | --- |
| Pack files | local file system -> C++ parser | untrusted TOML |
| Lua modules | pack -> `ScriptEngine` | untrusted code with a restricted host |
| Save files | user file -> legacy loader + script loader | untrusted bytes |
| Type names/IDs | packs -> registry -> save/network | stable names, validated |
| Live commands | Lua -> queue -> C++ bridge | capability-gated |

## 3. Findings and mitigations

### 3.1 Content paths

- `content` and `dependencies` entries reject absolute paths, drive letters,
  `..`, backslashes, colons and NUL. Only relative paths under the pack
  directory are accepted.
- Manifest and content files are size-capped; the number of pack directories,
  list entries and definitions is capped.
- Failed packs are rolled back; a rejected pack leaves no definitions or types.
- Covered by `script_types`, `script_pack_fuzz`, `migration_gates`.

### 3.2 Lua execution

- Host calls, UI model calls, decisions and module/file calls run under the
  engine instruction budget and error hook; nested host calls keep the outer
  budget.
- An optional wall-clock budget stops expensive C-level work.
- Behavior hooks are isolated: one failing handler does not stop later handlers
  or the game.
- `vangers.types` and `vangers.worlds` are read-only tables; scripts cannot
  mutate the registry or the world graph.
- Mods still run arbitrary Lua by design; do not enable untrusted packs.

### 3.3 Live commands

- Commands are bounded by queue length, item count and name length.
- `spawn_object`/`despawn_object` require the pack `object.spawn` capability.
- Effects require `effect.spawn`; audio requires `audio`.
- Command results are per-tick and discarded on reload/save load.
- Server-side grants remain for the network phase.

### 3.4 Saves

- Ext saves append `VSH1` (sim/content hashes and pack list) and a fixed `VSP1`
  footer. The footer is validated before `uniVangLoad` mutates legacy tables.
- Strict loads reject a catalog/pack mismatch. Full-game recovery mode drops
  unknown scripted entities and accepts type-version migrations with warnings;
  it never trusts the saved numeric ids.
- `VSO2` rows carry the type version; `VSO1` rows load as version 0.
- Malformed rows, duplicate ids, out-of-range coordinates and oversized
  snapshots are rejected before the store is replaced.

### 3.5 Determinism

- Pack order is dependency-sorted and deterministic.
- New type ids are assigned from `0x10000` in canonical-name order.
- Pack work ids are assigned after the base range in canonical-name order.
- Save hashes and replay hashes are platform-independent FNV-1a values.

## 4. Residual risks

1. Mods execute arbitrary Lua with the host API; the budget limits cost, not
   intent. Treat packs as trusted local content.
2. The network handshake and server-side capability grants are not implemented.
   A malicious peer is out of scope until that work lands.
3. External independent review has not been performed.
4. Full gameplay replay/golden coverage is limited to the base catalog and
   headless runtime; rendered-world parity remains open.

## 5. Test map

| Area | Tests |
| --- | --- |
| Pack validation/limits | `script_types`, `script_pack_fuzz` |
| Lua budgets/errors | `script_behavior`, `script_perf_gate` |
| Live commands | `script_live_session`, `script_scripted_runtime` |
| Saves/migrations | `script_live_session`, `script_live_save`, `script_scripted_object` |
| Base catalog golden | `script_full_game_catalog` |
| Migration seams | `migration_gates` |
