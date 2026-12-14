# Extension scenarios to test the architecture

Baseline: `84eb5dd779ff4d9d49c330f4ef40b65f30cc2c2a`

These are **probes, not supported features or an approved implementation plan**.
They distinguish adding content, changing a rule, and changing the engine.
Each has an observable success condition. Start with the first one: it crosses
the real inventory boundary without requiring a new physical type or a script
runtime. Run against copies of slots: [loading rewrites files](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/saves.md).

## First probe: one more ordinary trade good

Give one test good an existing cargo behavior and appearance, one source town,
one buyer and a price. No special dialogue, quest, bonus, network mode or new
physics. Reuse the artwork, **not the numeric identity**: the good must
remain distinguishable from its model on [both sides of the UI](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/constraints.md#a-good-is-not-just-a-row-in-a-table).

| Checkpoint | What would count as success |
| --- | --- |
| Compare the original game with the extended one on copies of the same old slot | Existing types, stored quotes, credits, task progress and positions resolve as before, even in shops that never sell the new good. |
| Compare the source and buyer on a new game and a migrated slot | The new route works on a fresh start. Specify whether to retain or migrate [saved routes](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/saves.md#which-version-of-the-town-is-loaded); changing town data alone does not update them. |
| Offer, drag, cancel, retry with insufficient funds | The unpaid row follows the cursor, including on insufficient funds. Cancel restores stock without a debit, income or delivery. |
| Pay, exit, travel, enter the buyer's shop | One debit, one carried instance, same type and origin, valid position. Check the quote both before and after an [origin cycle](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/constraints.md#a-good-is-not-just-a-row-in-a-table): age can legitimately change. |
| Save in town, reload, sell and leave | Exactly one item after reconciliation, one payment, no duplicate income on re-entry. Existing commodity counters remain independent. |
| Existing pool at capacity | [Pool exhaustion](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/constraints.md#identity-and-capacity) is distinguishable from a missing type. The player does not silently lose paid cargo; any reclaimed item is accounted for. |
| Missing live definition, missing UI template or duplicate ID | The conflicting definition can be identified before applying a wrong price, instantiating another item or mutating the only copy of a save. |

Record which edits would be data alone and which would require native changes.
In particular, separate **adding a definition** from **adding a new persistent
counter**. If the first obstruction is the numeric identity or slot layout,
that is the problem to isolate; a callback cannot repair it. No requirement
to introduce a general registry, a new file format or Lua follows from this probe.

Repeat with a fresh game in the **same process** after returning to the menu.
Compare with a cold start to expose [state that survives teardown](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/state.md#returning-to-the-menu-is-not-a-full-reset).
Compare [frame modes](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/overview.md#control-and-time) at transaction
boundaries. Record cycle, dominance and the [random draw](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/overview.md#what-a-replay-would-have-to-control)
for a fresh quote; two visits need not produce the same number.

### Stage 1: what the first probe showed

UVS still chooses the route, looks up the producer and draws once per stock
list. [Item pricing](https://github.com/KranX/Vangers/blob/114a2598c8e7e3634bc3366bfdcff1bb741b310e/src/uvs/item_price.h)
now takes values rather than UI rows or global state. The
[CTest cases](https://github.com/KranX/Vangers/blob/114a2598c8e7e3634bc3366bfdcff1bb741b310e/tests/item_price_test.cpp)
run without game assets: `ctest -R '^item_price$'` in the build directory.

- At the destination, [age 32 and above](https://github.com/KranX/Vangers/blob/114a2598c8e7e3634bc3366bfdcff1bb741b310e/src/uvs/item_price.h#L21-L29)
  yields zero **before** dominance and minimum-price adjustments. An oversized
  shift could previously make old cargo valuable again.
- In network play, [shop stock](https://github.com/KranX/Vangers/blob/114a2598c8e7e3634bc3366bfdcff1bb741b310e/src/uvs/univang.cpp#L2735-L2743)
  skips final adjustments. [Carried items](https://github.com/KranX/Vangers/blob/114a2598c8e7e3634bc3366bfdcff1bb741b310e/src/uvs/univang.cpp#L3085-L3098)
  still get the zero-price replacement and spoiled or disabled-world overrides.

Two independent obstacles remain. A Linux probe against `956b2b1b` used
synthetic in-memory definitions and the game's own UVS routines:

- **Identity.** A new good could be quoted by both `prepare_list_for_ActInt`
  functions. Giving it the same display ID as NYMBOS made `ActInt_to_Item`
  resolve it back to NYMBOS. A distinct ID worked in UVS alone; this does
  not establish that an [inventory template or live object](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/constraints.md#a-good-is-not-just-a-row-in-a-table) exists.
- **Record width.** Write a shop with no mechos, one item and 128 definitions,
  followed by an exported row. The shop takes 672 bytes (two counts, six
  item integers and 128 × 5 bytes). Reading with 128 definitions preserved
  the next quote. With 129, the reader consumed five bytes of the next row.
  This was a record-level test, not a full save migration or playthrough.

## Follow-up questions

| Scenario | Existing boundary to examine | Success criterion |
| --- | --- | --- |
| Different passenger fare on one route | [Offers, dialogue statistics and settlement](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/flows.md#delivering-a-passenger) use different representations. | Only qualifying arrivals change the payout. Wrong town, aborted session, ordinary resale and reload after delivery do not repeat it. |
| Additional delivery task using existing goods | [Town index ranges, token and progress](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/flows.md#completing-a-task) | An old task and passenger still resolve to the same town. Partial progress survives reload. A new task is independent of unrelated mechos stages; success changes luck once and cash is redeemed separately. |
| A conditional price rule for one town | [Quote branches](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/constraints.md#rules-hidden-in-other-operations) vs [placement](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/flows.md#buying-an-item) | Display and debit agree both for a loaded offer and on a fresh visit; cancelling never charges. With the rule absent, odd spreads, disabled worlds and constructor previews stay unchanged. |
| Another way to present the same shop | [Actint bindings](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/state.md#one-player-three-representations) and [save blocks](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/saves.md) | Reordering or redrawing offers cannot trigger another arrival, consume cargo or change credits. Closing with a held item has a specified outcome. |
| A new passage between existing worlds | [Route table, live reload and UI links](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/flows.md#crossing-worlds) | Each direction has one unambiguous return. Check camera and unit position, intact cargo and one active player. After reload, compare saved passages with UI links. |
| Enable one extension in a network session | [World and ID limits](https://github.com/KranX/Vangers/blob/956b2b1b178bb2fd976a0310ce6e81431dcaf32f/docs/architecture/current/constraints.md#identity-and-capacity) and [network notes](../../multiplayer-netid-architecture-notes.md) | Peers agree on identity and outcome, including re-entry, or incompatible content is rejected before play. Single-player success is not network evidence. |

**When to evaluate a scripting language:** identify a concrete behavior that
existing data cannot express. Describe its input, result, permitted mutations,
failure behavior and persistence needs using the traces above. If evaluating a
price requires exposing a mutable matrix, a live pointer or an entire UVS
object, the internal boundary is still unclear. No language choice is needed
to establish that.
