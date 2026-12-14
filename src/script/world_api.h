#ifndef VANGERS_SCRIPT_WORLD_API_H
#define VANGERS_SCRIPT_WORLD_API_H

#include "core/universe.h"
#include "entity_handle.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct lua_State;

namespace vangers::script {

// Read-only world adapter shared by the live and headless Lua bindings. The
// live session uses actor ids from its published snapshot; headless keeps the
// generation-checked handle alongside the id so legacy scripts keep working.
class WorldReadAdapter {
  public:
	virtual ~WorldReadAdapter() = default;

	// True when actors can also be addressed by (index, generation).
	virtual bool HasEntityHandles() const {
		return false;
	}
	virtual void ForEachActor(
		const std::function<void(const core::ActorState &, EntityHandle)> &visit
	) const = 0;
	virtual const core::ActorState *FindActor(std::uint32_t id) const = 0;
	virtual const core::ActorState *FindActorByHandle(
		std::uint32_t index,
		std::uint32_t generation
	) const {
		(void)index;
		(void)generation;
		return nullptr;
	}
	virtual EntityHandle HandleFor(std::uint32_t id) const {
		(void)id;
		return EntityHandle{};
	}
	virtual std::uint64_t CurrentTick() const = 0;
	virtual std::int64_t TimeMs() const = 0;
	virtual std::uint64_t StateHash() = 0;
	virtual bool RequestReload() = 0;
};

struct WorldActorRow {
	const core::ActorState *actor = nullptr;
	EntityHandle handle;
};

std::vector<WorldActorRow> CollectWorldActors(const WorldReadAdapter &adapter);
void PushWorldActorTable(
	lua_State *L,
	const core::ActorState &actor,
	EntityHandle handle = EntityHandle{}
);
std::string WorldHashToHex(std::uint64_t value);

// Pushes a new table with the shared `vangers.world` read API. The table is
// left on top of the stack so callers can append legacy methods and aliases.
void PushWorldApi(lua_State *L, WorldReadAdapter *adapter);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_WORLD_API_H
