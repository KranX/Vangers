# Vangers architecture: Stage 0

**Start with the handoff between UVS, the live world and the town UI.**
A player's cargo changes representation twice on entering a town. Building
the shop can complete a delivery, and closing it can sell an item. A useful
extension point depends on *when* the game commits a change as much as on
which class contains the code.

This is a source-based description of the desktop game at
`84eb5dd779ff4d9d49c330f4ef40b65f30cc2c2a` on `master`. It describes neither
a proposed rewrite nor the Lua experiment. No gameplay changes are included.

Two constraints matter even for small changes. [World access](current/flows.md#crossing-worlds)
depends on state kept by the UI, not just passage geometry. [Type and task
tables](current/constraints.md#identity-and-capacity) determine how many bytes
a save reader consumes. A new commodity can change the layout even in a
shop that never sells it. The [first proposed test](scenarios.md#first-probe-one-more-ordinary-trade-good)
therefore includes loading an old slot, not just displaying a new offer.

## Read by question

| Question | Document |
| --- | --- |
| What runs when, and which components depend on each other? | [Runtime and subsystem map](current/overview.md) · [Session boundaries](current/overview.md#session-boundaries) |
| Who owns the player, inventory, money, world and progression? | [State and lifetimes](current/state.md) · [Reference index: 1,475 mutable definitions by storage owner](current/globals.md) |
| Where does control pass between UI, UVS and the physical world? | [Process traces and sequence diagram](current/flows.md) |
| What is fixed in code, and where do seemingly local operations change the game? | [Constraints](current/constraints.md) · [Side effects](current/constraints.md#rules-hidden-in-other-operations) |
| What survives a save, and what is reconstructed from data? | [Save and load formats](current/saves.md) |
| Which extensions would expose the boundaries that matter? | [Proposed scenarios and acceptance checks](scenarios.md), separate from current behavior |

**Trace a specific action:** [buy](current/flows.md#buying-an-item) ·
[sell](current/flows.md#selling-an-item) ·
[deliver a passenger](current/flows.md#delivering-a-passenger) ·
[enter or leave an escave](current/flows.md#entering-and-leaving-an-escave) ·
[cross worlds](current/flows.md#crossing-worlds) ·
[complete a task](current/flows.md#completing-a-task) ·
[save and load](current/saves.md).

## Scope and maintenance

Source links point into this checkout. Symbol names are the durable reference;
line anchors are navigation aids for the verified revision. The global census
uses a clean Linux Debug build; the process traces are static analysis, not
recorded play sessions or save compatibility tests. Multiplayer differences
are noted where they affect these paths, not as a complete server specification.

When a change alters a documented handoff, format or limit, update that page
with the change and record the revision examined. Keep proposed behavior out
of `current/` until it exists.
