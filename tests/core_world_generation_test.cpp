#include "core/world_generation.h"

#include <iostream>
#include <string>
#include <vector>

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

std::string Joined(const std::vector<int> &values) {
	std::string result;
	for (int value : values) {
		if (!result.empty()) {
			result += ",";
		}
		result += std::to_string(value);
	}
	return result;
}

} // namespace

int main() {
	namespace core = vangers::core;

	Check(
		core::PlanItemWorlds(core::ItemGenerationClass::Other, true, -2, 0, 4) ==
			std::vector<int>({0, 1, 2, 3}),
		"all-items placement"
	);
	Check(
		core::PlanItemWorlds(core::ItemGenerationClass::HeavyWeapon, false, -2, 2, 3) ==
			std::vector<int>({2}),
		"heavy weapon rolls a world"
	);
	Check(
		core::PlanItemWorlds(core::ItemGenerationClass::LightWeapon, false, -2, 0, 3) ==
			std::vector<int>({0, 1, 2}),
		"light weapon goes everywhere"
	);
	Check(
		core::PlanItemWorlds(core::ItemGenerationClass::Device, false, 1, 0, 3) ==
			std::vector<int>({1}),
		"device fixed world"
	);
	Check(
		core::PlanItemWorlds(core::ItemGenerationClass::Device, false, -1, 2, 3) ==
			std::vector<int>({2}),
		"device rolled world"
	);
	Check(
		core::PlanItemWorlds(core::ItemGenerationClass::Device, false, -2, 0, 3).empty(),
		"unplaced device"
	);

	const int sizes[8] = {0, 0, 1, 1, 0, 1, 0, 0};
	int cursor = 0;
	const std::vector<int> rolls = {1, 0, 2};
	auto size_of = [&sizes](int type) {
		if (type < 0 || type >= 8) {
			return 0;
		}
		return sizes[type];
	};
	auto next_roll = [&cursor, &rolls]() { return rolls[cursor++]; };

	Check(
		core::SelectCryptItem(core::CryptItemCategory::ArmoLight, 2, 4, size_of, next_roll) == 4,
		"light armor retries until small"
	);
	cursor = 0;
	Check(
		core::SelectCryptItem(core::CryptItemCategory::ArmoHeavy, 2, 4, size_of, next_roll) == 3,
		"heavy armor retries until large"
	);
	cursor = 0;
	Check(
		core::SelectCryptItem(core::CryptItemCategory::Device, 2, 4, size_of, next_roll) == 3,
		"device takes one roll"
	);
	cursor = 0;
	Check(
		core::SelectCryptItem(core::CryptItemCategory::Ammo, 2, 4, size_of, next_roll) == 3,
		"ammo takes one roll"
	);

	Check(core::ShouldRestockWeapon(true, true, true), "restock gate passes");
	Check(!core::ShouldRestockWeapon(true, true, false), "restock needs zero roll");
	Check(!core::ShouldRestockWeapon(false, true, true), "present item is not restocked");
	Check(!core::ShouldRestockWeapon(true, false, true), "market flag gates restock");
	Check(core::InitialStockQuantity(0) == 8, "stock base");
	Check(core::InitialStockQuantity(4) == 12, "stock top");
	Check(core::InitialStockQuantity(9) == 12, "stock clamps");

	return failures == 0 ? 0 : 1;
}
