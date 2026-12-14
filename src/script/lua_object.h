#ifndef VANGERS_SCRIPT_LUA_OBJECT_H
#define VANGERS_SCRIPT_LUA_OBJECT_H

#include "behavior_host.h"
#include "type_registry.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::script {

class TypeRegistry;

struct LuaObject {
	std::uint32_t id = 0;
	// Type version captured at spawn; 0 for legacy VSO1 rows without a version.
	std::uint32_t version = 0;
	std::string type;
	std::string name;
	std::int64_t x = 0;
	std::int64_t y = 0;
	std::int64_t z = 0;
};

// Recovery report for a load that may drop unknown objects or accept a type
// version change. Strict loads leave it empty.
struct LuaLoadReport {
	std::vector<std::string> warnings;
	std::size_t dropped = 0;
	std::size_t migrated = 0;
};

// Headless owner of Lua object instances (objects, effects and future driver
// categories). It validates spawn requests,
// allocates monotonic ids, invokes BehaviorHost hooks and keeps a deterministic
// id order. C++ still owns collision, physics, rendering and persistence; this
// store only proves the lifecycle contract before live integration.
class LuaObjectStore {
  public:
	explicit LuaObjectStore(
		BehaviorHost &behaviors,
		std::size_t max_objects = 256,
		TypeCategory category = TypeCategory::Object
	);

	TypeCategory Category() const noexcept {
		return category_;
	}

	// Optional sealed registry factory. When set, Spawn accepts only types of
	// this store's category present in the registry.
	void SetRegistry(const TypeRegistry *registry) noexcept {
		registry_ = registry;
	}

	// Returns 0 on failure. A failed spawn hook leaves no instance behind.
	std::uint32_t Spawn(
		std::string_view type,
		std::string_view name,
		std::int64_t x,
		std::int64_t y,
		std::int64_t z,
		std::string *error = nullptr
	);
	// Returns false for an unknown id. A destroy-hook error is reported, but the
	// instance is still removed so a broken behavior cannot leak it.
	bool Despawn(std::uint32_t id, std::string *error = nullptr);

	bool Tick(std::uint64_t tick, std::string *error = nullptr);
	bool Touch(std::uint32_t id, const LuaObject &other, std::string *error = nullptr);
	bool Damage(
		std::uint32_t id,
		int amount,
		std::uint32_t source_actor_id,
		std::string *error = nullptr
	);
	// Driver hook for device lifecycle events. `extra` carries the attachment
	// fields (owner/slot/ammo/cooldown) merged into the object context.
	bool DeviceEvent(
		std::uint32_t id,
		std::string_view hook,
		const BehaviorContext &extra,
		std::string *error = nullptr
	);

	const LuaObject *Get(std::uint32_t id) const;
	std::vector<LuaObject> Objects() const;
	std::size_t Count() const noexcept {
		return objects_.size();
	}

	// Deterministic line-based snapshot ("VSO2"; VSO1 is accepted on load).
	// Strict load is transactional: a malformed blob or failed spawn hook
	// leaves the current store unchanged. With `recover`, unknown types, a
	// missing behavior and type-version changes are reported and skipped
	// instead of failing the whole save.
	std::string Save() const;
	bool Load(
		std::string_view blob,
		std::string *error = nullptr,
		bool recover = false,
		LuaLoadReport *report = nullptr
	);

  private:
	LuaObject *Find(std::uint32_t id);
	const LuaObject *Find(std::uint32_t id) const;
	static BehaviorContext MakeContext(const LuaObject &object, std::uint64_t tick);

	BehaviorHost &behaviors_;
	const TypeRegistry *registry_ = nullptr;
	TypeCategory category_ = TypeCategory::Object;
	std::size_t max_objects_;
	std::uint32_t next_id_ = 1;
	std::vector<LuaObject> objects_;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_LUA_OBJECT_H
