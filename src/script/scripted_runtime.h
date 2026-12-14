#ifndef VANGERS_SCRIPT_SCRIPTED_RUNTIME_H
#define VANGERS_SCRIPT_SCRIPTED_RUNTIME_H

#include "behavior_host.h"
#include "scripted_object.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::script {

class GameData;
class ScriptEngine;
class ScriptHost;

// Startup factory for scripted object types. It binds a sealed GameData type
// catalog to behavior modules and owns the headless object store. Live hosts
// can hold one runtime next to their session; C++ still owns world physics and
// rendering.
class ScriptedObjectRuntime {
  public:
	ScriptedObjectRuntime(
		ScriptEngine &engine,
		ScriptHost &host,
		GameData &data,
		TypeCategory category = TypeCategory::Object
	);

	// Requires a sealed type registry. Registers every scripted record with a
	// non-empty behavior module and enables registry-backed spawning for the
	// configured category.
	bool Initialize(std::string *error = nullptr);
	bool IsInitialized() const noexcept {
		return initialized_;
	}

	// Calls `mod:on_stop` for every live schema 2 mod, newest first, and clears
	// the live callback binding. Safe to call more than once.
	bool Stop(std::string *error = nullptr);

	const std::vector<std::string> &BehaviorWarnings() const noexcept {
		return behavior_warnings_;
	}

	std::uint32_t Spawn(
		std::string_view type,
		std::string_view name,
		std::int64_t x,
		std::int64_t y,
		std::int64_t z,
		std::string *error = nullptr
	);
	bool Despawn(std::uint32_t id, std::string *error = nullptr);
	bool Tick(std::uint64_t tick, std::string *error = nullptr);
	bool Touch(std::uint32_t id, const ScriptedObject &other, std::string *error = nullptr);
	bool Damage(
		std::uint32_t id,
		int amount,
		std::uint32_t source_actor_id,
		std::string *error = nullptr
	);

	BehaviorHost &Behaviors() noexcept {
		return behaviors_;
	}
	ScriptedObjectStore &Objects() noexcept {
		return objects_;
	}
	const ScriptedObjectStore &Objects() const noexcept {
		return objects_;
	}

	std::string Save() const;
	bool Load(
		std::string_view blob,
		std::string *error = nullptr,
		bool recover = false,
		ScriptedLoadReport *report = nullptr
	);

  private:
	ScriptEngine &engine_;
	ScriptHost &host_;
	GameData &data_;
	TypeCategory category_ = TypeCategory::Object;
	BehaviorHost behaviors_;
	ScriptedObjectStore objects_;
	std::vector<std::string> behavior_warnings_;
	bool initialized_ = false;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_SCRIPTED_RUNTIME_H
