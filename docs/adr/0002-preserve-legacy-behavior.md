# ADR 0002: Preserve legacy behaviour one-to-one during migration

- Status: accepted
- Date: 2026-12-07
- Context: [game logic scripting plan](../../game-logic-scripting-plan.md)
- Related: [ADR 0001](0001-scripting-runtime.md)

## Context

The migration moves gameplay rules from C++ to Lua, but the first goal is
behavioural parity, not a redesign. The legacy engine contains intentional
quirks, ordering constraints and features that look incomplete or inconsistent
by modern standards. Optimizing or "fixing" them during the port would make
shadow/replay comparisons impossible and would silently change save, network
and AI behaviour.

Some checklist targets describe capabilities that the legacy game never had:
inventory-based device equip/unequip and arbitrary off-screen waypoint orders
for sleeping NPCs. Those are not migration blockers. They are either a
different formulation of existing behaviour or new features.

## Decision

1. Port existing C++ gameplay logic to Lua **one-to-one**:
   - keep the same branches, formulas, constants, call order and RNG
     short-circuits;
   - keep legacy data quirks and edge cases;
   - do not add convenience APIs, new semantics or performance optimizations
     during the port.
2. C++ remains authoritative for state, physics, rendering, audio, input,
   networking and platform code. Lua receives snapshots/handles and submits
   validated commands.
3. If a checklist item names behaviour absent from the legacy game, either:
   - re-scope it to the actual legacy behaviour, or
   - record it as a post-migration feature, not a blocker.
4. Optimization, API cleanup and gameplay redesign are decided only after the
   one-to-one port and its parity tests are complete.

The concrete re-scoping for the current plan:

- `PLR-05`/`ITEM-15`: the legacy lifecycle is world pickup/drop, device
  attach/detach, slot validation and use. There is no equip/unequip from the
  trade inventory. Port the existing lifecycle; inventory equip is a later
  feature.
- Off-screen NPC orders: the legacy sleeping-NPC order queue stores
  town/spot/world targets, not free coordinates. Port `enter_town`/`travel` for
  sleeping NPCs and `move` for live units. Arbitrary waypoints are a later
  feature.

## Consequences

- Shadow/replay tests compare exact legacy results, including RNG call order.
- Lua mirrors the legacy control flow even where a simpler formulation exists.
- The checklist distinguishes "not ported yet" from "not present in legacy".
- New features must not be smuggled in as migration work; they need their own
  design, save/network compatibility and tests after parity is established.
