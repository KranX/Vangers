#include "theft_rules.h"

namespace vangers::core {

bool LuckRollSucceeds(int luck, int add_luck, int roll) {
	return luck + add_luck > roll;
}

bool RubboxEligible(int rubbox_count, int diagen_status, bool is_ogorod) {
	if (!is_ogorod) {
		return false;
	}
	return rubbox_count < 1 || (rubbox_count < 2 && diagen_status >= 1);
}

bool TreasureWasStolen(int item_state) {
	return item_state == TreasureInShop;
}

bool TreasureDeliveryRewarded(int item_state) {
	return item_state != TreasureInGamer;
}

bool SpotTreasureDeliverable(bool item_present, bool is_nobool, bool is_pipka) {
	return item_present && !is_nobool && !is_pipka;
}

int TheftDominancePenalty(int dominance) {
	dominance -= 15;
	if (dominance < 0) {
		dominance = 0;
	}
	return dominance;
}

int DeliveryDominanceBonus(int dominance) {
	dominance += 5;
	if (dominance > 100) {
		dominance = 100;
	}
	return dominance;
}

bool PassengerSaleRevenge(
	bool destination_is_current,
	bool roll_zero,
	bool source_is_current
) {
	return !destination_is_current && roll_zero && !source_is_current;
}

} // namespace vangers::core
