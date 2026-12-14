#ifndef VANGERS_SCRIPT_GAME_DATA_H
#define VANGERS_SCRIPT_GAME_DATA_H

#include "core/world_types.h"
#include "script/game_mode.h"
#include "script/type_registry.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace vangers::script {

using TownKind = core::TownKind;

class ScriptEngine;

struct ItemDefinition {
	std::string name;
	int type = 0;
	// Live uvs item status (UVS_ITEM_STATUS 1..8). Legacy script items may
	// leave this at -1 and use `type` as their numeric key.
	int status = -1;
	int steeler_full = 0;
	int steeler_empty = 0;
	int size = 0;
	int count = 0;
	int param1 = 0;
	int param2 = 0;
	// Optional legacy shop integration. `shop` is "all", a town name, or empty
	// (not sold). Prices are whole credits.
	std::string shop;
	int price = 0;
	int sell_price = 0;
};

struct MusicDefinition {
	std::string name;
	std::string file;
	int legacy_id = -1;
};

struct SoundDefinition {
	std::string name;
	std::string file;
	int legacy_id = -1;
};

struct EffectDefinition {
	std::string name;
	// Existing particle effect id (EFF_* 0..255); -1 means behavior-only.
	int effect_id = -1;
};

struct BulletDefinition {
	std::string name;
	int bullet_id = 0;
};

struct TabutaskDefinition {
	std::string name;
	int work_id = 0;
};

struct ModelDefinition {
	std::string name;
	int model_id = 0;
};

struct TabutaskOfferDefinition {
	std::string name; // canonical pack record, e.g. example:tabutask/courier
	std::string town;
	std::string world;
	std::string target;
	std::string target_town;
	std::string work;
	std::string race_mech;
	int cash = 0;
	int luck = 0;
	int cycle = 0;
	int priority = 0;
	int param = 0;
	int race_start = 0;
	std::vector<std::string> items;
	std::vector<int> counts;
	std::vector<int> flags;
};

struct MessageLineDefinition {
	int time = 0;
	int color = 0;
	std::string en;
	std::string ru;
};

struct MessageDefinition {
	std::string name;
	int type = 0;
	std::vector<MessageLineDefinition> lines;
};

struct MechDefinition {
	std::string name;
	std::string model;
	int type = 0;
	int price = 0;
	int sell_price = 0;
	int box[4] = {};
	int max_speed = 0;
	int max_armor = 0;
	int max_energy = 0;
	int delta_energy = 0;
	int drop_energy = 0;
	int drop_time = 0;
	int max_fire = 0;
	int max_water = 0;
	int max_oxigen = 0;
	int max_fly = 0;
	int max_damage = 0;
	int max_teleport = 0;
	int category = 0; // 0 = main, 1 = ruffa, 2 = constructor
};

struct WorldDefinition {
	std::string name;
	int x_power = 0;
	int y_power = 0;
	bool add = false;
	std::string template_name;
	int light[3] = {205, 256, 160};
};

struct PriceDefinition {
	int buy = 0;
	int sell = 0;
};

struct TradeDefinition {
	std::string item;
	std::string target_town;
};

struct TownDefinition {
	std::string name;
	std::string world;
	TownKind kind = TownKind::Spot;
	int x = 0;
	int y = 0;
	std::string treasure;
	std::string bios;
	int cycle_count = 0;
	std::vector<std::string> cycle_names;
	std::vector<TradeDefinition> trades;
	std::vector<std::string> demands;
	bool add = false;
	std::string template_name;
};

struct PassageDefinition {
	std::string name;
	std::string from_world;
	std::string to_world;
	int x = 0;
	int y = 0;
};

// Read-only loader for the legacy .prm gameplay data. The game keeps using
// its existing structures; this class is the bridge that exposes the same
// data to Lua without giving scripts mutable access.
class GameData {
  public:
	bool LoadDirectory(const std::string &directory, std::string *error = nullptr);
	bool RegisterLua(ScriptEngine &engine, std::string *error = nullptr);
	void Clear();

