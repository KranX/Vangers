# example

Schema 2 example mod with the restored scripted test modes:

- `example:control_point` — "Hot Zone": hold the marker in the center.
  `control_point_marker`, `control_point_score` and `control_point_result`
  objects replicate the zone, per-player hold timer and shared result; the
  mode finishes through `result.finished`.
- `example:snake` — nine checkpoints laid out in a zig-zag (`1 2 3 / 6 5 4 /
  7 8 9`) and taken in numeric order; each client owns its `snake_progress`
  object (`expected` goes `0..8`, then `-1`).
- `example:timed_race` — four checkpoints and a shared countdown
  `race_timer`; the mode finishes when `remaining_ms` reaches zero.
- `example:snake_campaign` — short three-checkpoint campaign route.

Object callbacks, input, world queries and commands use the schema 2 live
context (`ctx.net.objects`, `ctx.world`, `ctx.events`,
`ctx.multiplayer_mode`). All presentation properties (`model`, `label`, `z`,
`scale_percent`) are declared as replicated properties so the current network
object renderer shows the same view on every client.

Validate and dump the schema with:

```text
vangers_mod validate scripts/mods/example
vangers_mod schema scripts/mods/example
```
