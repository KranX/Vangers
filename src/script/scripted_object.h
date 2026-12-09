#ifndef VANGERS_SCRIPT_SCRIPTED_OBJECT_H
#define VANGERS_SCRIPT_SCRIPTED_OBJECT_H

#include "behavior_host.h"
#include "type_registry.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::script {

class TypeRegistry;

struct ScriptedObject {
	std::uint32_t id = 0;
	std::string type;
	std::string name;
	std::int64_t x = 0;
	std::int64_t y = 0;
	std::int64_t z = 0;
};

// Headless owner of scripted instances (objects, effects and future driver
// categories). It validates spawn requests,
// allocates monotonic ids, invokes BehaviorHost hooks and keeps a deterministic
// id order. C++ still owns collision, physics, rendering and persistence; this
// store only proves the lifecycle contract before live integration.
class ScriptedObjectStore {
  public:
	explicit ScriptedObjectStore(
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
	bool Touch(
		std::uint32_t id,
		const ScriptedObject &other,
		std::string *error = nullptr
	);

	const ScriptedObject *Get(std::uint32_t id) const;
	std::vector<ScriptedObject> Objects() const;
	std::size_t Count() const noexcept {
		return objects_.size();
	}

	// Deterministic line-based snapshot ("VSO1"). Load is transactional: a
	// malformed blob or failed spawn hook leaves the current store unchanged.
	std::string Save() const;
	bool Load(std::string_view blob, std::string *error = nullptr);

  private:
	ScriptedObject *Find(std::uint32_t id);
	const ScriptedObject *Find(std::uint32_t id) const;
	static BehaviorContext MakeContext(const ScriptedObject &object, std::uint64_t tick);

	BehaviorHost &behaviors_;
	const TypeRegistry *registry_ = nullptr;
	TypeCategory category_ = TypeCategory::Object;
	std::size_t max_objects_;
	std::uint32_t next_id_ = 1;
	std::vector<ScriptedObject> objects_;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_SCRIPTED_OBJECT_H
