# snake_campaign

Schema 2 test mod with the `snake_campaign:snake_campaign` ("Snake Campaign")
mode: a short three-checkpoint campaign route.

Replicated objects:

- `snake_campaign:checkpoint` — host-created checkpoints (`index` `0..2`);
- `snake_campaign:progress` — per-player progress (`owner` visibility);
  `expected` goes `0..2` and then `-1` when the route is complete.

The route defaults to `checkpoints_number = 3`. Object callbacks, world queries
and commands use the schema 2 live context (`ctx.net.objects`, `ctx.world`,
`ctx.events`, `ctx.multiplayer_mode`). All presentation properties (`model`,
`label`, `z`, `scale_percent`) are declared as replicated properties so the
current network object renderer shows the same view on every client.

Validate and dump the schema with:

```text
vangers_mod validate scripts/mods/snake_campaign
vangers_mod schema scripts/mods/snake_campaign
```
