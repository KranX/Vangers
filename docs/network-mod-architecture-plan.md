# Network mod architecture plan

Status: active. This plan turns the network-mod review into tracked work. It
keeps the existing server contract: the server stores, validates and relays
shared state but never runs gameplay simulation.

## Goal

C++ owns the framework: transport, entity identity, serialization, replication,
lifecycle, limits and trust boundaries. Mods own content and gameplay rules:
mode schema, checkpoints, object types, behaviour, presentation, win conditions
and authority policy.

`example:snake` is the first content example, not a C++ special case.

Rule-kind policy: C++ does not grow a separate driver for every user mode.
`checkpoint_race` and `timed_race` remain built-in reference drivers; new
gameplay kinds are Lua `scripted` modes built on replicated entities, generic
primitives (timer, score, team, areas, player queries) and bounded host hooks.
The relay still stores, validates and relays typed state without running the
rules.

## Implementation progress

Implemented in the current change:

- The mod manifest hashes the actual mod directory: sorted relative paths,
  sizes and bytes, plus the declared metadata.
- `VANGERS-ENTITIES/2` carries `content_hash` for every scripted entity type;
  the C++ and Rust aggregate hashes and comparisons include it (`/3` also
  carries the declared state schema).
- `EntityStore` deduplicates `(owner, client_seq)` creates while the entity is
  alive; the client keeps stable per-checkpoint create sequences, verifies that
  every declared checkpoint exists and throttles partial retries to 5 seconds.
- Checkpoint progress updates are retried until the relayed `expected` value
  catches up.
- `VANGERS-ENTITIES/3` carries a declared state schema per scripted type
  (`int`/`bool`/`text`, inclusive ranges, text length, required and opaque
  flags). The relay validates create/update state before storing it and
  rejects missing required, wrong-type, out-of-range and undeclared fields.
  Types without a schema keep the legacy generic limits.
- The checkpoint race state now lives in `network_game_mode_runtime.*`:
  world-enter origin calculation, stable create sequences and retry throttles,
  progress expectation, compass target, spawn ring, pass detection and the
  one-shot finish report. The network layer only supplies the entity backend;
  the world layer applies the presentation descriptor (pass effect and finish
  transition) without owning the race state.
- `[[game_modes]]` now declares the driver rules: `kind =
  "checkpoint_race"`, checkpoint/progress roles, the progress state field,
  `win_condition = "chain_complete"` and `pass_radius`. The parser validates
  them, the schema hash covers them and the runtime consumes them instead of
  hard-coded role/field names and a fixed pass radius. Presentation lives in
  `[game_modes.presentation]` (model, label, scale, start message) and the
  legacy engine entry point in `[game_modes.compat] legacy_base`; the old
  top-level `base`/model/scale keys remain compatibility aliases.
- Modes declare an authority policy: `authority = "self" | "host" | "shared"`
  plus per-role `create`/`update`/`delete` rules (`[[game_modes.authority_rules]]`).
  The policy is hashed into the mode schema and carried by
  `VANGERS-GAMECONFIG/3` as reserved typed-config fields. The relay records the
  configuring client as the host and enforces create/update/delete rights per
  role, including both the stored and the incoming role on update, without
  simulating the mode.
- When the host disconnects, the relay promotes a remaining player that is in
  a world (falling back to join order), reattaches the host role on reconnect,
  and broadcasts the new host station. Checkpoint creation now skips records
  that already exist, so a promoted host completes only the missing set instead
  of duplicating the previous host's entities.
- The live script session exposes replicated mod entities: read-only
  `vangers.net.entities(filter)`/`get`, `entity_created`/`entity_updated`/
  `entity_removed` events delivered before `pre_tick`, and bounded queued
  `create`/`update`/`delete` intents. The network bridge validates state,
  applies the same authority policy and drains the queue after the script tick.
  Entity lifecycle events also clear pending progress retries immediately
  instead of waiting for the polling tick.
- Entity visibility is declarative state: `world` (default), `owner`, `team`
  or `global`. `world` is scoped to the entity's world; `owner`, `team` and
  `global` are cross-world so progress and shared timers survive stage
  changes. The relay filters snapshots and create/update/remove packets per
  viewer, while authority checks remain separate.
- Modes may declare `[[game_modes.stages]]` with explicit worlds, per-stage
  checkpoint routes and `[[game_modes.stage_transitions]]`. The host creates
  every stage's checkpoints, progress carries a `stage` field, and the runtime
  advances the local progress record when a route completes. The compass
  reports the target world so the legacy layer routes through a passage.
- `kind = "timed_race"` is the second driver kind. The host owns a replicated
  timer entity (`timer_type`, `timer_role`, `timer_field`), updates its
  remaining time, and the mode finishes when the relayed value reaches zero.
- Host-authority entities may be created in another stage world by the host;
  owner/global entities can be updated across worlds. Self/shared roles remain
  limited to the player's world.
- The entity store keeps a deterministic mutation log: canonical create,
  update and delete events with a sequence and rolling hash. Replay rebuilds
  the live set and id generations; a divergent event stream changes the hash.
  The log is bounded: compaction folds the oldest events into a base snapshot
  and `replay_retained` rebuilds from that base plus the retained window.
