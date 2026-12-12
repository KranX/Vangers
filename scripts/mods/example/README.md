# `example` mod

Content-only example used by the modded multiplayer acceptance path.

- `content/types.toml` declares the `example:snake` game mode and its
  `example:snake_checkpoint` object type.
- The mode is Passembloss-like but uses a compact 3×3 layout:
  `0 → 1 → 2 → 5 → 4 → 3 → 6 → 7 → 8`.
- `spawn_radius`/`spawn_ring_slots` describe the circular spawn ring around the
  checkpoint cluster. When the local player unit enters the checkpoint world,
  `addVanger` asks the mode for the slot position before normal track placement.

The mode appears automatically under **Select Game → Snake** on the server
configuration screen; the list is built from every registered `[[game_modes]]`
entry, paginates with `More...`, and does not replace the base modes. Clients
that create a game keep the selected mode for the typed game config.

`VANGERS_GAME_MODE=example:snake` remains available as a headless/testing
fallback. All clients still verify the mode schema, checkpoint layout and
`mode_schema_hash` before entering the world.
