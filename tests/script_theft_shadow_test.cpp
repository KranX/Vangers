#include "core/theft_rules.h"
#include "script/script_engine.h"

#include <iostream>
#include <string>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

bool NumberIs(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	double expected
) {
	std::string error;
	double value = 0;
	if (!engine.EvaluateNumber(expression, &value, &error)) {
		Check(false, "evaluate " + expression, error);
		return false;
	}
	return value == expected;
}

std::string Integer(int value) {
	return std::to_string(value);
}

std::string Boolean(bool value) {
	return value ? "true" : "false";
}

const char *SellMoveName(vangers::core::SellMoveSource source) {
	using vangers::core::SellMoveSource;
	switch (source) {
	case SellMoveSource::None:
		return "none";
	case SellMoveSource::MechPart:
		return "mech_part";
	case SellMoveSource::Artifact:
		return "artifact";
	}
	return "?";
}

const char *SellTreasureName(vangers::core::SellTreasureOutcome outcome) {
	using vangers::core::SellTreasureOutcome;
	switch (outcome) {
	case SellTreasureOutcome::Blocked:
		return "blocked";
	case SellTreasureOutcome::Promote:
		return "promote";
	case SellTreasureOutcome::Sell:
		return "sell";
	}
	return "?";
}

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(
		engine.LoadFile(std::string(TEST_SCRIPTS_DIR) + "/rules/economy.lua", &error),
		"load economy rules",
		error
	);

	Check(
		NumberIs(
			engine,
			"vangers.rules.economy.treasure.in_shop",
			core::TreasureInShop
		) &&
			NumberIs(
				engine,
				"vangers.rules.economy.treasure.in_gamer",
				core::TreasureInGamer
			) &&
			NumberIs(engine, "vangers.rules.economy.treasure.none", core::TreasureNone),
		"treasure constants"
	);

	for (int luck = -10; luck <= 100; luck += 10) {
		for (int add_luck = -10; add_luck <= 50; add_luck += 10) {
			for (int roll = 0; roll <= 120; roll += 10) {
				Check(
					NumberIs(
						engine,
						"vangers.rules.economy.luck_roll(" + Integer(luck) + ", " +
							Integer(add_luck) + ", " + Integer(roll) + ") and 1 or 0",
						core::LuckRollSucceeds(luck, add_luck, roll) ? 1 : 0
					),
					"luck roll shadow " + Integer(luck) + "/" + Integer(add_luck) +
						"/" + Integer(roll)
				);
			}
		}
	}

	const bool booleans[] = {false, true};
	for (int count = -1; count <= 3; ++count) {
		for (int status = -1; status <= 2; ++status) {
			for (bool is_ogorod : booleans) {
				Check(
					NumberIs(
						engine,
						"vangers.rules.economy.rubbox_eligible(" + Integer(count) +
							", " + Integer(status) + ", " + Boolean(is_ogorod) +
							") and 1 or 0",
						core::RubboxEligible(count, status, is_ogorod) ? 1 : 0
					),
					"rubbox shadow " + Integer(count) + "/" + Integer(status) + "/" +
						Boolean(is_ogorod)
				);
			}
		}
	}

	for (int state = -2; state <= 5; ++state) {
		Check(
			NumberIs(
				engine,
				"vangers.rules.economy.treasure_stolen(" + Integer(state) +
					") and 1 or 0",
				core::TreasureWasStolen(state) ? 1 : 0
			),
			"treasure stolen shadow " + Integer(state)
		);
		Check(
			NumberIs(
				engine,
				"vangers.rules.economy.treasure_delivery_rewarded(" + Integer(state) +
					") and 1 or 0",
				core::TreasureDeliveryRewarded(state) ? 1 : 0
			),
			"treasure delivery shadow " + Integer(state)
		);
	}

	for (bool present : booleans) {
		for (bool is_nobool : booleans) {
			for (bool is_pipka : booleans) {
				Check(
					NumberIs(
						engine,
						"vangers.rules.economy.spot_treasure_deliverable(" +
							Boolean(present) + ", " + Boolean(is_nobool) + ", " +
							Boolean(is_pipka) + ") and 1 or 0",
						core::SpotTreasureDeliverable(present, is_nobool, is_pipka)
							? 1
							: 0
					),
					"spot deliverable shadow " + Boolean(present) + "/" +
						Boolean(is_nobool) + "/" + Boolean(is_pipka)
				);
			}
		}
	}

	for (int dominance = -10; dominance <= 120; dominance += 5) {
		Check(
			NumberIs(
				engine,
				"vangers.rules.economy.theft_dominance(" + Integer(dominance) + ")",
				core::TheftDominancePenalty(dominance)
			),
			"theft dominance shadow " + Integer(dominance)
		);
		Check(
			NumberIs(
				engine,
				"vangers.rules.economy.delivery_dominance(" + Integer(dominance) + ")",
				core::DeliveryDominanceBonus(dominance)
			),
			"delivery dominance shadow " + Integer(dominance)
		);
	}

	for (bool destination_is_current : booleans) {
		for (bool roll_zero : booleans) {
			for (bool source_is_current : booleans) {
				Check(
					NumberIs(
						engine,
						"vangers.rules.economy.passenger_sale_revenge(" +
							Boolean(destination_is_current) + ", " +
							Boolean(roll_zero) + ", " + Boolean(source_is_current) +
							") and 1 or 0",
						core::PassengerSaleRevenge(
							destination_is_current,
							roll_zero,
							source_is_current
						)
							? 1
							: 0
					),
					"passenger revenge shadow " + Boolean(destination_is_current) +
						"/" + Boolean(roll_zero) + "/" + Boolean(source_is_current)
				);
			}
		}
	}

	for (bool has_escave_item : {false, true}) {
		for (bool has_matching_item : {false, true}) {
			Check(
				NumberIs(
					engine,
					"(vangers.rules.economy.arrest_succeeds(" +
						Boolean(has_escave_item) + ", " + Boolean(has_matching_item) +
						") and 1 or 0)",
					core::ArrestSucceeds(has_escave_item, has_matching_item) ? 1 : 0
				),
				"arrest shadow " + Boolean(has_escave_item) + "/" +
					Boolean(has_matching_item)
			);
		}
	}

	for (bool is_caravan : {false, true}) {
		for (bool has_item : {false, true}) {
			for (bool item_marked : {false, true}) {
				for (bool is_glorx : {false, true}) {
					Check(
						NumberIs(
							engine,
							"(vangers.rules.economy.thief_source_eligible(" +
								Boolean(is_caravan) + ", " + Boolean(has_item) + ", " +
								Boolean(item_marked) + ", " + Boolean(is_glorx) +
								") and 1 or 0)",
							core::ThiefSourceEligible(
								is_caravan,
								has_item,
								item_marked,
								is_glorx
							)
								? 1
								: 0
						),
						"thief source shadow " + Boolean(is_caravan) + "/" +
							Boolean(has_item) + "/" + Boolean(item_marked) + "/" +
							Boolean(is_glorx)
					);
				}
			}
		}
	}

	for (bool locked : {false, true}) {
		for (bool has_treasure : {false, true}) {
			const auto expected = core::PlanSellTreasure(locked, has_treasure);
			Check(
				NumberIs(
					engine,
					"(vangers.rules.economy.plan_sell_treasure(" + Boolean(locked) + ", " +
						Boolean(has_treasure) + ") == '" +
						std::string(SellTreasureName(expected)) + "' and 1 or 0)",
					1
				),
				"sell treasure shadow " + Boolean(locked) + "/" + Boolean(has_treasure)
			);
		}
	}

	for (bool prefer_mech_part : {false, true}) {
		for (bool has_mech_part : {false, true}) {
			for (bool has_artifact : {false, true}) {
				const core::SellMoveSource expected =
					core::ChooseSellMoveSource(prefer_mech_part, has_mech_part, has_artifact);
				Check(
					NumberIs(
						engine,
						"(vangers.rules.economy.choose_sell_move_source(" +
							Boolean(prefer_mech_part) + ", " + Boolean(has_mech_part) +
							", " + Boolean(has_artifact) + ") == '" +
							std::string(SellMoveName(expected)) + "' and 1 or 0)",
						1
					),
					"sell move shadow " + Boolean(prefer_mech_part) + "/" +
						Boolean(has_mech_part) + "/" + Boolean(has_artifact)
				);
			}
		}
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
