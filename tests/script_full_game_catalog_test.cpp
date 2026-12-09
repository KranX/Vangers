#include "script/game_data.h"
#include "script/type_registry.h"

#include <fstream>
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

} // namespace

int main() {
	using vangers::script::GameData;
	using vangers::script::TypeCategory;

	// The golden catalog is built from the shipped game data, which is not part
	// of the repository. CI and data-less checkouts skip instead of failing.
	const std::string item_path = std::string(TEST_FULL_GAME_DIR) + "/item.prm";
	std::ifstream item_file(item_path, std::ios::binary);
	if (!item_file) {
		std::cout << "SKIP: full game data not available at " << TEST_FULL_GAME_DIR
				  << '\n';
		return 77;
	}
	item_file.close();

	GameData data;
	std::string error;
	Check(data.LoadDirectory(TEST_FULL_GAME_DIR, &error), "load full game data", error);
	if (failures != 0) {
		return 1;
	}
	Check(data.SealTypes(&error), "seal full game catalog", error);

	// Golden counts from the shipped vangers/bin data. These catch accidental
	// base catalog drift while the mod fixture tests cover pack additions.
	Check(data.Items().size() == 67, "full game item count");
	Check(data.Mechs().size() == 24, "full game mech count");
	Check(data.Worlds().size() == 10, "full game world count");
	Check(data.Towns().size() == 8, "full game town count");
	Check(data.Passages().size() == 16, "full game passage count");
	Check(data.Types().Count(TypeCategory::Model) == 92, "full game model count");
	Check(data.Types().Count(TypeCategory::Music) == 10, "full game music count");
	Check(data.Types().Count(TypeCategory::Sound) == 9, "full game sound count");
	Check(data.Types().Count(TypeCategory::Effect) == 9, "full game effect count");
	Check(
		data.Types().Count(TypeCategory::Tabutask) == 20,
		"full game tabutask count"
	);
	Check(data.Types().SimHash() != 0, "full game sim hash");
	Check(data.Types().ContentHash() != 0, "full game content hash");
	Check(
		data.Types().SimHash() == 0x5dd856dec779c995ull,
		"full game sim hash golden"
	);
	Check(
		data.Types().ContentHash() == 0xfbe29554aaf226d5ull,
		"full game content hash golden"
	);

	std::cout << "full game catalog: items=" << data.Items().size()
			  << " mechs=" << data.Mechs().size()
			  << " worlds=" << data.Worlds().size()
			  << " towns=" << data.Towns().size()
			  << " passages=" << data.Passages().size()
			  << " models=" << data.Types().Count(TypeCategory::Model)
			  << " sim=" << std::hex << data.Types().SimHash()
			  << " content=" << data.Types().ContentHash() << std::dec << '\n';
	return failures == 0 ? 0 : 1;
}
