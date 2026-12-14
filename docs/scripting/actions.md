# Headless action and flow modules

These modules decide *what* the next action is. Rendering, input devices,
physics, network transport, audio, loading and timing stay in C++.

Runtime note: the live game loads these modules through
`scripts/live/modules.toml` and calls the scalar `live/decisions.lua` bridge
from the real C++ rule functions. The UI renderer, input/focus and animation
still stay in C++; see `INT-09` in
[`spec/checklist.md`](spec/checklist.md#s-lua-runtime-integration).

## `vangers.ui`

`pkg = vangers.require("ui/state")` installs `vangers.ui`.

- `vangers.ui.new(screen)` creates a screen stack.
- `vangers.ui.can_transition(from, to)` checks the explicit transition table.
- `vangers.ui.push/pop/replace/current` update or read a stack copy.
- `vangers.ui.apply(state, action, payload)` validates named actions:
  `open`, `back`, `close`, `replace`, `focus`, `select`, `scroll`, `confirm`,
  `cancel`.

Invalid screens, transitions, action names and payload types return
`nil, error`. Pop restores the previous stack entry; invalid forward
transitions are rejected.

## `vangers.session`

`pkg = vangers.require("session/state")` installs `vangers.session`.

- States: `boot`, `main_menu`, `new_game`, `load_menu`, `game`, `escave`,
  `death`, `results`, `quit`.
- `session.plan(state, action, flags)` returns `{ next, action, valid }`.
- `session.apply(current, action, flags)` returns a copied state table.
- `session.run(initial, events)` replays a sequence and reports the failing
  event.

`continue_game` and `load` require `flags.has_save == true`. The full sequence
`boot_done -> new_game -> start -> enter_escave -> leave_escave -> die ->
return_to_menu` is covered by tests.

## `vangers.ui.screens`

`scripts/ui/screen.lua` defines `screen.new/validate/apply`; each
`scripts/ui/screens/<name>.lua` module returns a validated action table:
main menu, settings, escave, shop, inventory, parameters, dialog, quests and
results. Actions check payload types/ranges and return sanitized fields.
`scripts/ui/flow.lua` adds shop stock/credit and quest accept/complete plans.
`scripts/ui/snapshot.lua` produces deterministic textual references for
headless scenario tests. Rendering and widgets remain C++.

## `vangers.net`

`pkg = vangers.require("net/actions")` installs `vangers.net`.

High-level actions only: `chat` (1..128 bytes), `respawn` (checkpoint 0..64),
`request_sync`, `team` (0..32). `net.new/request/pending/clear` maintain a
16-entry validated queue. Sockets and protocol frames remain C++.

The live session also exposes `vangers.net.actions.chat/respawn/team/request/
pending/clear`: the queue holds at most 32 entries and drains through the
network sink on the next tick. `chat` is sent through the legacy chat
dispatcher; actions without a server wire format are rejected with
`LastNetworkError()` until the protocol adds them.

`pkg = vangers.require("net/validate")` adds `vangers.net.validate` with
`command`, `event` and `batch` helpers that reuse `core/commands` and
`core/events`; the same module can run in a server validator.

The live session also exposes replicated mod entities:

- `vangers.net.entities(filter)` returns an array of entity tables. Filter keys
  are `id`, `type`, `owner`, `world`, `role`, `limit` and `state` (a table of
  exact field values). Each entity has `id`, `type`, `version`, `owner`,
  `world`, `x`, `y`, `radius`, `revision` and a `state` table.
- `vangers.net.get(id)` returns one entity table or `nil`.
- `vangers.net.create`, `vangers.net.update` and `vangers.net.delete` validate
  their arguments and queue at most 32 intents per tick. Updates accept a
  partial `state` and default `revision`/position to the stored record. The
  host bridge checks the mode authority policy and applies the queue after the
  script tick.
- Replication visibility is read from entity state: `visibility = "world"`
  (default), `"owner"`, `"team"` or `"global"`, plus an optional `team =
  0..31`. `world` is scoped to the entity's world; `owner`, `team` and
  `global` are cross-world so stage progress and shared timers stay visible.
  A team entity without an explicit `team` uses the owner's player color. The
  type schema must declare these fields for strict validation.
- `vangers.events.on("entity_created" | "entity_updated" | "entity_removed",
  handler)` receives `id`, `type`, `version`, `owner`, `world` and `revision`.
  Call `vangers.net.get(event.id)` for the full record.

## `vangers.player`

`pkg = vangers.require("player/input")` installs `vangers.player`.

Local input intents: `move` (`x`/`y`), `turn` (`angle` -360..360), `fire`
(`slot` 0..15), `use`, `interact`, `jump`, `brake`, `target` (`actor_id`).
`player.new_input/request/pending/clear` maintain a 16-entry validated queue.
The input backend and unit physics remain C++.

## `vangers.dialogs.session`

`pkg = vangers.require("dialogs/session")` installs
`vangers.dialogs.session`. `new`/`start`/`phrase`/`answer`/`command`/`finish`
validate dialog event order and keep a copied history. `command(..., true)`
ends the session. Rendering and text data remain C++.

## `vangers.domains`

`pkg = vangers.require("core/domains")` installs `vangers.domains`.
`new`/`register` build a weighted domain registry and `coverage` requires each
module, returning `total`, `covered`, `percent` and `missing`. The built-in
registry covers 24 rule, universe, dialog and AI modules.

## `vangers.ui.layout`

`vangers.require("data/toml")` installs `vangers.toml`;
`vangers.require("ui/layout")` installs `vangers.ui.layout`.

Layouts are TOML (`name`, `width`, `height`, `[[widgets]]`) loaded through
`layout.load("ui/layouts/<screen>", allowed_actions)`. `parse`, `validate`,
`focus_order`, `next_focus`, `find`, `hit_test` and `describe` are headless;
renderer/widgets remain C++.

The nine shipped layouts (`main_menu`, `settings`, `escave`, `shop`,
`inventory`, `parameters`, `dialog`, `quests`, `results`) reject duplicate ids,
out-of-bounds rectangles, unsupported widget kinds, missing labels and
unregistered button actions. `ui/layout` is also the TOML path for converted
`iscreen` screens.

## `vangers.universe.state` and `vangers.universe.generation`

`vangers.require("universe/state")` installs an explicit actor state machine:
`flying`, `entering`, `docked`, `leaving`, `in_passage`, `dead`, with
`enter_town`, `arrive_town`, `leave_town`, `enter_passage`, `arrive_passage`,
`die` and `respawn`. Invalid transitions return `nil, error`; `run` replays a
sequence.

`vangers.require("universe/generation")` installs the initial item-world
planner, crypt item selection with the legacy size retry loop, shop restock
gates and stock quantities. `src/core/world_generation.*` uses the same plans
in `univang.cpp`; language-level tests and `core_world_generation` cover them.

## `vangers.ai.reaction` and `vangers.ai.guard`

`vangers.require("ai/reaction")` chooses `ignore`, `attack`, `pursue`, `flee`,
`trade` or `call_guards` from damage, health, ammo, trade and guard inputs.
`vangers.require("ai/guard")` selects `idle`, `alert`, `engage` or
`return_home` and propagates attacker alerts to nearby guards. Sensors,
navigation, weapons and RNG stay C++.

## `vangers.rules.lifecycle` and `vangers.player.commands`

`vangers.require("rules/lifecycle")` provides slot-fit, pickup/stack, drop and
use plans (cooldown, charge, energy). `vangers.require("player/commands")`
validates live `move`, `enter_town`, `travel`, `universe_*`, device, weapon and
item commands, then dispatches to `vangers.game.command` or a test host. Host
methods that are not implemented yet return `nil, "host command is not
implemented"` instead of silently doing nothing.

## `vangers.legacy.actint`

`vangers.require("legacy/actint")` converts `legacy_script_import` tables into
named data, dispatches named screen/dialog events, and rejects numeric callback
codes. New Lua screens never use `fncCode`/`eventCode` dispatch.
