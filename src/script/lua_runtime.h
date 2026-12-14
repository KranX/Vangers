#ifndef VANGERS_SCRIPT_LUA_RUNTIME_H
#define VANGERS_SCRIPT_LUA_RUNTIME_H

#include "behavior_host.h"
#include "lua_object.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::script {

class GameData;
class ScriptEngine;
class ScriptHost;

// Startup factory for Lua object types. It binds a sealed GameData type
// catalog to behavior modules and owns the headless object store. Live hosts
// can hold one runtime next to their session; C++ still owns world physics and
// rendering.
class LuaObjectRuntime {
  public:
	LuaObjectRuntime(
		ScriptEngine &engine,
		ScriptHost &host,
		GameData &data,
		TypeCategory category = TypeCategory::Object
	);

	// Requires a sealed type registry. Registers every Lua record with a
	// non-empty behavior module and enables registry-backed spawning for the
	// configured category.
	bool Initialize(std::string *error = nullptr);
	bool IsInitialized() const noexcept {
		return initialized_;
	}

	// Calls `mod:on_stop` for every live schema 2 mod, newest first, and clears
	// the live callback binding. Safe to call more than once.
	bool Stop(std::string *error = nullptr);

	// Live replicated-object channel for schema 2 `ctx.net.objects`.
	void SetNetworkSink(LiveNetworkSink *sink) noexcept {
		behaviors_.SetNetworkSink(sink);
	}
	LiveNetworkSink *NetworkSink() const noexcept {
		return behaviors_.NetworkSink();
	}
	bool TickNetwork(std::string *error = nullptr) {
		return behaviors_.TickNetwork(error);
	}
	bool FlushNetwork(std::string *error = nullptr) {
		return behaviors_.FlushNetwork(error);
	}
	void SetModeIntentCallbacks(
		LiveBehaviorHost::CompassIntent compass,
		LiveBehaviorHost::SpawnIntent spawn
	) {
		behaviors_.SetModeIntentCallbacks(std::move(compass), std::move(spawn));
	}
	void SetModeMessageCallback(LiveBehaviorHost::MessageIntent message) {
		behaviors_.SetModeMessageCallback(std::move(message));
	}
	void SetModeSettings(std::string_view name, const std::vector<LiveNetworkProperty> &settings) {
		behaviors_.SetModeSettings(name, settings);
	}
	void SetModeContext(
		bool active,
		bool host,
		int world,
		int station,
		std::uint64_t tick,
		std::int64_t now_ms,
		int map_size_x,
		int map_size_y
	) noexcept {
		behaviors_.SetModeContext(
			active,
			host,
			world,
			station,
			tick,
			now_ms,
			map_size_x,
			map_size_y
		);
	}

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
	bool Touch(std::uint32_t id, const LuaObject &other, std::string *error = nullptr);
	bool Damage(
		std::uint32_t id,
		int amount,
		std::uint32_t source_actor_id,
		std::string *error = nullptr
	);

	BehaviorHost &Behaviors() noexcept {
		return behaviors_;
	}
	LuaObjectStore &Objects() noexcept {
		return objects_;
	}
	const LuaObjectStore &Objects() const noexcept {
		return objects_;
	}

	std::string Save() const;
	bool Load(
		std::string_view blob,
		std::string *error = nullptr,
		bool recover = false,
		LuaLoadReport *report = nullptr
	);

  private:
	ScriptEngine &engine_;
	ScriptHost &host_;
	GameData &data_;
	TypeCategory category_ = TypeCategory::Object;
	BehaviorHost behaviors_;
	LuaObjectStore objects_;
	std::vector<std::string> behavior_warnings_;
	bool initialized_ = false;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_LUA_RUNTIME_H
