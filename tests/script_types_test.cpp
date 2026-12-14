#include "core/tabutask_names.h"
#include "script/game_data.h"
#include "script/script_engine.h"
#include "script/script_host.h"
#include "script/type_registry.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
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

} // namespace

int main() {
	using namespace vangers::script;

	std::string error;

	TypeRegistry registry;
	Check(registry.AddBase(TypeCategory::Item, "TEST_GUN", 2, &error), "add base item", error);
	Check(registry.AddBase(TypeCategory::Mech, "TestMech", 1, &error), "add base mech", error);
	Check(registry.AddBase(TypeCategory::World, "TestWorld", 1, &error), "add base world", error);

	TypeRecord beacon;
	beacon.category = TypeCategory::Object;
	beacon.name = "example:object/beacon";
	beacon.source_mod = "example";
	Check(registry.Register(beacon, &error), "register scripted object", error);

	TypeRecord alpha;
	alpha.category = TypeCategory::Object;
	alpha.name = "example:object/alpha";
	alpha.source_mod = "example";
	Check(registry.Register(alpha, &error), "register second scripted object", error);

	Check(!registry.IsSealed(), "registry is open before seal");
	Check(registry.Seal(&error), "seal registry", error);
	Check(registry.IsSealed(), "registry is sealed");
	Check(registry.Seal(&error), "seal is idempotent", error);

	const TypeRecord *gun = registry.Find(TypeCategory::Item, "TEST_GUN");
	Check(gun != nullptr, "find base item by short name");
	Check(gun != nullptr && gun->name == "base:item/TEST_GUN", "base item canonical name");
	Check(gun != nullptr && gun->runtime_id == 2, "base item runtime id");
	Check(gun != nullptr && gun->legacy_id == 2, "base item legacy id");
	Check(
		registry.Find(TypeCategory::Item, "base:item/TEST_GUN") == gun,
		"find base item by canonical name"
	);
	Check(registry.Find(TypeCategory::Item, 2) == gun, "find base item by runtime id");
	Check(registry.Find(TypeCategory::Mech, "TEST_GUN") == nullptr, "category lookup is isolated");
	Check(registry.LegacyId(TypeCategory::Item, "TEST_GUN") == 2, "legacy id lookup");

	const TypeRecord *alpha_record = registry.Find(TypeCategory::Object, "example:alpha");
	Check(alpha_record != nullptr, "find scripted type by namespace alias");
	Check(
		alpha_record != nullptr && alpha_record->runtime_id == 0x10000, "first scripted runtime id"
	);
	const TypeRecord *beacon_record = registry.Find(TypeCategory::Object, "example:object/beacon");
	Check(beacon_record != nullptr, "find scripted type by canonical name");
	Check(
		beacon_record != nullptr && beacon_record->runtime_id == 0x10001,
		"scripted runtime ids are sorted by name"
	);
	Check(registry.Count(TypeCategory::Object) == 2, "object count");
	Check(registry.List(TypeCategory::Object).size() == 2, "object list");
	Check(registry.List(TypeCategory::Object)[0].name == "example:object/alpha", "list order");
	Check(registry.SimHash() != 0, "sim hash is set");
	Check(registry.ContentHash() != 0, "content hash is set");

	TypeRecord after_seal;
	after_seal.category = TypeCategory::Object;
	after_seal.name = "example:object/after";
	after_seal.source_mod = "example";
	error.clear();
	Check(!registry.Register(after_seal, &error), "sealed registry rejects registration");
	Check(!error.empty(), "sealed registration error", error);

	TypeRegistry duplicate_registry;
	Check(
		duplicate_registry.AddBase(TypeCategory::Item, "A", 1, &error),
		"add first duplicate base",
		error
	);
	error.clear();
	Check(
		!duplicate_registry.AddBase(TypeCategory::Item, "A", 2, &error),
		"duplicate base name rejected"
	);
	Check(!error.empty(), "duplicate base error", error);

	TypeRegistry name_registry;
	error.clear();
	TypeRecord bad_name;
	bad_name.category = TypeCategory::Object;
	bad_name.name = "example:object/../bad";
	bad_name.source_mod = "example";
	Check(!name_registry.Register(bad_name, &error), "path traversal type rejected");
	Check(!error.empty(), "path traversal error", error);

	error.clear();
	TypeRecord reserved;
	reserved.category = TypeCategory::Object;
	reserved.name = "vangers:object/test";
	reserved.source_mod = "vangers";
	Check(!name_registry.Register(reserved, &error), "reserved namespace rejected");
	Check(!error.empty(), "reserved namespace error", error);

	TypeRegistry hash_a;
	Check(hash_a.AddBase(TypeCategory::Item, "A", 1, &error), "hash base A", error);
	Check(hash_a.Seal(&error), "seal hash A", error);
	TypeRegistry hash_b;
	Check(hash_b.AddBase(TypeCategory::Item, "A", 1, &error), "hash base B", error);
	Check(hash_b.Seal(&error), "seal hash B", error);
	Check(hash_a.SimHash() == hash_b.SimHash(), "sim hash is deterministic");
	Check(hash_a.ContentHash() == hash_b.ContentHash(), "content hash is deterministic");

	TypeRegistry hash_extra;
	Check(hash_extra.AddBase(TypeCategory::Item, "A", 1, &error), "hash extra base", error);
	TypeRecord extra;
	extra.category = TypeCategory::Object;
	extra.name = "example:object/extra";
	extra.source_mod = "example";
	Check(hash_extra.Register(extra, &error), "hash extra registration", error);
	Check(hash_extra.Seal(&error), "seal hash extra", error);
	Check(hash_a.SimHash() != hash_extra.SimHash(), "sim hash changes with the catalog");

	GameData data;
	const std::string directory = std::string(TEST_DATA_DIR) + "/game_data";
	Check(data.LoadDirectory(directory, &error), "load synthetic game data", error);
	Check(
		data.TypeCatalogError().empty(), "base type catalog has no error", data.TypeCatalogError()
	);
	Check(data.SealTypes(&error), "seal game data base catalog", error);
	const TypeRegistry &types = data.Types();
	Check(types.IsSealed(), "game data base catalog is sealed");
	Check(types.Count(TypeCategory::Item) == 2, "base item count");
	Check(types.Count(TypeCategory::Mech) == 3, "base mech count");
	Check(types.Count(TypeCategory::World) == 2, "base world count");
	Check(types.Count(TypeCategory::Town) == 2, "base town count");
	Check(types.Count(TypeCategory::Passage) == 2, "base passage count");
	Check(types.Count(TypeCategory::Bunch) == 1, "base bunch count");
	Check(types.Count(TypeCategory::Music) == 10, "base music count");
	Check(types.Count(TypeCategory::Effect) == 9, "base effect count");
	Check(types.Count(TypeCategory::Sound) == 9, "base sound count");
	Check(types.Count(TypeCategory::Bullet) == 8, "base bullet count");
	Check(
		types.Find(TypeCategory::Bullet, "base:bullet/laser") != nullptr,
		"base bullet canonical lookup"
	);
	Check(types.Count(TypeCategory::Tabutask) == 20, "base tabutask work count");
	Check(
		types.Find(TypeCategory::Tabutask, "base:tabutask/deliver") != nullptr,
		"base tabutask canonical lookup"
	);
	Check(types.Count(TypeCategory::Model) == 4, "base model count");
	Check(
		types.Find(TypeCategory::Model, "base:model/Bug") != nullptr, "base model canonical lookup"
	);
	Check(
		data.FindModel("Ctor") != nullptr && data.FindModel("Ctor")->model_id == 2,
		"base model lookup by name"
	);
	Check(
		data.FindModel("3") != nullptr && data.FindModel("3")->name == "OxidizeMonk",
		"base model lookup by id"
	);
	Check(
		data.FindSound("explosion") != nullptr && data.FindSound("explosion")->legacy_id == 7 &&
			data.FindSound("explosion")->file.empty(),
		"base sound catalog"
	);
	Check(
		data.FindEffect("explosion") != nullptr && data.FindEffect("explosion")->effect_id == 7,
		"base effect catalog"
	);
	Check(
		types.Find(TypeCategory::Effect, "base:effect/explosion") != nullptr,
		"base effect canonical lookup"
	);
	Check(
		data.FindMusic("ST_INTRO") != nullptr &&
			data.FindMusic("ST_INTRO")->file == "resource/music/track02.ogg",
		"base music catalog"
	);
	Check(
		types.Find(TypeCategory::Item, "base:item/TEST_GUN") != nullptr, "base catalog item lookup"
	);

	GameData packed;
	Check(packed.LoadDirectory(directory, &error), "load packed base data", error);
	std::vector<std::string> warnings;
	const std::string mods_directory = std::string(TEST_DATA_DIR) + "/type_packs/mods";
	Check(
		packed.LoadContentPacks(mods_directory, &warnings, &error), "load type content packs", error
	);
	Check(!warnings.empty(), "bad type packs are reported");
	bool bad_pack_warning = false;
	bool traversal_warning = false;
	for (const std::string &warning : warnings) {
		bad_pack_warning = bad_pack_warning || warning.find("bad") != std::string::npos ||
						   warning.find("example:beacon") != std::string::npos;
		traversal_warning =
			traversal_warning || warning.find("unsafe content path") != std::string::npos;
	}
	Check(bad_pack_warning, "duplicate pack is rejected");
	Check(traversal_warning, "path traversal is rejected");

	GameData legacy_sections;
	Check(legacy_sections.LoadDirectory(directory, &error), "load legacy sections base", error);
	std::vector<std::string> legacy_warnings;
	Check(
		legacy_sections.LoadContentPacks(
			std::string(TEST_DATA_DIR) + "/type_packs/legacy_sections/mods",
			&legacy_warnings,
			&error
		),
		"legacy section pack does not abort",
		error
	);
	bool legacy_section_warning = false;
	for (const std::string &warning : legacy_warnings) {
		if (warning.find("manifest_legacy_mod_schema_section") != std::string::npos) {
			legacy_section_warning = true;
		}
	}
	Check(legacy_section_warning, "schema 2 content rejects legacy sections");

	GameData legacy_mode_sections;
	Check(
		legacy_mode_sections.LoadDirectory(directory, &error),
		"load legacy mode sections base",
		error
	);
	std::vector<std::string> legacy_mode_warnings;
	Check(
		legacy_mode_sections.LoadContentPacks(
			std::string(TEST_DATA_DIR) + "/type_packs/legacy_sections_modes/mods",
			&legacy_mode_warnings,
			&error
		),
		"legacy game_modes pack does not abort",
		error
	);
	bool legacy_mode_warning = false;
	for (const std::string &warning : legacy_mode_warnings) {
		if (warning.find("manifest_legacy_mod_schema_section") != std::string::npos) {
			legacy_mode_warning = true;
		}
	}
	Check(legacy_mode_warning, "schema 2 content rejects legacy game_modes");
	Check(packed.Types().Count(TypeCategory::Object) == 1, "pack object count");
	Check(packed.Types().Count(TypeCategory::Effect) == 10, "pack effect count");
	Check(packed.Types().Count(TypeCategory::Item) == 3, "pack item count");
	Check(packed.Types().Count(TypeCategory::Mech) == 5, "pack mech count");
	Check(packed.Types().Count(TypeCategory::Music) == 11, "pack music count");
	Check(packed.Types().Count(TypeCategory::Sound) == 10, "pack sound count");
	Check(packed.Types().Count(TypeCategory::Message) == 1, "pack message count");
	Check(packed.Types().Count(TypeCategory::World) == 3, "pack world count");
	Check(packed.Types().Count(TypeCategory::Tabutask) == 22, "pack tabutask count");
	const std::vector<TabutaskOfferDefinition> offers = packed.ModTabutaskOffers();
	const auto scan_offer =
		std::find_if(offers.begin(), offers.end(), [](const TabutaskOfferDefinition &offer) {
			return offer.name == "example:tabutask/scan";
		});
	Check(
		offers.size() == 2 && offers[0].name == "example:tabutask/courier" &&
			offers[0].cash == 250 && offers[0].items.size() == 1 &&
			offers[0].items[0] == "TEST_GUN" && scan_offer != offers.end() &&
			scan_offer->work == "example:tabutask_work/scan",
		"pack tabutask offers are defined"
	);
	Check(packed.Types().Count(TypeCategory::Town) == 3, "pack town count");
	Check(
		packed.LoadedContentPacks() == std::vector<std::string>{"example"},
		"loaded content packs are reported"
	);
	const TypeRecord *packed_beacon = packed.Types().Find(TypeCategory::Object, "example:beacon");
	Check(packed_beacon != nullptr, "find packed object");
	Check(
		packed_beacon != nullptr && packed_beacon->name == "example:object/beacon",
		"packed object canonical name"
	);
	Check(packed_beacon != nullptr && packed_beacon->version == 2, "packed object version");
	Check(
		packed_beacon != nullptr && packed_beacon->source_mod == "example", "packed object source"
	);
	Check(
		packed.Types().Find(TypeCategory::Music, "example:theme") != nullptr, "find packed music"
	);
	Check(
		packed.FindMusic("example:theme") != nullptr &&
			packed.FindMusic("example:theme")->file == "resource/music/example.ogg",
		"packed music file"
	);
	Check(packed.FindMusic("example:music/theme") != nullptr, "packed music canonical lookup");
	Check(packed.FindMusic("base:music/ST_INTRO") != nullptr, "base music canonical lookup");
	Check(packed.FindMusic("2") != nullptr, "base music track lookup");
	Check(packed.Types().Find(TypeCategory::Sound, "example:beep") != nullptr, "find packed sound");
	Check(
		packed.FindSound("example:beep") != nullptr &&
			packed.FindSound("example:beep")->file == "resource/sound/example.wav",
		"packed sound file"
	);
	Check(packed.FindSound("example:sound/beep") != nullptr, "packed sound canonical lookup");
	Check(packed.FindSound("base:sound/explosion") != nullptr, "base sound canonical lookup");
	const std::vector<SoundDefinition> sound_mods = packed.ModSounds();
	Check(
		sound_mods.size() == 1 && sound_mods[0].name == "example:beep",
		"packed sound is exposed for live adapters"
	);
	const EffectDefinition *example_effect = packed.FindEffect("example:spark");
	Check(example_effect != nullptr && example_effect->effect_id == 5, "packed effect is defined");
	Check(packed.FindEffect("example:effect/spark") != nullptr, "packed effect canonical lookup");
	const std::vector<EffectDefinition> effect_mods = packed.ModEffects();
	Check(
		effect_mods.size() == 1 && effect_mods[0].name == "example:spark",
		"packed effect is exposed for live adapters"
	);
	const MessageDefinition *example_message = packed.FindMessage("example:warning");
	Check(
		example_message != nullptr && example_message->type == 7 &&
			example_message->lines.size() == 1 && example_message->lines[0].time == 60 &&
			example_message->lines[0].color == 175 &&
			example_message->lines[0].en == "Example warning",
		"packed message is defined"
	);
	const std::vector<MessageDefinition> message_mods = packed.ModMessages();
	Check(
		message_mods.size() == 1 && message_mods[0].name == "example:warning",
		"packed message is exposed for live adapters"
	);
	const ItemDefinition *example_item = packed.FindItem("example:corn");
	Check(
		example_item != nullptr && example_item->status == 5 && example_item->size == 1 &&
			example_item->shop == "TestTown" && example_item->price == 120 &&
			example_item->sell_price == 40,
		"packed item is defined with shop pricing"
	);
	const TypeRecord *example_gate = packed.Types().Find(TypeCategory::Engine, "example:gate");
	Check(
		example_gate != nullptr && example_gate->model == "vxod10" &&
			example_gate->engine_mode == 1 && example_gate->open_time == 2 &&
			example_gate->close_time == 3 && example_gate->active_phase == 1 &&
			example_gate->deactive_phase == 0 && example_gate->sound_id == 4 &&
			example_gate->lock_flag == 2,
		"packed engine state fields are defined"
	);
	const TypeRecord *example_tool = packed.Types().Find(TypeCategory::Device, "example:tool");
	Check(
		example_tool != nullptr && example_tool->template_name == "CRUSTEST_CANNON" &&
			example_tool->item_name == "example:corn" && example_tool->device_energy == 5 &&
			example_tool->device_cooldown == 2 && example_tool->device_ammo == 10,
		"packed device rules are defined"
	);
	const MechDefinition *example_mech = packed.FindMech("example:runner");
	Check(
		example_mech != nullptr && example_mech->model == "OxidizeMonk" &&
			example_mech->price == 1200,
		"packed mech is defined"
	);
	const MechDefinition *example_builder = packed.FindMech("example:builder");
	Check(
		example_builder != nullptr && example_builder->category == 2 && example_builder->type == 4,
		"packed constructor mech is defined"
	);
	Check(
		packed.Types().Find(TypeCategory::World, "example:testworld") != nullptr,
		"find packed world"
	);
	const WorldDefinition *replaced_world = packed.FindWorld("TestWorld");
	Check(
		replaced_world != nullptr && replaced_world->x_power == 4 && replaced_world->y_power == 5,
		"packed world replaces the base sizes"
	);
	const std::vector<WorldDefinition> world_mods = packed.ModWorlds();
	Check(
		world_mods.size() == 1 && world_mods[0].name == "TestWorld",
		"packed world is exposed for live adapters"
	);
	Check(
		packed.Types().Find(TypeCategory::Town, "example:capital") != nullptr, "find packed town"
	);
	const TownDefinition *replaced_town = packed.FindTown("TestTown");
	Check(
		replaced_town != nullptr && replaced_town->x == 5 && replaced_town->y == 6,
		"packed town replaces the base position"
	);
	const std::vector<TownDefinition> town_mods = packed.ModTowns();
	Check(
		town_mods.size() == 1 && town_mods[0].name == "TestTown",
		"packed town is exposed for live adapters"
	);
	Check(packed.Types().Count(TypeCategory::Passage) == 3, "pack passage count");
	const std::vector<PassageDefinition> passage_mods = packed.ModPassages();
	Check(
		passage_mods.size() == 1 && passage_mods[0].name == "example:loop",
		"packed passage is exposed for live adapters"
	);
	Check(packed.FindPassage("TestWorld", "TestWorld") != nullptr, "packed passage route lookup");
	Check(packed.SealTypes(&error), "seal packed types", error);
	Check(
		packed.FindTabutaskWorkId("example:tabutask_work/scan") ==
			static_cast<int>(vangers::core::kNamedTabutaskCount),
		"pack tabutask work gets a deterministic id"
	);
	Check(
		packed.FindTabutaskWorkName(static_cast<int>(vangers::core::kNamedTabutaskCount)) !=
				nullptr &&
			std::string(
				packed.FindTabutaskWorkName(static_cast<int>(vangers::core::kNamedTabutaskCount))
			) == "example:tabutask_work/scan",
		"pack tabutask work name round-trips"
	);
	Check(packed_beacon != nullptr && packed_beacon->runtime_id >= 0x10000, "packed runtime id");
	error.clear();
	Check(
		!packed.LoadContentPacks(mods_directory, nullptr, &error),
		"content packs cannot load after seal"
	);
	Check(!error.empty(), "sealed pack error", error);

	GameData dependency;
	Check(dependency.LoadDirectory(directory, &error), "load dependency base data", error);
	std::vector<std::string> dependency_warnings;
	Check(
		dependency.LoadContentPacks(
			std::string(TEST_DATA_DIR) + "/type_packs/dependency/mods", &dependency_warnings, &error
		),
		"load dependency packs",
		error
	);
	Check(dependency_warnings.empty(), "dependency packs load cleanly");
	Check(
		dependency.LoadedContentPacks() == std::vector<std::string>{"z_base", "a_dependent"},
		"dependencies load before dependents"
	);
	Check(
		dependency.Types().Find(TypeCategory::Object, "z_base:base") != nullptr,
		"dependency type is registered"
	);
	Check(
		dependency.Types().Find(TypeCategory::Object, "a_dependent:beacon") != nullptr,
		"dependent type is registered"
	);
	Check(dependency.SealTypes(&error), "seal dependency types", error);

	GameData broken;
	Check(broken.LoadDirectory(directory, &error), "load broken base data", error);
	std::vector<std::string> broken_warnings;
	Check(
		broken.LoadContentPacks(
			std::string(TEST_DATA_DIR) + "/type_packs/broken/mods", &broken_warnings, &error
		),
		"broken packs do not fail startup",
		error
	);
	auto has_warning = [&](const char *needle) {
		return std::any_of(
			broken_warnings.begin(), broken_warnings.end(), [&](const std::string &warning) {
				return warning.find(needle) != std::string::npos;
			}
		);
	};
	Check(has_warning("unknown dependency not_there"), "missing dependency is reported");
	Check(has_warning("dependency cycle"), "dependency cycle is reported");
	Check(has_warning("dependency bad_pack failed"), "failed dependency is reported");
	Check(has_warning("unknown capability telepathy"), "unknown capability is reported");
	Check(has_warning("require the content capability"), "content capability is required");
	Check(has_warning("dependency g_disabled is disabled"), "disabled dependency is reported");
	Check(has_warning("requires API 999"), "unsupported API is reported");
	Check(has_warning("unknown section widgets"), "unknown pack section is reported");
	Check(has_warning("version is out of range"), "bad type version is reported");
	Check(has_warning("j_bad_manifest"), "malformed manifest is reported");
	Check(has_warning("name must match"), "manifest name mismatch is reported");
	Check(has_warning("status is out of range"), "bad item status is reported");
	Check(has_warning("size must be 0..3"), "bad item size is reported");
	Check(has_warning("music file must be an .ogg"), "bad music file is reported");
	Check(has_warning("sound file must be a .wav"), "bad sound file is reported");
	Check(has_warning("effect_id is out of range"), "bad effect id is reported");
	Check(has_warning("color is out of range"), "bad message color is reported");
	Check(has_warning("model must be a safe name"), "unsafe mech model is rejected");
	Check(has_warning("unknown world Missing"), "bad passage world is reported");
	Check(has_warning("type is out of range"), "bad mech type is reported");
	Check(has_warning("unknown replacement world"), "bad world replacement is reported");
	Check(has_warning("unknown replacement town"), "bad town replacement is reported");
	Check(broken.ModItems().empty(), "failed item pack leaves no definitions");
	Check(broken.ModMechs().empty(), "failed mech pack leaves no definitions");
	Check(broken.Types().Count(TypeCategory::Object) == 2, "object.spawn packs load");
	Check(
		broken.Types().Find(TypeCategory::Object, "m_ok:ok") != nullptr,
		"unrelated pack still loads"
	);
	Check(
		broken.LoadedContentPacks() == std::vector<std::string>{"e_object_spawn", "m_ok"},
		"object.spawn and unrelated packs are listed"
	);

	GameData item_packs;
	Check(item_packs.LoadDirectory(directory, &error), "load item pack base data", error);
	std::vector<std::string> item_warnings;
	Check(
		item_packs.LoadContentPacks(
			std::string(TEST_DATA_DIR) + "/type_packs/items/mods", &item_warnings, &error
		),
		"load item packs",
		error
	);
	Check(item_warnings.empty(), "item packs load cleanly");
	const ItemDefinition *packed_item = item_packs.FindItem("itemmod:corn");
	Check(packed_item != nullptr, "find packed item");
	Check(packed_item != nullptr && packed_item->type == 500, "packed item type");
	Check(packed_item != nullptr && packed_item->status == 5, "packed item status");
	Check(
		packed_item != nullptr && packed_item->size == 1 && packed_item->count == 2,
		"packed item size/count"
	);
	Check(
		packed_item != nullptr && packed_item->param1 == 7 && packed_item->param2 == 9,
		"packed item params"
	);
	Check(
		item_packs.Types().Find(TypeCategory::Item, "itemmod:corn") != nullptr,
		"packed item type is registered"
	);
	const std::vector<ItemDefinition> item_mods = item_packs.ModItems();
	Check(
		item_mods.size() == 1 && item_mods[0].name == "itemmod:corn",
		"packed item is exposed for live adapters"
	);
	const MechDefinition *packed_mech = item_packs.FindMech("itemmod:runner");
	Check(packed_mech != nullptr, "find packed mech");
	Check(
		packed_mech != nullptr && packed_mech->type == 1 && packed_mech->category == 0,
		"packed mech type/category"
	);
	Check(packed_mech != nullptr && packed_mech->model == "OxidizeMonk", "packed mech model");
	Check(
		packed_mech != nullptr && packed_mech->price == 1200 && packed_mech->sell_price == 400,
		"packed mech prices"
	);
	Check(
		packed_mech != nullptr && packed_mech->box[0] == 1 && packed_mech->box[3] == 4,
		"packed mech box"
	);
	const std::vector<MechDefinition> mech_mods = item_packs.ModMechs();
	Check(
		mech_mods.size() == 1 && mech_mods[0].name == "itemmod:runner",
		"packed mech is exposed for live adapters"
	);

	// Deterministic mutation smoke test: malformed packs must never throw or
	// abort startup. Truncations and token replacements cover the TOML and
	// schema boundaries without a separate fuzzing binary.
	const std::filesystem::path fuzz_root =
		std::filesystem::temp_directory_path() /
		("vangers_type_fuzz_" +
			std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	const std::filesystem::path fuzz_mod = fuzz_root / "mods" / "fuzz";
	const std::filesystem::path fuzz_pack = fuzz_mod / "content" / "types.toml";
	std::error_code fuzz_ec;
	std::filesystem::create_directories(fuzz_mod / "content", fuzz_ec);
	Check(!fuzz_ec, "create fuzz pack directory", fuzz_ec.message());
	if (!fuzz_ec) {
		{
			std::ofstream output(fuzz_mod / "mod.toml", std::ios::binary);
			output << "name = \"fuzz\"\n"
					  "capabilities = [\"content\"]\n"
					  "content = [\"content/types.toml\"]\n";
		}
		const std::string valid_pack = "[[objects]]\n"
									   "name = \"fuzz:beacon\"\n"
									   "version = 1\n";
		std::vector<std::string> mutations = {
			"",
			std::string("\x00\x01\xff", 3),
			"[[objects]]\n",
			"[[objects]]\nname =\n",
			"[[objects]]\nname = 1\n",
			"[[objects]]\nname = \"\"\n",
			"[[objects]]\nname = \"fuzz:beacon\"\nversion = -1\n",
			"[[objects]]\nname = \"fuzz:beacon\"\nversion = 99999999999999999999\n",
			"[[objects]]\nname = \"fuzz:beacon\"\nlegacy_id = 0\n",
			"[[objects]]\nname = \"fuzz:beacon\"\nversion = \"one\"\n",
			"[[objects]]\nname = \"fuzz:beacon\"\n"
			"[[objects]]\nname = \"fuzz:beacon\"\n",
			"[[unknown]]\nname = \"fuzz:beacon\"\n",
			"api_version = 0\n[[objects]]\nname = \"fuzz:beacon\"\n",
			"api_version = 999\n[[objects]]\nname = \"fuzz:beacon\"\n",
			"[[music]]\nname = \"fuzz:theme\"\n",
			"[[effects]]\nname = \"fuzz:fx\"\neffect_id = 999\n",
			"[[messages]]\nname = \"fuzz:msg\"\ntype = 1\nlines = []\n",
			"[[messages]]\nname = \"fuzz:msg\"\ntype = 1\n"
			"lines = [{ time = 1, color = 1 }]\n",
			"[[passages]]\nname = \"fuzz:passage\"\nfrom = \"missing\"\n"
			"to = \"TestWorld\"\nx = 0\ny = 0\n",
			"[[sounds]]\nname = \"fuzz:sound\"\nfile = \"../evil.wav\"\n",
			"[[worlds]]\nname = \"fuzz:world\"\nreplace = \"TestWorld\"\n"
			"x_power = 99\ny_power = 1\n",
			"[[towns]]\nname = \"fuzz:town\"\nreplace = \"TestTown\"\n"
			"x = 999999\ny = 0\n",
			"[[objects]]\nname = \"fuzz:beacon\"\n# " + std::string(2048, 'x') + "\n",
		};
		for (std::size_t cut = 0; cut < valid_pack.size(); cut += 5) {
			mutations.push_back(valid_pack.substr(0, cut));
		}
		mutations.push_back(valid_pack + "[[objects]]\nname = \"fuzz:beacon\"\n");

		std::size_t fuzz_failures = 0;
		for (std::size_t index = 0; index < mutations.size(); ++index) {
			std::ofstream output(fuzz_pack, std::ios::binary | std::ios::trunc);
			output.write(
				mutations[index].data(), static_cast<std::streamsize>(mutations[index].size())
			);
			output.close();

			GameData fuzz;
			std::string fuzz_error;
			if (!fuzz.LoadDirectory(directory, &fuzz_error)) {
				++fuzz_failures;
				continue;
			}
			std::vector<std::string> fuzz_warnings;
			if (!fuzz.LoadContentPacks(
					(fuzz_root / "mods").string(), &fuzz_warnings, &fuzz_error
				)) {
				++fuzz_failures;
			}
		}
		Check(fuzz_failures == 0, "mutated packs never abort startup");

		// Resource limits: oversized manifests/content files, too many
		// definitions and oversized lists are skipped without partial types.
		const std::filesystem::path limits_root = fuzz_root / "limits" / "mods";
		auto write_limits_manifest = [&](const char *name, const std::string &body) {
			const std::filesystem::path dir = limits_root / name;
			std::filesystem::create_directories(dir / "content", fuzz_ec);
			std::ofstream output(dir / "mod.toml", std::ios::binary);
			output << "name = \"" << name << "\"\n" << body;
		};

		{
			const std::filesystem::path dir = limits_root / "oversize_manifest";
			std::filesystem::create_directories(dir, fuzz_ec);
			std::ofstream output(dir / "mod.toml", std::ios::binary);
			output << "name = \"oversize_manifest\"\n# " << std::string(300 * 1024, 'x') << "\n";
		}
		{
			write_limits_manifest(
				"oversize_content",
				"capabilities = [\"content\"]\n"
				"content = [\"content/types.toml\"]\n"
			);
			const std::filesystem::path content =
				limits_root / "oversize_content" / "content" / "types.toml";
			std::ofstream output(content, std::ios::binary);
			output << "[[objects]]\nname = \"limit:object/big\"\n";
			output.close();
			std::filesystem::resize_file(content, 16u * 1024u * 1024u + 1u, fuzz_ec);
		}
		{
			std::string content = "capabilities = [\"content\"]\ncontent = [";
			for (int index = 0; index < 65; ++index) {
				if (index != 0) {
					content += ", ";
				}
				content += "\"content/file" + std::to_string(index) + ".toml\"";
			}
			content += "]\n";
			write_limits_manifest("many_paths", content);
		}
		{
			write_limits_manifest(
				"many_definitions",
				"capabilities = [\"content\"]\n"
				"content = [\"content/types.toml\"]\n"
			);
			std::ofstream output(
				limits_root / "many_definitions" / "content" / "types.toml", std::ios::binary
			);
			for (int index = 0; index < 4097; ++index) {
				output << "[[objects]]\nname = \"many_definitions:object/" << index << "\"\n";
			}
		}
		{
			write_limits_manifest(
				"unsafe_path",
				"capabilities = [\"content\"]\n"
				"content = [\"content\\\\types.toml\"]\n"
			);
		}

		GameData limited;
		std::string limit_error;
		Check(
			limited.LoadDirectory(directory, &limit_error), "load limited base data", limit_error
		);
		std::vector<std::string> limit_warnings;
		Check(
			limited.LoadContentPacks(limits_root.string(), &limit_warnings, &limit_error),
			"limited packs do not abort startup",
			limit_error
		);
		auto has_limit_warning = [&](const char *needle) {
			for (const std::string &warning : limit_warnings) {
				if (warning.find(needle) != std::string::npos) {
					return true;
				}
			}
			return false;
		};
		std::string limit_details;
		for (const std::string &warning : limit_warnings) {
			limit_details += warning + "\n";
		}
		Check(
			has_limit_warning("manifest is too large"),
			"oversized manifest is skipped",
			limit_details
		);
		Check(
			has_limit_warning("content file is too large"),
			"oversized content is skipped",
			limit_details
		);
		Check(
			has_limit_warning("content list is too long"),
			"long content list is skipped",
			limit_details
		);
		Check(
			has_limit_warning("too many definitions"), "definition cap is enforced", limit_details
		);
		Check(
			has_limit_warning("unsafe content path"),
			"unsafe content path is skipped",
			limit_details
		);
		Check(limited.ModItems().empty(), "limited packs add no items");
		Check(limited.ModMechs().empty(), "limited packs add no mechs");
		Check(
			limited.Types().Count(TypeCategory::Object) == 0, "limited packs leave no partial types"
		);
		Check(limited.Items().size() == 2, "limited packs keep base data");

		std::filesystem::remove_all(fuzz_root, fuzz_ec);
	}

	data.SetExtTypesEnabled(true);
	ScriptEngine engine;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(data.RegisterLua(engine, &error), "register game data with types", error);
	Check(
		engine.LoadString(
			"assert(type(vangers.content.types) == 'table', 'types table'); "
			"assert(vangers.content.types.sealed() == true, 'sealed'); "
			"assert(vangers.content.types.count('item') == 2, 'item count'); "
			"local gun = vangers.content.types.get('item', 'TEST_GUN'); "
			"assert(gun ~= nil, 'get short name'); "
			"assert(gun.name == 'base:item/TEST_GUN', 'canonical name'); "
			"assert(gun.category == 'item', 'category'); "
			"assert(gun.source == 'base', 'source'); "
			"assert(gun.legacy_id == 1, 'legacy id'); "
			"assert(gun.runtime_id == 1, 'runtime id'); "
			"assert(vangers.content.types.get('item', 'base:item/TEST_GUN').name == gun.name, "
			"'canonical get'); "
			"assert(vangers.content.types.get('item', 'base:TEST_GUN').name == gun.name, "
			"'base alias get'); "
			"assert(vangers.content.types.exists('item', 'TEST_GUN'), 'exists'); "
			"assert(vangers.content.types.legacy_id('item', 'TEST_GUN') == 1, 'legacy_id'); "
			"assert(vangers.content.types.count('world') == 2, 'world count'); "
			"assert(vangers.content.types.get('world', 'TestWorld').legacy_id == 1, 'world id'); "
			"assert(vangers.content.types.count('bunch') == 1, 'bunch count'); "
			"assert(vangers.content.types.get('bunch', 'Eleepods') ~= nil, 'bunch lookup'); "
			"assert(vangers.content.types.count('music') == 10, 'music count'); "
			"assert(vangers.content.types.get('music', 'ST_INTRO') ~= nil, 'music lookup'); "
			"local list = vangers.content.types.list('item'); "
			"assert(#list == 2, 'list length'); "
			"assert(list[1].name < list[2].name, 'list order'); "
			"assert(vangers.content.types.sim_hash() ~= 0, 'sim hash'); "
			"assert(vangers.content.types.content_hash() ~= 0, 'content hash'); "
			"assert(#vangers.content.types.categories() == 17, 'categories'); "
			"assert(vangers.content.types.count('model') == 4, 'model count'); "
			"assert(vangers.content.types.get('model', 'Ctor').legacy_id == 2, 'model id'); "
			"local ok = pcall(function() vangers.content.types.extra = 1 end); "
			"assert(not ok, 'types are read-only'); "
			"local ok2 = pcall(function() gun.name = 'x' end); "
			"assert(not ok2, 'records are read-only')",
			"types lua",
			&error
		),
		"types are visible in Lua",
		error
	);
	engine.Shutdown();

	GameData lua_pending;
	Check(lua_pending.LoadDirectory(directory, &error), "load Lua pending data", error);
	lua_pending.SetExtTypesEnabled(true);
	ScriptEngine lua_engine;
	Check(lua_engine.Initialize(&error), "initialize Lua pending engine", error);
	Check(lua_pending.RegisterLua(lua_engine, &error), "register Lua pending data", error);
	ScriptHost lua_host(lua_engine, TEST_SCRIPTS_DIR);
	Check(lua_host.Load("data/content.lua", &error), "load content module", error);
	Check(
		lua_engine.LoadString(
			"local ok, err = vangers.content.register({ objects = { "
			"{ name = 'lua:beacon', version = 3 } } }); "
			"assert(ok, err); "
			"assert(vangers.content.find('object', 'lua:beacon').version == 3, "
			"'lua content registry')",
			"lua content type",
			&error
		),
		"Lua content pack registers a type",
		error
	);
	Check(lua_pending.SealTypes(&error), "seal Lua pending types", error);
	const TypeRecord *lua_beacon = lua_pending.Types().Find(TypeCategory::Object, "lua:beacon");
	Check(lua_beacon != nullptr, "find Lua-registered type");
	Check(
		lua_beacon != nullptr && lua_beacon->name == "lua:object/beacon",
		"Lua-registered canonical name"
	);
	Check(lua_beacon != nullptr && lua_beacon->version == 3, "Lua-registered version");
	lua_engine.Shutdown();

	GameData off;
	Check(off.LoadDirectory(directory, &error), "load data for opt-out", error);
	ScriptEngine off_engine;
	Check(off_engine.Initialize(&error), "initialize opt-out engine", error);
	Check(off.RegisterLua(off_engine, &error), "register opt-out data", error);
	Check(
		off_engine.LoadString(
			"assert(vangers.content.types == nil, 'types are off by default')", "types opt-out", &error
		),
		"types are opt-in",
		error
	);
	off_engine.Shutdown();

	return failures == 0 ? 0 : 1;
}
