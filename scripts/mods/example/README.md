# `example` mod

Content-only example used by the modded multiplayer acceptance path.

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
