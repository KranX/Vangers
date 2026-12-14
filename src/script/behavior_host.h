#ifndef VANGERS_SCRIPT_BEHAVIOR_HOST_H
#define VANGERS_SCRIPT_BEHAVIOR_HOST_H

#include "live_network.h"
#include "mod_behavior.h"
#include "mod_schema.h"
#include "type_registry.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

namespace vangers::script {

class LiveModeSink;
class LiveNetworkSink;
class ScriptEngine;
class ScriptHost;
class TypeRegistry;

// Plain data passed to a behavior hook. It contains no pointers and no live
// game objects; C++ remains the owner of simulation, collision and rendering.
struct BehaviorContext {
	std::uint32_t id = 0;
	std::uint32_t version = 1;
	std::string type;
	std::string name;
	std::int64_t x = 0;
	std::int64_t y = 0;
	std::int64_t z = 0;
	std::uint64_t tick = 0;
	// Milliseconds since the previous tick for on_tick callbacks.
	int dt_ms = 16;
	// Device attachment/use fields. They stay zero for other categories.
	std::uint32_t owner_id = 0;
	int slot = -1;
	int ammo = 0;
	int cooldown = 0;
};

// Live schema 2 binding produced by `mod:start`. It owns Lua registry
// references for object type callbacks and `mod:on_stop`; one instance belongs
// to one script VM.
class LiveBehaviorHost {
  public:
	using LogCallback = std::function<void(std::string_view module, std::string_view line)>;

	LiveBehaviorHost(ScriptEngine &engine, ScriptHost &host);
	~LiveBehaviorHost();
	LiveBehaviorHost(const LiveBehaviorHost &) = delete;
	LiveBehaviorHost &operator=(const LiveBehaviorHost &) = delete;

	// Opaque implementation type; exposed only so the Lua binding functions in
	// behavior_host.cpp can name it.
	struct Impl;

	// Runs `mod:start(ctx)` in the live VM and records the real callback
	// references. The module must already be loaded through ScriptHost.
	bool RegisterMod(
		std::string_view module,
		const CompiledModSchema &schema,
		const CompiledModBehavior &behavior,
		std::string *error = nullptr
	);

	// Calls `mod:on_stop(ctx)` in reverse registration order, releases every
	// registry reference and clears the live binding. Stop errors are warnings
	// and do not fail the call.
	bool Stop(std::string *error = nullptr);

	bool Spawn(const BehaviorContext &context, std::string *error = nullptr);
	bool Tick(const BehaviorContext &context, std::string *error = nullptr);
	bool Touch(
		const BehaviorContext &context,
		const BehaviorContext &other,
		std::string *error = nullptr
	);
	bool Destroy(const BehaviorContext &context, std::string *error = nullptr);
	bool Damage(
		const BehaviorContext &context,
		int amount,
		std::uint32_t source_actor_id,
		std::string *error = nullptr
	);
	bool CallHook(
		std::string_view type,
		std::string_view hook,
		const BehaviorContext &context,
		std::string *error = nullptr
	);

	bool StartMode(std::string_view name, std::string *error = nullptr);
	bool TickMode(std::string_view name, int dt_ms, std::string *error = nullptr);
	bool FinishMode(
		std::string_view name,
		std::string_view reason,
		std::string *error = nullptr
	);
	bool HostStartMode(std::string_view name, std::string *error = nullptr);
	bool HasMode(std::string_view name) const;
	bool ModeFinished(std::string_view name) const;
	std::string ModeFinishReason(std::string_view name) const;
	std::size_t ModeCount() const;

	bool Has(std::string_view type) const;
	std::size_t TypeCount() const;

	void SetLogCallback(LogCallback callback);
	const std::vector<std::string> &Warnings() const noexcept;

	// Runs `on_tick` for replicated objects currently in the local view.
	bool TickNetwork(std::string *error = nullptr);

	// Live replicated-object channel for schema 2 `ctx.net.objects`. Null keeps
	// the local headless object store and resolves creations immediately.
	void SetNetworkSink(LiveNetworkSink *sink) noexcept;
	LiveNetworkSink *NetworkSink() const noexcept;
	// Submits queued create/update/delete intents and delivers terminal
	// ObjectCreation callbacks. Called once per tick before script callbacks.
	bool FlushNetwork(std::string *error = nullptr);
	// Applies an asynchronous OBJECT_REJECTED to a pending ObjectCreation.
	bool RejectCreation(
		std::uint32_t client_seq,
		std::string code,
		std::string message,
		std::string *error = nullptr
	);
	// Local view intents from schema 2 `ctx.multiplayer_mode`.
	using CompassIntent = std::function<void(int x, int y, int world)>;
	using SpawnIntent = std::function<void(int x, int y)>;
	using MessageIntent = std::function<void(const std::string &text)>;
	void SetModeIntentCallbacks(CompassIntent compass, SpawnIntent spawn);
	void SetModeMessageCallback(MessageIntent message);
	void SetModeSettings(std::string_view name, const std::vector<LiveNetworkProperty> &settings);
	// Live world/tick values exposed by `ctx.multiplayer_mode.context()`.
	void SetModeContext(
		bool active,
		bool host,
		int world,
		int station,
		std::uint64_t tick,
		std::int64_t now_ms,
		int map_size_x,
		int map_size_y
	) noexcept;