- CI runs formatting and the full Rust suite, including the two-client headless
  snake acceptance test.
- Modes may declare an explicit `[[game_modes.transitions]]` table instead of
  the per-checkpoint `next` chain. Every checkpoint has one outgoing edge,
  `to = -1` ends the race, and checkpoints outside the route from 0 remain
  world objects but never become expected. The route order, pass successor and
  finish count all come from the transition table.
- Content modes no longer read or write the legacy `GloryPlaceData` array for
  compass targets, checkpoint labels, ranking tie-breaks or death respawns.
  The compass resolves the relayed chain directly; the array remains allocated
  only for legacy PASSEMBLOSS sessions.
- Unit coverage covers type content hashes, schema parsing/validation,
  idempotent creates, the live network mod manifest, the mode runtime,
  authority parsing/enforcement, the Lua entity API, transition routes,
  multi-stage/world progression, the timed-race timer and a cross-language
  aggregate hash fixture; the Rust relay suite remains green.

Still open: the generic `scripted` Lua rule kind and the remaining P2 items
(signed packs and wire-level replay).

## Current gaps

1. The networked checkpoint race driver lives in C++; mods parameterize it and
   can now observe and mutate entities from Lua, but the driver itself has no
   Lua rule hooks yet.
2. Lua sees replicated entities through `vangers.net`, but movement, combat and
   the legacy world layer still consume them in C++.
3. The legacy `GloryPlaceData` array is still allocated for the PASSEMBLOSS
   compatibility flow, but content modes resolve compass, ranking and respawn
   state from the relayed chain and never read it.

## P0 - correctness and trust

- [x] Hash actual mod files in the network mod manifest.
  - Hash the mod directory recursively: relative path, size and bytes, plus the
    existing name/entry/API/dependency metadata.
  - Sort file names, cap work to regular files, keep the existing wire fields.
  - Acceptance: changing `init.lua`, a content TOML or a Lua module changes the
    manifest content hash.
- [x] Carry the entity type content hash in the type handshake.
  - Add `content_hash` to `NetworkEntityType` and the Rust `EntityType`.
  - Extend `VANGERS-ENTITIES` (`/2`, then `/3` with the state schema) and
    include the hash in aggregate hashes.
  - Acceptance: changing a type model/behaviour with the same version rejects
    the join with a type registry mismatch.
- [x] Make entity creation idempotent.
  - Deduplicate `(owner, client_seq)` on the server while the entity lives.
  - Keep client checkpoint creation from retrying too aggressively.
  - Acceptance: a repeated create with the same sequence returns the existing
    entity and does not create a duplicate.
- [x] Retry checkpoint progress updates.
  - Keep the pending progress update; resend while the expected checkpoint has
    not advanced, then clear it when the relay record catches up.
  - Acceptance: a rejected or delayed update does not permanently stall the
    chain.
- [x] Declare an entity state schema.
  - Type records declare field names, types, ranges and required/opaque flags.
  - The server validates entity state against the sealed type schema.
  - Acceptance: a missing required field, wrong type or out-of-range value is
    rejected before it reaches a game.
  - Implemented as `[[objects.state]]` in content packs, carried by
    `VANGERS-ENTITIES/3`; an empty schema preserves the legacy generic limits.
- [x] Add integration coverage for the P0 paths.
  - C++ unit tests for manifest content hashing and entity type hashes.
  - Rust tests for idempotent create and type content mismatch.
  - [x] Two-client headless acceptance for duplicate creates, authority
    rejection and a rejected-create retry with the same client sequence.

## P1 - make mods own networked rules

- [x] Extract a `GameModeRuntime` boundary.
  - [x] Move checkpoint creation, progress, compass, spawn, pass detection and
    finished-state queries into `network_game_mode_runtime.*` with
    `WorldEnter`, `Tick`, `PassCheckpoint`, `CheckPass` and `Finished` hooks.
    `network.cpp` supplies the entity backend and keeps transport/replication.
  - [x] Move rendered effects and the race-finish presentation out of
    `hobj.cpp` into the presentation descriptor. `[game_modes.presentation.
    pass_effect]` declares the sound/light/deform burst; `[game_modes.
    presentation.finish]` declares the message and `network_end`/`stay`
    transition. `GameModeRuntime::PollFinish` reports completion once and the
    world layer only applies the descriptor.
  - [x] Add an explicit relay entity event hook instead of polling snapshots
    for progress updates. `GameModeRuntime::OnEntityChanged` consumes applied
    records and clears the pending progress retry immediately.
