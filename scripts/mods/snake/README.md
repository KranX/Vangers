# snake

Schema 2 test mod with the `snake:snake` ("Snake") checkpoint-race mode:
nine checkpoints laid out in a zig-zag (`1 2 3 / 6 5 4 / 7 8 9`) and taken in
numeric order.

Replicated objects:

- `snake:checkpoint` — host-created checkpoints (`index` `0..8`, label
  `1..9`);
- `snake:progress` — per-player progress (`owner` visibility); `expected`
  goes `0..8` and then `-1` when the chain is complete.

Each client owns its progress object, gets a spawn-ring position and follows
the compass to the next checkpoint. The mode finishes on
`chain_complete`.

Object callbacks, world queries and commands use the schema 2 live context
(`ctx.net.objects`, `ctx.world`, `ctx.events`, `ctx.multiplayer_mode`). All
presentation properties (`model`, `label`, `z`, `scale_percent`) are declared
as replicated properties so the current network object renderer shows the same
view on every client.

Validate and dump the schema with:

```text
vangers_mod validate scripts/mods/snake
vangers_mod schema scripts/mods/snake
```