	// Adds a script/mod-defined item without invalidating pointers into the
	// loaded .prm vector. Names and types must be unique across both sets.
	bool DefineItem(const ItemDefinition &item, std::string *error = nullptr);
	bool DefineMech(const MechDefinition &mech, std::string *error = nullptr);
	std::size_t ItemCount() const noexcept {
		return items_.size() + mod_items_.size();
	}
	// Mod-defined items in deterministic (sorted-name) order. Live adapters use
	// this to append entries without depending on unordered_map iteration.
	std::vector<ItemDefinition> ModItems() const;
	std::vector<MechDefinition> ModMechs() const;
	std::vector<SoundDefinition> ModSounds() const;
	const std::vector<SoundDefinition> &BaseSounds() const noexcept {
		return base_sounds_;
	}
	const std::vector<BulletDefinition> &BaseBullets() const noexcept {
		return base_bullets_;
	}
	const std::vector<TabutaskDefinition> &BaseTabutasks() const noexcept {
		return base_tabutasks_;
	}
	const std::vector<ModelDefinition> &BaseModels() const noexcept {
		return base_models_;
	}
	const ModelDefinition *FindModel(std::string_view key) const;
	const BulletDefinition *FindBullet(std::string_view key) const;
	std::vector<TabutaskOfferDefinition> ModTabutaskOffers() const;
	std::vector<EffectDefinition> ModEffects() const;
	const std::vector<EffectDefinition> &BaseEffects() const noexcept {
		return base_effects_;
	}
	const EffectDefinition *FindEffect(std::string_view key) const;
	// Mod-defined effect aliases only; base names keep their explicit
	// effect_id/legacy playback path.
	const EffectDefinition *FindModEffect(std::string_view key) const;
	std::vector<MessageDefinition> ModMessages() const;
	const MessageDefinition *FindMessage(std::string_view key) const;
	// Data-only world replacements in deterministic (target-name) order. Each
	// entry keeps the legacy world name in `name`; live adapters patch the
	// existing uvs world slot instead of adding a new one.
	std::vector<WorldDefinition> ModWorlds() const;
	// Data-only town position replacements in deterministic (target-name)
	// order. Entries keep the legacy town name in `name`; the world, kind and
	// trade lists stay owned by the base definition.
	std::vector<TownDefinition> ModTowns() const;
	std::vector<PassageDefinition> ModPassages() const;

	// Loads startup-only type packs from `mods/<name>/mod.toml` before
	// SealTypes(). A malformed pack is skipped and reported in warnings; a
	// failed pack never leaves a partial type registration behind.
	bool LoadContentPacks(
		const std::string &mods_directory,
		std::vector<std::string> *warnings = nullptr,
		std::string *error = nullptr
	);
	bool SealTypes(std::string *error = nullptr);
	bool RegisterType(const TypeRecord &record, std::string *error = nullptr);
	bool ModHasCapability(std::string_view mod, std::string_view capability) const;
	const std::vector<std::string> &ContentPackWarnings() const noexcept {
		return content_pack_warnings_;
	}
	// Names of content packs whose types loaded successfully, in dependency
	// order. Packs without a `content` array are not listed.
	const std::vector<std::string> &LoadedContentPacks() const noexcept {
		return loaded_content_packs_;
	}

	// Opt-in publication of the sealed base type catalog as vangers.content.types.
	// The default is off until the extensible-type phases are accepted.
	void SetExtTypesEnabled(bool enabled) noexcept {
		ext_types_enabled_ = enabled;
	}
	bool ExtTypesEnabled() const noexcept {
		return ext_types_enabled_;
	}
	const TypeRegistry &Types() const noexcept {
		return types_;
	}
	// Mod-declared game modes from content packs. The registry is filled
	// together with the type catalog and carries no Lua behavior.
	const GameModeRegistry &GameModes() const noexcept {
		return game_modes_;
	}
	const GameModeDefinition *FindGameMode(std::string_view name) const {
		return game_modes_.Find(name);
	}
	const std::string &TypeCatalogError() const noexcept {
		return type_catalog_error_;
	}

	bool IsLoaded() const noexcept {
		return loaded_;
	}

	const std::vector<ItemDefinition> &Items() const noexcept {
		return items_;
	}
	const std::vector<MusicDefinition> &Music() const noexcept {
		return music_;
	}
	const MusicDefinition *FindMusic(std::string_view key) const;
	const SoundDefinition *FindSound(std::string_view key) const;
	const std::vector<MechDefinition> &Mechs() const noexcept {
		return mechs_;
	}
	const std::vector<WorldDefinition> &Worlds() const noexcept {
		return worlds_;
	}
	const std::unordered_map<std::string, std::unordered_map<std::string, PriceDefinition>> &
	Prices() const noexcept {
		return prices_;
	}
	const std::vector<TownDefinition> &Towns() const noexcept {
		return towns_;
	}
	const std::vector<PassageDefinition> &Passages() const noexcept {
		return passages_;
	}