- [x] Add declarative rule blocks.
  - [x] `kind = "checkpoint_race"` with `checkpoint_role`, `progress_role`,
    `progress_field`, `pass_radius` and `win_condition = "chain_complete"`;
    parsed, validated, hashed and consumed by the runtime.
  - [x] Add a transition table beyond the per-checkpoint `next` chain. A
    `[[game_modes.transitions]]` entry declares `from`/`to`; every checkpoint
    has one outgoing edge, `to = -1` finishes the race, and off-route
    checkpoints stay world objects. The presentation descriptor covers pass
    effects and the finish message and action.
  - [x] Add a second driver kind: `timed_race` with a host-authority timer
    entity, a countdown relayed through the entity store and a time-expired
    finish.
  - [x] Add multi-stage/multi-world rules: `[[game_modes.stages]]` with
    explicit worlds, per-stage routes, `[[game_modes.stage_transitions]]`,
    a `stage` progress field and cross-world compass routing.
- [ ] Add a generic `scripted` rule kind.
  - C++ keeps transport, entity identity, state validation, authority,
    replication, presentation sinks and generic primitives. New rule kinds are
    Lua mods registered with `vangers.mode.register`; they run on the host,
    mutate replicated entities through the existing bounded `vangers.net`
    queue and declare roles/authority in content.
  - `checkpoint_race` and `timed_race` stay as built-in reference drivers.
  - Acceptance: a non-checkpoint mode implemented as a Lua mod with no new C++
    mode driver.
- [x] Declare authority per mode.
  - `authority = "host" | "self" | "shared"` and per-role create/update policy.
  - The server enforces the declared policy without simulating the mode.
  - Implemented as a mode schema block hashed into `mode_schema_hash`, carried
    by `VANGERS-GAMECONFIG/3` and enforced by the relay against the configuring
    host, the entity owner and the declared role. Update checks both the stored
    and the incoming role so a role rewrite cannot escape the policy.
  - On host disconnect the relay promotes a remaining in-world player and
    broadcasts `HOST_CHANGED`; a reconnect keeps the host role attached to the
    player. Leaving only the world keeps the current host.
- [x] Expose the network entity layer to Lua.
  - Read-only `vangers.net.entities(filter)` and `vangers.net.get(id)`.
  - `entity_created`/`entity_updated`/`entity_removed` events delivered before
    `pre_tick`.
  - Queued `vangers.net.create/update/delete` intents with the declared
    authority checked again by the client bridge before they reach the wire.
    The intent queue is bounded to 32 entries per tick.
- [x] Split rules from presentation.
  - Model, scale, label, the world-enter message, the pass effect and the
    finish message/transition now live in `[game_modes.presentation]`; the old
    top-level keys remain deprecated aliases. The checkpoint-race
    compass/pass/finish logic keys off the active mode, not the legacy game
    type.
- [x] Remove the legacy `base = "passembloss"` dependency for mod modes.
  - The legacy entry point is now the explicit `[game_modes.compat]
    legacy_base` adapter. `base` remains a content compatibility alias.
    Mode rules, presentation and checkpoint logic no longer read the legacy
    mode name; only the adapter selects the old engine flow.

## P2 - platform hardening

- [x] Multi-world and multi-stage modes with explicit transitions.
  - `[[game_modes.stages]]` declares per-stage worlds and routes;
    `[[game_modes.stage_transitions]]` advances on `route_complete`. The host
    creates every stage's checkpoints, progress carries `stage`, and the
    compass returns the target world so the legacy layer routes through a
    passage. Stage worlds are explicit (0..65535).
- [x] Per-entity visibility: world, owner, team or global.
  - Entity state declares `visibility = "world" | "owner" | "team" | "global"`
    and an optional `team` value. `world` is scoped to the entity's world;
    `owner`, `team` and `global` are cross-world. The relay filters snapshots
    and create/update/remove packets per viewer; a team entity without an
    explicit team uses the owner's player color. `world` remains the default.
- [x] Host migration or deterministic host replacement.
  - On a full disconnect the relay promotes the first remaining player in a
    world, otherwise the first remaining player in join order, and broadcasts
    `HOST_CHANGED`. Reconnects keep the role attached to the same player.
    Leaving only the current world intentionally keeps the host, so world
    switching does not churn authority.
- [x] Cleanup of owned entities when a player leaves.
  - On a full disconnect the relay removes only entities whose declared delete
    authority is `self`; host-authority checkpoints and shared world entities
    survive. Remaining players receive `ENTITY_REMOVED` for the cleaned
    records.
- [ ] Signed mod packs for adversarial clients.
- [x] Deterministic entity event log and replay validation.
  - Every successful create/update/delete appends a canonical event with a
    monotonic sequence and a rolling FNV hash. `EntityStore::replay` rebuilds
    the entity set and id generations from a full log, `replay_retained`
    rebuilds from the compact base plus the retained window, and `hash_events`
    detects a divergent stream. The retained window is bounded; compaction
    folds the oldest events into a base snapshot while the rolling hash still
    covers the full stream. A wire-level replay client remains future work.
- [x] Automated two-client headless acceptance in CI.
  - The Rust relay suite includes a two-client snake acceptance test and the
    repository workflow runs formatting plus `cargo test --workspace` on every
    push. GUI-level acceptance stays manual.

## Non-goals

- Running mod Lua or gameplay simulation on the relay server.
- Server-side interpolation or physics.
- Replacing the generic entity channel with mode-specific packets.
