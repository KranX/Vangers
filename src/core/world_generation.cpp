#include "world_generation.h"

#include <algorithm>

namespace vangers::core {

std::vector<int> PlanItemWorlds(
	ItemGenerationClass item_class,
	bool all_items,
	int special_world,
	int roll3,
	int main_world_max
) {
	std::vector<int> worlds;
	if (main_world_max <= 0) {
		return worlds;
	}

	auto add_all = [&]() {
		for (int world = 0; world < main_world_max; ++world) {
			worlds.push_back(world);
		}
	};

	if (all_items) {
		add_all();
		return worlds;
	}

	if (item_class == ItemGenerationClass::Device) {
		if (special_world >= 0 && special_world < main_world_max) {
			worlds.push_back(special_world);
		} else if (special_world == -1) {
			worlds.push_back(((roll3 % main_world_max) + main_world_max) % main_world_max);
		}
		return worlds;
	}
	if (item_class == ItemGenerationClass::HeavyWeapon) {
		worlds.push_back(((roll3 % main_world_max) + main_world_max) % main_world_max);
		return worlds;
	}

	add_all();
	return worlds;
}

int SelectCryptItem(
	CryptItemCategory category,
	int start_type,
	int count,
	const std::function<int(int)> &size_of,
	const std::function<int()> &next_roll
) {
	if (count <= 0 || start_type < 0 || !next_roll) {
		return -1;
	}

	if (category == CryptItemCategory::Device || category == CryptItemCategory::Ammo) {
		return start_type + next_roll();
	}

	const bool want_small = category == CryptItemCategory::ArmoLight;
	for (int attempt = 0; attempt < 1024; ++attempt) {
		const int candidate = start_type + next_roll();
		const bool small = size_of ? size_of(candidate) == 0 : false;
		if (small == want_small) {
			return candidate;
		}
	}
	return -1;
}

bool ShouldRestockWeapon(bool missing, bool item_here, bool roll_zero) {
	return missing && item_here && roll_zero;
}

int InitialStockQuantity(int roll5) {
	return 8 + std::max(0, std::min(roll5, 4));
}

} // namespace vangers::core
