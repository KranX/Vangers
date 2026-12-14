# turret

Schema 2 deployable side mod. It does not register a game mode, so it can run
next to any other mod. `turret:turret` is a replicated object type with
`angle`/`speed` properties and a shared model view; the object tick advances
the angle while the owner can update it.

Call `vangers.mods.turret.deploy(player)` from a side script, or pass no player
to use `ctx.world.local_player()`. The legacy key-bound turret/fireball script
moved to `tests/script_fixtures/legacy_mods/turret` for the migration tests.

Validate and dump the schema with:

```text
vangers_mod validate scripts/mods/turret
vangers_mod schema scripts/mods/turret
```
