# example

Schema 2 example mod. It declares two replicated object types and one Lua
multiplayer mode with `mod:init` / `mod:start`:

- `example:control_point_marker` — the durable control point marker;
- `example:control_point_result` — the shared result record;
- `example:control_point` — a host-driven hold timer started from a mode
  setting.

The old C++ reference content (`example:snake`, timed race, campaign and the
legacy `hot_zone` scripted rule) moved to
`tests/script_fixtures/legacy_mods/example` so the migration tests keep the
legacy coverage without keeping schema 1 in the shipped mods.

Validate and dump the schema with:

```text
vangers_mod validate scripts/mods/example
vangers_mod schema scripts/mods/example
```
