# turret

Schema 2 deployable side mod. It does not register a game mode, so it runs
next to any active mode.

- Press `Y` while flying to deploy one turret in front of the local mech
  (`turret:turret`, model `BtrEng`).
- The owner fires a radial volley of eight replicated `turret:fireball`
  objects (`Elec`) every two seconds. Every client simulates the volley and
  applies 10% of maximum armor to its own player on hit through
  `ctx.world.command.combat.damage`; the normal shell update relays the
  resulting armor change.
- Pressing `Y` again replaces the previous turret. Turrets expire after two
  minutes; fireballs live for 1.8 seconds.
- `vangers.mods.turret.deploy(player)` remains available for side scripts.

Validate and dump the schema with:

```text
vangers_mod validate scripts/mods/turret
vangers_mod schema scripts/mods/turret
```