	// Resolves a pack-defined tabutask work name. Base names resolve to their
	// legacy ids; pack works get deterministic ids after the base range once
	// the catalog is sealed.
	int FindTabutaskWorkId(std::string_view name) const;
	const char *FindTabutaskWorkName(int id) const;
	const std::vector<std::string> &ModTabutaskWorks() const noexcept {
		return mod_tabutask_work_names_;
	}

	const ItemDefinition *FindItem(std::string_view key) const;
	const MechDefinition *FindMech(std::string_view key) const;
	const WorldDefinition *FindWorld(std::string_view key) const;
	const TownDefinition *FindTown(std::string_view name) const;
	const PassageDefinition *FindPassage(std::string_view from, std::string_view to) const;
	const PriceDefinition *FindPrice(std::string_view town, std::string_view item) const;
	// Breadth-first route over the passage graph. Returns the world names from
	// `from` to `to` (inclusive), or an empty vector when no route exists.
	std::vector<std::string> FindWorldRoute(std::string_view from, std::string_view to) const;
	// First escave in a world, used as the world/compass main town.
	const TownDefinition *FindMainTown(std::string_view world) const;

  private:
	bool LoadItems(const std::string &path, std::string *error);
	bool LoadBaseMusic();
	bool LoadBaseEffects();
	bool LoadBaseSounds();
	bool LoadBaseBullets();
	bool LoadBaseTabutasks();
	bool LoadBaseModels(const std::string &path, std::string *error = nullptr);
	bool LoadMechs(const std::string &path, std::string *error);
	bool LoadWorlds(const std::string &path, std::string *error);
	bool LoadTownFile(const std::string &path, TownKind kind, std::string *error);
	bool LoadBunches(const std::string &path, std::string *error);
	bool LinkTownTrades(std::string *error);
	bool LoadPassages(const std::string &path, std::string *error);
	bool LoadPrices(const std::string &path, std::string *error);
	TownDefinition *FindTownMutable(std::string_view name);

	std::vector<ItemDefinition> items_;
	std::vector<MusicDefinition> music_;
	std::vector<EffectDefinition> base_effects_;
	std::vector<SoundDefinition> base_sounds_;
	std::vector<BulletDefinition> base_bullets_;
	std::vector<TabutaskDefinition> base_tabutasks_;
	std::vector<ModelDefinition> base_models_;
	std::unordered_map<std::string, std::size_t> model_names_;
	std::unordered_map<std::string, TabutaskOfferDefinition> mod_tabutask_offers_;
	std::vector<std::string> mod_tabutask_work_names_;
	std::unordered_map<std::string, int> mod_tabutask_work_ids_;
	std::vector<MechDefinition> mechs_;
	std::vector<WorldDefinition> worlds_;
	std::vector<TownDefinition> towns_;
	std::vector<PassageDefinition> passages_;
	std::unordered_map<std::string, std::size_t> item_names_;
	std::unordered_map<std::string, std::size_t> music_names_;
	std::unordered_map<std::string, std::size_t> mech_names_;
	std::unordered_map<std::string, std::size_t> world_names_;
	std::unordered_map<std::string, std::size_t> town_names_;
	std::unordered_map<std::string, std::unordered_map<std::string, PriceDefinition>> prices_;
	std::unordered_map<std::string, ItemDefinition> mod_items_;
	std::unordered_map<std::string, MechDefinition> mod_mechs_;
	std::unordered_map<std::string, MusicDefinition> mod_music_;
	std::unordered_map<std::string, SoundDefinition> mod_sounds_;
	std::unordered_map<std::string, EffectDefinition> mod_effects_;
	std::unordered_map<std::string, MessageDefinition> mod_messages_;
	std::unordered_map<std::string, WorldDefinition> mod_worlds_;
	std::unordered_map<std::string, TownDefinition> mod_towns_;
	std::unordered_map<std::string, PassageDefinition> mod_passages_;
	TypeRegistry types_;
	GameModeRegistry game_modes_;
	std::string type_catalog_error_;
	std::vector<std::string> content_pack_warnings_;
	std::vector<std::string> loaded_content_packs_;
	std::unordered_map<std::string, std::vector<std::string>> mod_capabilities_;
	bool ext_types_enabled_ = false;
	bool loaded_ = false;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_GAME_DATA_H
