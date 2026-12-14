#ifndef VANGERS_SCRIPT_HEADLESS_WORLD_H
#define VANGERS_SCRIPT_HEADLESS_WORLD_H

#include "command_buffer.h"
#include "core/universe.h"
#include "object_handle.h"
#include "game_data.h"
#include "gameplay_hooks.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace vangers::script {

class ScriptEngine;
class WorldReadAdapter;

using HeadlessEntity = core::ActorState;

enum class HeadlessCommandType {
	Move,
	Damage,
	AddItem,
	Buy,
	Sell,
	BuyMech,
	SellMech,
	OrderMove,
	OrderEnterTown,
	OrderTravel,
	EnterTown,
	Travel,
	SetBunchStage,
};

struct HeadlessCommand {
	HeadlessCommandType type = HeadlessCommandType::Move;
	ObjectHandle entity;
	int x = 0;
	int y = 0;
	int amount = 0;
	std::string town;
	std::string world;
	std::string item;
	std::string mech;
	int count = 0;
};

struct HeadlessNeighbor {
	ObjectHandle handle;
	int distance = 0;
};

// Small deterministic simulation used by the headless scripting tests. Its
// shop/economy domain comes from the extracted renderer-free vangers_core
// trade rules; the actor model itself is still intentionally smaller than the
// full Vangers game core.
class HeadlessWorld {
  public:
	explicit HeadlessWorld(GameData &data);
	~HeadlessWorld();

	HeadlessWorld(const HeadlessWorld &) = delete;
	HeadlessWorld &operator=(const HeadlessWorld &) = delete;

	ObjectHandle Spawn(
		std::string name,
		std::string kind,
		int x,
		int y,
		int armor,
		int credits,
		std::string world = {}
	);

	bool Alive(ObjectHandle handle) const;
	const HeadlessEntity *Get(ObjectHandle handle) const;
	std::vector<HeadlessNeighbor> Neighbors(ObjectHandle source, int radius) const;
	const std::vector<ObjectHandle> &Handles() const noexcept {
		return order_;
	}
	const core::Universe &UniverseState() const noexcept {
		return universe_;
	}
	std::uint64_t CurrentTick() const noexcept {
		return tick_;
	}
	void SetNowMs(std::int64_t now_ms) noexcept {
		now_ms_ = now_ms;
	}
	std::int64_t NowMs() const noexcept {
		return now_ms_;
	}

	const core::Shop *FindShop(std::string_view town) const;
	bool EnterTown(ObjectHandle handle, const std::string &town, std::string *error = nullptr);
	bool Travel(ObjectHandle handle, const std::string &world, std::string *error = nullptr);

	bool Submit(const HeadlessCommand &command, std::string *error = nullptr);
	bool Apply(std::string *error = nullptr);
	bool Tick(GameplayHooks &hooks, std::uint64_t tick, std::string *error = nullptr);

	bool Save(std::string *data, std::string *error = nullptr) const;
	bool Load(std::string_view data, std::string *error = nullptr);

	bool RegisterLua(ScriptEngine &engine, std::string *error = nullptr);

  private:
	bool BuildUniverse(std::string *error);
	HeadlessEntity *Mutable(ObjectHandle handle);

	GameData &data_;
	HandleRegistry registry_;
	core::Universe universe_;
	std::vector<ObjectHandle> order_;
	CommandBuffer<HeadlessCommand> commands_;
	std::uint64_t tick_ = 0;
	std::int64_t now_ms_ = 0;
	std::unique_ptr<WorldReadAdapter> world_adapter_;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_HEADLESS_WORLD_H
