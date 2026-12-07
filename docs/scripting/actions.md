# Headless action and flow modules

These modules decide *what* the next action is. Rendering, input devices,
physics, network transport, audio, loading and timing stay in C++.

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

## `vangers.net`

`pkg = vangers.require("net/actions")` installs `vangers.net`.

High-level actions only: `chat` (1..128 bytes), `respawn` (checkpoint 0..64),
`request_sync`, `team` (0..32). `net.new/request/pending/clear` maintain a
16-entry validated queue. Sockets and protocol frames remain C++.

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