  private:
	std::unique_ptr<Impl> impl_;
};

// Headless behavior registry for Lua types. It keeps the legacy module
// hook contract (`spawn`/`tick`/`touch`/`destroy`) and delegates schema 2
// object types to LiveBehaviorHost.
class BehaviorHost {
  public:
	BehaviorHost(ScriptEngine &engine, ScriptHost &host);

	// Registers one canonical Lua type such as "example:object/beacon".
	// The module is loaded immediately so missing files or bad hook values fail
	// at startup, not on the first tick.
	bool Register(
		std::string_view type,
		std::string_view module,
		std::string *error = nullptr,
		TypeCategory category = TypeCategory::Object
	);

	// Registers every sealed Lua record (object/effect/sensor/engine/
	// bullet/device) with a non-empty `behavior` module. Errors are reported per
	// type without unloading previously registered behaviors. Returns the
	// number registered.
	std::size_t RegisterFromRegistry(const TypeRegistry &registry, std::string *error = nullptr);

	// Runs `mod:start` for one schema 2 package and binds its object types.
	bool RegisterModBehavior(
		std::string_view module,
		const CompiledModSchema &schema,
		const CompiledModBehavior &behavior,
		std::string *error = nullptr
	);

	// Calls `mod:on_stop` for every live schema 2 mod, newest first.
	bool StopMods(std::string *error = nullptr);

	bool Spawn(const BehaviorContext &context, std::string *error = nullptr);
	bool Tick(const BehaviorContext &context, std::string *error = nullptr);
	bool Touch(
		const BehaviorContext &context,
		const BehaviorContext &other,
		std::string *error = nullptr
	);
	bool Destroy(const BehaviorContext &context, std::string *error = nullptr);
	bool Damage(
		const BehaviorContext &context,
		int amount,
		std::uint32_t source_actor_id,
		std::string *error = nullptr
	);

	// Generic hook entry point for driver events such as device_in/device_quant.
	// Missing hooks are no-ops.
	bool CallHook(
		std::string_view type,
		std::string_view hook,
		const BehaviorContext &context,
		std::string *error = nullptr
	);

	bool StartMode(std::string_view name, std::string *error = nullptr);
	bool TickMode(std::string_view name, int dt_ms, std::string *error = nullptr);
	bool FinishMode(
		std::string_view name,
		std::string_view reason,
		std::string *error = nullptr
	);
	bool HostStartMode(std::string_view name, std::string *error = nullptr);
	bool HasMode(std::string_view name) const;
	bool ModeFinished(std::string_view name) const;
	std::string ModeFinishReason(std::string_view name) const;
	std::size_t ModeCount() const;

	bool Has(std::string_view type) const;
	std::size_t Count() const noexcept;
	std::size_t LiveTypeCount() const;

	void SetLogCallback(LiveBehaviorHost::LogCallback callback);
	const std::vector<std::string> &Warnings() const noexcept;

	void SetNetworkSink(LiveNetworkSink *sink) noexcept;
	LiveNetworkSink *NetworkSink() const noexcept;
	bool FlushNetwork(std::string *error = nullptr);
	bool RejectCreation(
		std::uint32_t client_seq,
		std::string code,
		std::string message,
		std::string *error = nullptr
	);
	bool TickNetwork(std::string *error = nullptr);
	void SetModeIntentCallbacks(
		LiveBehaviorHost::CompassIntent compass,
		LiveBehaviorHost::SpawnIntent spawn
	);
	void SetModeMessageCallback(LiveBehaviorHost::MessageIntent message);
	void SetModeSettings(std::string_view name, const std::vector<LiveNetworkProperty> &settings);
	void SetModeContext(
		bool active,
		bool host,
		int world,
		int station,
		std::uint64_t tick,
		std::int64_t now_ms,
		int map_size_x,
		int map_size_y
	) noexcept;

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
	LiveBehaviorHost live_;
	std::unordered_map<std::string, std::string> modules_;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_BEHAVIOR_HOST_H
