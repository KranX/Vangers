# `example` mod

Example content and Lua rules used by the modded multiplayer acceptance path.

## Scripted rule kind: `example:hot_zone`

`hot_zone.lua` registers a non-checkpoint mode with
`vangers.mode.register("example:hot_zone", handlers)`. The C++ runtime does not
ship a driver for it: the host runs `on_start` / `on_host_start` / `on_tick` /
`on_finish`, while every durable value is a replicated entity:

- `example:hot_zone_zone` is a host-authority, `global`-visibility zone;
- `example:hot_zone_score` is a self-authority, `global`-visibility per-player
  hold timer (the host can read every player's entity);
- `example:hot_zone_result` is a host-authority result record.

The mode scores while the local player stays inside the 500-unit zone, keeps a
local accumulator so a slow relay echo cannot reset the timer, mirrors it to the
replicated score at most twice per second, keeps the compass on the visible zone
entity and shows `Hot zone: elapsed / target s` through `vangers.mode.message`.
Every client scans the replicated scores and finalizes the shared result as soon
as any score reaches `target_ms`; the result stores the winning station ID, and
clients show `you won` or `station N won` for 2.5 seconds before the finish
transition. Shared result updates let a surviving client finish the match when
the host process has stopped ticking. The zone defaults to `(1500, map_size_y -
1000)`, away from the map edge. Leaving the zone does not erase the accumulated
hold time. `zone_y = -1` places the zone
`zone_margin` (1000) units above the world's lower border; an explicit
`zone_y` overrides it. A new host resumes from the replicated
zone/score/result records instead of replaying history.

## Checkpoint example

- `content/types.toml` declares the `example:snake` game mode and its
  `example:snake_checkpoint` object type. The mode declares
  `kind = "checkpoint_race"` rules (roles, progress field, pass radius and
  chain-complete win). The type declares a replicated state schema (`mode`,
  `role`, checkpoint index/next/origin/z/scale, label, model, expected); the
  relay validates create/update state against it.
- Checkpoints are numbered `1..9` and laid out as a zig-zag:

  ```text
  1 2 3
  6 5 4
  7 8 9
  ```

  They must be taken in numeric order `1 → 2 → … → 9`; the next link in
  `types.toml` therefore follows the visible numbering.
- `spawn_radius`/`spawn_ring_slots` describe the circular spawn ring around the
  checkpoint cluster. When the local player unit enters the checkpoint world,
  `addVanger` asks the mode for the slot position before normal track placement.
- `[game_modes.presentation]` owns the checkpoint model (`Teleport`), label
  prefix, scale and the world-enter message. `checkpoint_scale_percent` enlarges
  the model without changing its collision radius or the relay records.
- On world entry the client shows the presentation `start_message`:
  `This is snake game. Grab checkpoints as zig-zag`.
- `[game_modes.compat] legacy_base = "passembloss"` is an explicit adapter to
  the legacy engine flow. Mode rules do not depend on the legacy mode name.

The mode appears automatically under **Select Game → Snake** on the server
configuration screen; the list is built from every registered `[[game_modes]]`
entry, paginates with `More...`, and does not replace the base modes. Clients
that create a game keep the selected mode for the typed game config.

`VANGERS_GAME_MODE=example:snake` remains available as a headless/testing
fallback. All clients still verify the mode schema, checkpoint layout and
`mode_schema_hash` before entering the world.
