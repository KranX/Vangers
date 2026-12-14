# timed_race

Schema 2 test mod with the `timed_race:timed_race` ("Timed Race") mode: four
checkpoints and a shared replicated countdown timer.

Replicated objects:

- `timed_race:checkpoint` — host-created checkpoints (`index` `0..3`);
- `timed_race:progress` — per-player progress (`owner` visibility);
- `timed_race:timer` — shared timer with `remaining_ms` and `limit_ms`; the
  mode finishes on `time_out` when `remaining_ms` reaches zero.

The countdown defaults to `time_limit_seconds = 180`. Object callbacks, world
queries and commands use the schema 2 live context (`ctx.net.objects`,
`ctx.world`, `ctx.events`, `ctx.multiplayer_mode`). All presentation properties
(`model`, `label`, `z`, `scale_percent`) are declared as replicated properties
so the current network object renderer shows the same view on every client.

Validate and dump the schema with:

```text
vangers_mod validate scripts/mods/timed_race
vangers_mod schema scripts/mods/timed_race
```
