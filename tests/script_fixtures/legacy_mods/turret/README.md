# Turret side mod

Press `Y` while flying to deploy a turret in front of the local mech. The turret
fires eight replicated fireballs in a radial pattern every two seconds. Each hit
removes 10% of the target's maximum armor; the client whose player is hit
applies the damage locally and the normal shell update replicates the resulting
armor change. Armor can reach zero; the existing `VangerUnit` death/respawn path
then handles the destruction. The turret sits on the ground and the eight
fireballs are spread vertically from low to mech-body height, so the volley
crosses the mech instead of flying above it.

The mod is intentionally a side mod, not a game mode:

- it does not register `vangers.mode`, so checkpoint/timed/scripted modes keep
  working;
- it uses its own content types (`turret:turret`, `turret:fireball`) and roles;
- it stores durable objects in replicated entities, not Lua locals;
- only the owner updates its fireballs, but every client simulates their motion
  for local hit detection, so a relay echo delay does not hide a hit.

Pressing `Y` again replaces the player's previous turret. A turret expires after
two minutes. The defaults live at the top of `turret.lua`:

| Setting | Default |
| --- | --- |
| fire interval | `2000 ms` |
| fireballs per volley | `8` |
| fireball speed | `220` units/s |
| fireball lifetime | `1800 ms` |
| turret height | `0` (ground level) |
| fireball heights | `8..56` above the lower terrain |
| hit radius | `64` units |
| chip damage | `10%` of the target's maximum armor per fireball |
| turret lifetime | `120 s` |

The mod requires the network entity channel. In single-player it logs
`turret: network game required` and does nothing. If the game is started with an
explicit `--script-domain` list, include `combat` so the chip-damage command is
accepted.

## Compatibility

The mod must be present on every client because the network mod manifest hashes
the whole mod directory. It uses `visibility = "global"` for its replicated
objects so the owner can clean up a turret or fireball after a world change; the
renderer still only draws records whose `world` matches the current world.

Side-mod roles fall back to the active mode's default authority. The example
modes declare `authority = "self"`, which lets each player own its turret and
fireballs. A mode that forbids unknown self-owned roles will reject the mod's
create intents.
