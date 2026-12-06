#ifndef VANGERS_SCRIPT_HEADLESS_WORLD_H
#define VANGERS_SCRIPT_HEADLESS_WORLD_H

#include "command_buffer.h"
#include "core/inventory.h"
#include "core/shop.h"
#include "entity_handle.h"
#include "game_data.h"
#include "gameplay_hooks.h"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace vangers::script {

class ScriptEngine;

struct HeadlessEntity {
	EntityHandle handle;
	std::string name;
	std::string kind;
	std::string town;
	int x = 0;
	int y = 0;
	int armor = 0;
	int credits = 0;
	core::Inventory inventory;
};

enum class HeadlessCommandType {
	Move,
	Damage,
	AddItem,
	Buy,
	Sell,
	EnterTown,
	SetBunchStage,
};

struct HeadlessCommand {
	HeadlessCommandType type = HeadlessCommandType::Move;
	EntityHandle entity;
	int x = 0;
	int y = 0;
	int amount = 0;
	std::string town;
	std::string item;
	int count = 0;
};

// Small deterministic simulation used by the headless scripting tests. Its
// shop/economy domain comes from the extracted renderer-free vangers_core
// trade rules; the entity model itself is still intentionally smaller than the
// full Vangers game core.
class HeadlessWorld {
  public:
	explicit HeadlessWorld(GameData &data);

	EntityHandle Spawn(std::string name, std::string kind, int x, int y, int armor, int credits);

	bool Alive(EntityHandle handle) const;
	const HeadlessEntity *Get(EntityHandle handle) const;
	const std::vector<EntityHandle> &Handles() const noexcept {
		return order_;
	}

	const core::Shop *FindShop(std::string_view town) const;
	core::Shop *FindShop(std::string_view town);
	bool EnterTown(EntityHandle handle, const std::string &town, std::string *error = nullptr);

	bool Submit(const HeadlessCommand &command, std::string *error = nullptr);
	bool Apply(std::string *error = nullptr);
	bool Tick(GameplayHooks &hooks, std::uint64_t tick, std::string *error = nullptr);

	bool Save(std::string *data, std::string *error = nullptr) const;
	bool Load(std::string_view data, std::string *error = nullptr);

	bool RegisterLua(ScriptEngine &engine, std::string *error = nullptr);

  private:
	bool BuildShops(std::string *error);
	HeadlessEntity *Mutable(EntityHandle handle);

	GameData &data_;
	HandleRegistry registry_;
	std::unordered_map<std::uint32_t, HeadlessEntity> entities_;
	std::vector<EntityHandle> order_;
	std::map<std::string, core::Shop> shops_;
	CommandBuffer<HeadlessCommand> commands_;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_HEADLESS_WORLD_H
