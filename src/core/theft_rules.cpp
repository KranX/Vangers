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

bool ArrestSucceeds(bool has_escave_item, bool has_matching_item) {
	return has_escave_item && has_matching_item;
}

bool ThiefSourceEligible(
	bool is_caravan,
	bool has_item,
	bool item_marked,
	bool is_glorx
) {
	return is_caravan && has_item && !item_marked && !is_glorx;
}

SellTreasureOutcome PlanSellTreasure(bool shop_locked, bool has_treasure) {
	if (shop_locked) {
		return SellTreasureOutcome::Blocked;
	}
	return has_treasure ? SellTreasureOutcome::Sell : SellTreasureOutcome::Promote;
}

SellMoveSource
ChooseSellMoveSource(bool prefer_mech_part, bool has_mech_part, bool has_artifact) {
	if (prefer_mech_part && has_mech_part) {
		return SellMoveSource::MechPart;
	}
	if (has_artifact) {
		return SellMoveSource::Artifact;
	}
	if (has_mech_part) {
		return SellMoveSource::MechPart;
	}
	return SellMoveSource::None;
}

} // namespace vangers::core
