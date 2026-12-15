# bzone_beacon

Schema 2 teleport-beacon side mod. It does not register a game mode, so it runs
next to any active mode.

- Press `X` while flying to drop a `bzone_beacon:beacon` device (`Teleport`
  model) 100 units in front of the local mech.
- Picking the beacon up triggers `device_in` and queues
  `vangers.world.command.teleport(player.id, "Podish")`, which moves the player
  to the Podish escave in B-Zone.

The device type is declared in `content/beacon.toml`; its `device_in` behavior
lives in `behaviors/beacon.lua`. The mod needs single-player live scripting
with the `spawn` capability so `spawn_lua` and the movement command can run.

Validate and dump the schema with:

```text
vangers_mod validate scripts/mods/bzone_beacon
vangers_mod schema scripts/mods/bzone_beacon
```
