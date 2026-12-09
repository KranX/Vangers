#ifndef VANGERS_SCRIPT_BEHAVIOR_HOST_H
#define VANGERS_SCRIPT_BEHAVIOR_HOST_H

#include "type_registry.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>

namespace vangers::script {

class ScriptEngine;
class ScriptHost;
class TypeRegistry;

// Plain data passed to a behavior hook. It contains no pointers and no live
// game objects; C++ remains the owner of simulation, collision and rendering.
struct BehaviorContext {
	std::uint32_t id = 0;
	std::string type;
	std::string name;
	std::int64_t x = 0;
	std::int64_t y = 0;
	std::int64_t z = 0;
	std::uint64_t tick = 0;
	// Device attachment/use fields. They stay zero for other categories.
	std::uint32_t owner_id = 0;
	int slot = -1;
	int ammo = 0;
	int cooldown = 0;
};

// Headless behavior registry for scripted types. A module returns a table with
// optional spawn/tick/touch/destroy functions. Each hook receives a fresh
// context table; missing hooks are no-ops and Lua errors are reported to the
// caller without unloading other behaviors.
class BehaviorHost {
  public:
	BehaviorHost(ScriptEngine &engine, ScriptHost &host);

	// Registers one canonical scripted type such as "example:object/beacon".
	// The module is loaded immediately so missing files or bad hook values fail
	// at startup, not on the first tick.
	bool Register(
		std::string_view type,
		std::string_view module,
		std::string *error = nullptr,
		TypeCategory category = TypeCategory::Object
	);

	// Registers every sealed scripted record (object/effect/sensor/engine/
	// bullet/device) with a non-empty `behavior` module. Errors are reported per
	// type without unloading previously registered behaviors. Returns the
	// number registered.
	std::size_t RegisterFromRegistry(
		const TypeRegistry &registry,
		std::string *error = nullptr
	);

	bool Spawn(const BehaviorContext &context, std::string *error = nullptr);
	bool Tick(const BehaviorContext &context, std::string *error = nullptr);
	bool Touch(
		const BehaviorContext &context,
		const BehaviorContext &other,
		std::string *error = nullptr
	);
	bool Destroy(const BehaviorContext &context, std::string *error = nullptr);

	// Generic hook entry point for driver events such as device_in/device_quant.
	// Missing hooks are no-ops.
	bool CallHook(
		std::string_view type,
		std::string_view hook,
		const BehaviorContext &context,
		std::string *error = nullptr
	);

	bool Has(std::string_view type) const;
	std::size_t Count() const noexcept {
		return modules_.size();
	}

  private:
	bool Call(
		std::string_view type,
		const char *hook,
		const BehaviorContext *context,
		const BehaviorContext *other,
		std::string *error
	);

	ScriptEngine &engine_;
	ScriptHost &host_;
	std::unordered_map<std::string, std::string> modules_;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_BEHAVIOR_HOST_H
