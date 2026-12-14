# control_point

Schema 2 test mod with the `control_point:control_point` ("Control Point" /
"Hot Zone") mode: hold the marker in the center for `hold_ms`.

Replicated objects:

- `control_point:marker` — the visible zone in the world center;
- `control_point:score` — per-player hold timer (`owner` visibility);
- `control_point:result` — shared finish record with `winner_station`;
  the mode finishes through `result.finished`.

Object callbacks, world queries and commands use the schema 2 live context
(`ctx.net.objects`, `ctx.world`, `ctx.events`, `ctx.multiplayer_mode`). All
presentation properties (`model`, `label`, `z`, `scale_percent`) are declared
as replicated properties so the current network object renderer shows the same
view on every client.

Validate and dump the schema with:

```text
vangers_mod validate scripts/mods/control_point
vangers_mod schema scripts/mods/control_point
```
