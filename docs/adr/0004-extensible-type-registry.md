# ADR 0004: Extensible type registry and read-only type catalog

- Status: accepted; implementation update 2026-12-09: ext types are now enabled
  by default, and `--ext-types=off` restores the opt-in behavior described below.
- Date: 2026-12-09
- Context: [extensible-type plan](../scripting/spec/extensibility.md), [checklist](../scripting/spec/checklist.md)
- Related: [ADR 0001](0001-scripting-runtime.md), [ADR 0002](0002-preserve-legacy-behavior.md)

## Context

The runtime still has closed C++ type catalogs for objects, effects, bullets,
sensors, engines, worlds, towns, passages, bunches, mechs, items, devices,
tabutasks, music, sounds and messages. Lua can validate gameplay rules and
mod-defined item records, but it cannot describe a new runtime type or inspect
the sealed base catalog.

The EXT plan proposes a startup-built registry, C++ drivers and bounded Lua
behavior hooks. The full plan is roughly 33 developer-weeks. This ADR covers
the first, non-behavioral slice: the registry and the read-only query surface.

## Decision

1. Add `vangers::script::TypeRegistry` as a metadata registry with canonical
   names, stable legacy ids, deterministic runtime ids and deterministic
   sim/content hashes.
2. Build the base catalog from the already loaded `GameData`; legacy loaders
   remain the source of truth. The first catalog covers items, mechs, worlds,
   towns, passages and bunches.
3. Publish a read-only `vangers.types` API in live and headless sessions. The
   API is opt-in through `--ext-types=on` / `VANGERS_EXT_TYPES=on`; the default
   remains off until the EXT phases are accepted.
4. Do not register new runtime types yet. Content packs, scripted drivers,
   behavior hooks, persistence and network type hashes remain later phases.
5. Keep the base game byte-identical with `--ext-types=off`: the catalog is
   metadata only and the legacy loaders, dispatchers and renderers do not
   consult it.

## Consequences

- `EXT-01` stays partial until the remaining base categories (effects, bullets,
  models, music, sounds, tabutasks) have adapters.
- `EXT-02` is implemented: C++ TOML packs under `mods/*/mod.toml` and Lua
  `vangers.content.register` type sections register startup types with
  dependency ordering, `capabilities` validation and per-pack rollback; full
  fuzzing and driver-field cross-reference checks are tracked by `EXT-11` and
  `EXT-05`/`EXT-06`.
- `EXT-03` is implemented for the current base catalog.
- Save/network compatibility and dynamic worlds are intentionally out of scope
  for this decision.
- The registry can grow without changing the legacy numeric ids; new ids are
  assigned from `0x10000` in sorted canonical-name order.
