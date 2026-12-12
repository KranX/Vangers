# `example` mod

Content-only example used by the modded multiplayer acceptance path.

- `content/types.toml` declares the `example:snake` game mode and its
  `example:snake_checkpoint` object type.
- The mode is Passembloss-like but uses a compact 3×3 layout:
  `0 → 1 → 2 → 5 → 4 → 3 → 6 → 7 → 8`.
- `spawn_radius`/`spawn_ring_slots` describe the circular spawn ring around the
  checkpoint cluster.

Launch the game with `VANGERS_GAME_MODE=example:snake` to create or join this
mode. The in-game mode selection UI is still a separate follow-up; the mod's
content schema is what the server stores and all clients verify.
