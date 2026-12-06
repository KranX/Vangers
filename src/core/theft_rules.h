#ifndef VANGERS_CORE_THEFT_RULES_H
#define VANGERS_CORE_THEFT_RULES_H

namespace vangers::core {

// Treasure marker values from UVS_ITEM param1. 0 means no treasure involved.
enum TreasureState : int {
	TreasureNone = 0,
	TreasureInShop = 2,
	TreasureInGamer = 3,
};

// Shared luck roll: the legacy code compares `luck + add_luck > RND(n)`.
bool LuckRollSucceeds(int luck, int add_luck, int roll);

// The Ogorod rubbox offer requires a low rubbox count, spot shops only, and
// optionally an advanced diagen status for the second box.
bool RubboxEligible(int rubbox_count, int diagen_status, bool is_ogorod);

// Leaving the shop without paying for an offered treasure.
bool TreasureWasStolen(int item_state);

// Arriving at a town with a treasure that was not already stolen.
bool TreasureDeliveryRewarded(int item_state);

// Spot shops do not deliver the two special Bunch goods.
bool SpotTreasureDeliverable(bool item_present, bool is_nobool, bool is_pipka);

// Stolen goods lower dominance by 15, clamped at zero.
int TheftDominancePenalty(int dominance);

// Delivered treasure raises dominance by 5, capped at 100.
int DeliveryDominanceBonus(int dominance);

// Selling a passenger item can anger its source bunch when the destination is
// not the current town, the source is not the current town, and the legacy
// RND(2) roll returned zero. The caller must only roll RND(2) after the
// destination check, matching the legacy short-circuit.
bool PassengerSaleRevenge(
	bool destination_is_current,
	bool roll_zero,
	bool source_is_current
);

} // namespace vangers::core

#endif // VANGERS_CORE_THEFT_RULES_H
