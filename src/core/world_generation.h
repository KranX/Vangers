#ifndef VANGERS_CORE_WORLD_GENERATION_H
#define VANGERS_CORE_WORLD_GENERATION_H

#include <functional>
#include <vector>

namespace vangers::core {

enum class ItemGenerationClass {
	LightWeapon,
	HeavyWeapon,
	Device,
	Other,
};

// Initial world placement for `uvsWorld::generate_item`. `special_world` is
// the fixed world for Copte/Crot/Cutte rigs (2/0/1) and -1 for the radar roll;
// any other negative value means the legacy non-all-items build does not
// generate that device. `roll3` must be the legacy RND(3) result when the
// caller needs one.
std::vector<int> PlanItemWorlds(
	ItemGenerationClass item_class,
	bool all_items,
	int special_world,
	int roll3,
	int main_world_max
);

enum class CryptItemCategory {
	Device,
	ArmoLight,
	ArmoHeavy,
	Ammo,
};

// uvsGenerateItemForCrypt. `size_of` classifies the candidate item type;
// `next_roll` returns the next RND(count) value. Armo light/heavy retry until
// the size filter matches, bounded to avoid an infinite loop on bad data.
int SelectCryptItem(
	CryptItemCategory category,
	int start_type,
	int count,
	const std::function<int(int)> &size_of,
	const std::function<int()> &next_roll
);

// uvsShop::updateResource weapon/ammo restock gate. The caller evaluates
// RND(3) only when the item is missing.
bool ShouldRestockWeapon(bool missing, bool item_here, bool roll_zero);

// Initial shop stock: 4 + RND(5) + 4.
int InitialStockQuantity(int roll5);

} // namespace vangers::core

#endif // VANGERS_CORE_WORLD_GENERATION_H
