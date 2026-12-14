#ifndef VANGERS_SCRIPT_LIVE_SESSION_H
#define VANGERS_SCRIPT_LIVE_SESSION_H

#include "core/gameplay_decisions.h"
#include "core/text_bridge.h"
#include "core/universe.h"
#include "game_data.h"
#include "live_network.h"
#include "mod_hash.h"
#include "script_engine.h"
#include "tabutask_host.h"

#include <cstdint>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

struct lua_State;

namespace vangers::script {

class LuaGameplayHooks;
class ScriptHost;
class ScriptedObjectRuntime;
class WorldReadAdapter;

enum class LiveCommandType {
	AddItem,
	RemoveItem,
	DropItem,
	AttachDevice,
	DetachDevice,
	UseItem,
	FireWeapon,
	ReloadWeapon,
	SetWeaponMode,
	Buy,
	Sell,
	RestockItem,
	RestockMech,
	AssortItem,
	BuyMech,
	SellMech,
	SetStage,
	SetEnergy,
	SetOxygen,
	Damage,
	Move,
	EnterTown,
	Travel,
	UniverseEnterTown,
	UniverseTravel,
	SpawnObject,
	DespawnObject,
	SpawnEffect,
	DespawnEffect,
	SpawnScripted,
	DespawnScripted,
	Teleport,
};

struct LiveCommand {
	LiveCommandType type = LiveCommandType::AddItem;
	std::uint32_t actor_id = 0;
	std::string item;
	std::string mech;
	std::string category;
	int count = 0;
	int x = 0;
	int y = 0;
	int z = 0;
	int slot = 0;
	std::string target;
};

struct LiveCommandResult {
	LiveCommand command;
	bool applied = false;
	std::uint32_t object_id = 0;
	bool has_object_id = false;
	std::string error;
};

// Buffered key transition. The live bridge queues these from the platform key
// handler; Tick() emits them as `input.key` before pre_tick so scripts see a
// deterministic order and cannot re-enter the VM from the event loop.
struct LiveInputEvent {
	int scancode = 0;
	std::string name;
	bool down = false;
	bool repeat = false;
};

struct LiveShopItem {
	std::string name;
	int price = 0;
	int sell_price = 0;
	int param1 = 0;
	int param2 = 0;
	// Number of prepared instances with this name. The list itself stays
	// per-instance so per-entry prices/params remain visible.
	int stock = 1;
};

struct LiveShopMech {
	std::string name;
	int type = -1;
	int price = 0;
	int sell_price = 0;
	int variant = 0;
	int param1 = 0;
	int param2 = 0;
	bool current = false;
	// 0-based position in the shop or owned list. Duplicate names are separate
	// prepared entries; stock counts how many entries share the name.
	int slot = 0;
	int stock = 1;
};

enum class LiveModuleStatus {
	Loaded,
	Failed,
	Disabled,
	Skipped,
};

struct LiveModuleInfo {
	std::string name;
	std::vector<std::string> domains;
	LiveModuleStatus status = LiveModuleStatus::Skipped;
	std::string detail;
};

// Stable metadata for the network mod manifest. The hash covers the mod
// name/entry/API/dependencies and the actual files under the mod directory
// (relative names, sizes and bytes).
struct LiveModDependency {
	std::string name;
	std::string op;
	std::string version;
};

struct LiveModManifestEntry {
	std::string name;
	std::string version;
	// Canonical package hash: every regular file under the mod root.
	std::uint64_t hash = 0;
	std::uint8_t flags = 0;
	std::vector<std::string> requires;
	std::vector<LiveModDependency> dependencies;
};

struct LiveShop {
	bool open = false;
	std::string town;
	int stage = 0;
	std::vector<LiveShopItem> items;
	std::vector<LiveShopMech> mechs;
	std::vector<LiveShopMech> owned_mechs;
	// Stable hash of the item/mech lists. It changes when a manual drag or a
	// script trade alters the prepared shop lists, so scripts can detect that a
	// cached snapshot is stale.
	std::uint32_t revision = 0;
};

// Applies validated live commands to the running game. The script layer owns
// parsing and queue limits; the sink owns real uvs state checks and mutation.
// Both run on the game thread at the end of a script tick.
class LiveCommandSink {
  public:
	virtual ~LiveCommandSink() = default;

	virtual bool Apply(const LiveCommand &command, std::string *error) = 0;
};

// Optional host sinks for transient vangers.fx/vangers.audio intents. The
// bridge drains them once per tick; playback and rendering stay in C++.
class LiveEffectSink {
  public:
	virtual ~LiveEffectSink() = default;
	virtual bool Apply(const EffectRequest &request, std::string *error) = 0;
};

class LiveAudioSink {
  public:
	virtual ~LiveAudioSink() = default;
	virtual bool Apply(const AudioRequest &request, std::string *error) = 0;
};

// One scripted object that should exist in the rendered/physical world. The
// bridge resolves the type's model and creates the legacy object; the scripted
// store remains the authority for ids and saved state.
struct LivePhysicalSpawn {
	TypeCategory category = TypeCategory::Object;
	std::string type;
	std::uint32_t id = 0;
	std::int64_t x = 0;
	std::int64_t y = 0;
	std::int64_t z = 0;
};

// Optional host sink for rendered/physical scripted objects. Spawn failures
// roll back the scripted store entry; a type without a model is accepted as a
// headless no-op. Reset removes every physical object, e.g. before a save load
// or a world change.
class LivePhysicalSink {
  public:
	virtual ~LivePhysicalSink() = default;
	virtual bool Spawn(const LivePhysicalSpawn &spawn, std::string *error) = 0;
	virtual bool Despawn(TypeCategory category, std::uint32_t id, std::string *error) = 0;
	virtual void Reset() = 0;
	// Optional physical state owned by the driver (for example scripted engine
	// phases and timers). The default is empty state, so headless sessions and
	// test sinks keep the legacy save shape.
	virtual bool SaveState(std::string *data, std::string *error) {
		(void)error;
		if (data != nullptr) {
			data->clear();
		}
		return true;
	}
	virtual bool LoadState(std::string_view data, std::string *error) {
		(void)data;
		(void)error;
		return true;
	}
};

// Durable state of the active mod mode. The host-side Lua mode sees this in
// every hook; clients get the same shape. `fields` are the typed game-config
// values from the mode schema, so rules can stay data-driven.
struct LiveGameModeContext {
	bool active = false;
	bool host = false;
	std::string name;
	std::string kind;
	int world = 0;
	std::string world_name;
	int map_size_x = 0;
	int map_size_y = 0;
	int station = 0;
	std::uint64_t tick = 0;
	std::uint64_t now_ms = 0;
	std::string role_field = "role";
	std::vector<LiveNetworkField> fields;
};

// Presentation intents from a scripted Lua mode. They are local sinks: the
// network layer stores them for the legacy world/compass/HUD code and never
// relays them as gameplay state. Durable mode state still lives in replicated
// entities.
class LiveModeSink {
  public:
	virtual ~LiveModeSink() = default;

	virtual void Finish(const std::string &reason) = 0;
	virtual void SetCompass(int x, int y, int world) = 0;
	virtual void SetSpawn(int x, int y) = 0;
	virtual void Message(const std::string &text) = 0;
};

// Bridge from a running game's uvsVanger list into the scripting layer. It
// owns the Lua VM, publishes vangers.game snapshots and emits the normal
// entity/world tick events. Scripts may queue a bounded set of commands through
// vangers.game.command; commands are applied after the events through the
// registered sink.
class LiveScriptSession {
  public:
	explicit LiveScriptSession(std::string scripts_root = "scripts", std::string data_root = {});
	~LiveScriptSession();

	LiveScriptSession(const LiveScriptSession &) = delete;
	LiveScriptSession &operator=(const LiveScriptSession &) = delete;

	bool Initialize(std::string *error = nullptr);
	void Shutdown();
	bool IsInitialized() const noexcept;

	bool SetActors(std::vector<core::ActorState> actors, std::string *error = nullptr);
	bool Tick(std::uint64_t tick, std::string *error = nullptr);

	// Buffers a key transition for the next Tick(). Repeats are allowed; the
	// queue is bounded and drops the oldest event when full.
	void QueueInputKey(int scancode, std::string name, bool down, bool repeat);
	const std::vector<LiveInputEvent> &PendingInput() const noexcept {
		return input_events_;
	}
	void ClearPendingInput() noexcept {
		input_events_.clear();
	}
	void SetShop(LiveShop shop);

	// Hot reload: Re-executes loaded live scripts and clears callbacks/timers.
	// RequestReload defers this to the next Tick boundary; Reload runs now and
	// must only be called when no Lua chunk is executing.
	bool Reload(std::string *error = nullptr);
	void RequestReload() noexcept {
		reload_requested_ = true;
	}

	bool SubmitLiveCommand(const LiveCommand &command, std::string *error = nullptr);
	void SetCommandSink(LiveCommandSink *sink) noexcept {
		command_sink_ = sink;
	}
	void SetEffectSink(LiveEffectSink *sink) noexcept {
		effect_sink_ = sink;
	}
	void SetAudioSink(LiveAudioSink *sink) noexcept {
		audio_sink_ = sink;
	}
	void SetPhysicalSink(LivePhysicalSink *sink) noexcept {
		physical_sink_ = sink;
	}
	// Replicated mod entities exposed to Lua. Null keeps vangers.net available
	// but empty and rejects create/update/delete intents.
	void SetNetworkSink(LiveNetworkSink *sink) noexcept;
	LiveNetworkSink *NetworkSink() const noexcept {
		return network_sink_;
	}
	// Active mod-mode context, refreshed by the network layer before Tick().
	// The session dispatches the registered Lua mode hooks from it.
	void SetGameModeContext(LiveGameModeContext context);
	const LiveGameModeContext &GameModeContext() const noexcept {
		return game_mode_context_;
	}
	// Monotonic game time for side mods that run without an active mode
	// context. The host sets it before Tick(); tests can drive it directly.
	void SetNowMs(std::int64_t now_ms) noexcept {
		now_ms_ = now_ms;
	}
	std::int64_t NowMs() const noexcept {
		return now_ms_;
	}
	// Local presentation intents from vangers.mode.finish/set_compass/set_spawn.
	// Null keeps the Lua API available but drops the intents.
	void SetModeSink(LiveModeSink *sink) noexcept;
	LiveModeSink *ModeSink() const noexcept {
		return mode_sink_;
	}
	std::uint64_t ModeFailures() const noexcept {
		return mode_failures_;
	}
	const std::string &LastModeError() const noexcept {
		return last_mode_error_;
	}
	// Queues an entity lifecycle event for the next Tick(). Network parsing
	// must not re-enter Lua, so events are buffered and delivered before
	// pre_tick in a deterministic order.
	void QueueNetworkEvent(LiveNetworkEventKind kind, LiveNetworkEntity entity);
	// Asynchronous OBJECT_REJECTED for a pending ObjectCreation. Delivered
	// before the scripted runtime's next network flush.
	void QueueNetworkRejection(LiveNetworkRejection rejection);
	// Lua-facing queues. The requests are drained through the sink at the end
	// of Tick(); each queue is bounded so a runaway script cannot grow memory.
	bool QueueNetworkCreate(LiveNetworkCreateRequest request, std::string *error = nullptr);
	bool QueueNetworkUpdate(LiveNetworkUpdateRequest request, std::string *error = nullptr);
	bool QueueNetworkDelete(std::uint64_t id, std::string *error = nullptr);
	// Queue for vangers.net.actions.* high-level requests. Tick() drains it
	// through LiveNetworkSink::SubmitAction(), which owns protocol mapping.
	void QueueNetworkAction(std::string action, std::string payload = {});
	const std::vector<LiveNetworkAction> &NetworkActions() const noexcept {
		return net_actions_;
	}
	void ClearNetworkActions() noexcept {
		net_actions_.clear();
	}
	std::uint64_t NetworkIntentsApplied() const noexcept {
		return network_intents_applied_;
	}
	std::uint64_t NetworkEventsDropped() const noexcept {
		return network_events_dropped_;
	}
	const std::string &LastNetworkError() const noexcept {
		return last_network_error_;
	}
	std::uint64_t EffectRequestsApplied() const noexcept {
		return effect_requests_applied_;
	}
	std::uint64_t AudioRequestsApplied() const noexcept {
		return audio_requests_applied_;
	}
	std::uint64_t IntentRequestsDropped() const noexcept {
		return intent_requests_dropped_;
	}
	const std::string &LastIntentError() const noexcept {
		return last_intent_error_;
	}

	// Shadow mode keeps validating and recording commands but never sends them
	// to the sink. The results are reported as rejected with a shadow-mode
	// error.
	void SetCommandApplicationEnabled(bool enabled) noexcept {
		command_application_enabled_ = enabled;
	}
	bool CommandApplicationEnabled() const noexcept {
		return command_application_enabled_;
	}

	// Empty means every command domain and every gameplay module domain is
	// enabled. Command domains: items, trade, movement, universe, resources.
	// Module domains are declared in live/modules.toml; a module loads when
	// its domain list is empty or intersects this list.
	void SetAllowedDomains(std::vector<std::string> domains) {
		allowed_domains_ = std::move(domains);
	}
	void SetExtTypesEnabled(bool enabled) noexcept {
		ext_types_enabled_ = enabled;
	}
	const std::vector<std::string> &AllowedDomains() const noexcept {
		return allowed_domains_;
	}

	// Loads enabled gameplay modules from a TOML plan relative to the script
	// root (default live/modules.toml). A missing plan is allowed and means no
	// extra modules. Structural errors fail the call; a module that throws is
	// cached as failed and does not stop the remaining modules or the game.
	bool LoadModules(
		std::string_view relative_manifest = "live/modules.toml",
		std::string *error = nullptr
	);
	const std::vector<LiveModuleInfo> &Modules() const noexcept {
		return modules_;
	}
	const std::unordered_map<std::string, std::string> &FailedModules() const noexcept;

	// Lua-backed pure decision hooks. They are installed after the module plan
	// loads and cleared on shutdown. A failed Lua call falls back to the C++
	// rule and increments DecisionFailures().
	std::uint64_t DecisionFailures() const noexcept {
		return decision_failures_;
	}
	const std::string &LastDecisionError() const noexcept {
		return last_decision_error_;
	}
	const std::string &ModError() const noexcept {
		return mod_error_;
	}

	// Enabled mod metadata for the network manifest handshake. The returned
	// list is sorted by name; hashes cover the declared metadata only.
	std::vector<LiveModManifestEntry> NetworkMods() const;

	const std::map<std::uint32_t, core::ActorState> &Actors() const noexcept {
		return actors_;
	}
	const LiveShop &Shop() const noexcept {
		return shop_;
	}
	const std::vector<LiveCommandResult> &CommandResults() const noexcept {
		return command_results_;
	}
	std::uint64_t CurrentTick() const noexcept {
		return tick_;
	}

	// Deterministic hash of the published live state: tick, actors, shop,
	// command results and the script engine's saved data/RNG streams. Replay
	// harnesses compare it tick by tick; it is not a gameplay input.
	std::uint64_t StateHash();

	// Saves/restores the script registry (`vangers.save`) for a game save slot.
	// Pending live commands and their results are discarded on load.
	bool SaveScriptState(std::string *data, std::string *error = nullptr);
	bool LoadScriptState(std::string_view data, std::string *error = nullptr);
	// Full-game recovery mode. A save whose type catalog or pack list differs is
	// still loaded; unknown scripted entities are dropped and type-version
	// changes are accepted with warnings instead of failing the whole save.
	// Strict mode remains the default for tests and explicit callers.
	void SetSaveRecoveryEnabled(bool enabled) noexcept {
		save_recovery_enabled_ = enabled;
	}
	bool SaveRecoveryEnabled() const noexcept {
		return save_recovery_enabled_;
	}
	const std::vector<std::string> &LastSaveWarnings() const noexcept {
		return last_save_warnings_;
	}
	bool LoadScriptStateRecovering(
		std::string_view data,
		std::string *error = nullptr,
		std::vector<std::string> *warnings = nullptr
	);
	ScriptEngine &Engine() noexcept {
		return engine_;
	}
	GameData &Data() noexcept {
		return data_;
	}
	// Schema 2 modes compiled from loaded mods. Separate from GameData's
	// legacy/content mode registry, which stays sealed after startup.
	const GameModeRegistry &ModGameModes() const noexcept {
		return mod_modes_;
	}
	// Schema 2 object types compiled from loaded mods. Empty until
	// initialization; the network object registry merges them with GameData.
	const TypeRegistry &ModTypes() const noexcept {
		return mod_types_;
	}
	// Aggregate VANGERS-MODS/2 hashes of the loaded mod set. The game config
	// sends them as join gates; an uninitialized session returns zeros.
	ModHashSet AggregateModHashes() const;
	// Null when the type registry is not sealed or behavior registration failed.
	ScriptedObjectRuntime *ScriptedObjects() noexcept {
		return scripted_runtime_.get();
	}
	ScriptedObjectRuntime *ScriptedEffects() noexcept {
		return scripted_effects_.get();
	}
	// Null when the category has no scripted runtime or the registry is not
	// sealed. Categories: Object, Effect, Sensor, Engine, Bullet, Device.
	ScriptedObjectRuntime *ScriptedRuntime(TypeCategory category) noexcept;
	const std::string &LastScriptedError() const noexcept {
		return last_scripted_error_;
	}

	// Registers a tabutask notification or completion condition. The Lua
	// function must be on top of the engine stack; it is popped by the call.
	bool RegisterTabutaskHook(
		TabutaskEventType event,
		std::string_view work,
		std::string *error = nullptr
	);
	bool RegisterTabutaskCondition(std::string_view work, std::string *error = nullptr);
	// Delivers queued legacy task events (activate/resolve/erase/cycle) to Lua.
	bool
	DispatchTabutaskEvents(const std::vector<TabutaskEvent> &events, std::string *error = nullptr);
	// Snapshot of the legacy active tasks published before Tick.
	void SetTabutasks(std::vector<TabutaskState> tasks);
	const std::vector<TabutaskState> &Tabutasks() const noexcept {
		return tabutasks_;
	}
	// Ids that should be resolved GOOD after the current tick. Filled only in
	// On mode; shadow mode never returns completions.
	const std::vector<int> &CompletedTabutasks() const noexcept {
		return completed_tabutasks_;
	}
	std::uint64_t TabutaskFailures() const noexcept {
		return tabutask_failures_;
	}
	const std::string &LastTabutaskError() const noexcept {
		return last_tabutask_error_;
	}
	bool TabutaskHooksActive() const noexcept {
		return tabutask_ != nullptr && tabutask_->HasHandlers();
	}
	std::size_t TabutaskHandlerCount() const noexcept {
		return tabutask_ != nullptr ? tabutask_->HandlerCount() : 0;
	}
	std::size_t TabutaskConditionCount() const noexcept {
		return tabutask_ != nullptr ? tabutask_->ConditionCount() : 0;
	}
	std::size_t DroppedTabutaskConditionCalls() const noexcept {
		return tabutask_ != nullptr ? tabutask_->DroppedConditionCalls() : 0;
	}

  private:
	bool LoadScriptStateImpl(
		std::string_view data,
		std::string *error,
		bool recover,
		std::vector<std::string> *warnings
	);
	bool RegisterLua(std::string *error);
	bool InstallDecisions();
	void ClearDecisions();
	void InstallTextBridge();
	void ClearTextBridge();
	bool CallLiveDecision(
		std::string_view function_name,
		std::initializer_list<DecisionValue> arguments,
		std::vector<DecisionValue> *results
	);
	void RecordDecisionError(std::string message);
	void RecordTabutaskError(std::string message);
	void RecordModeError(std::string message);
	bool DispatchGameModeHooks(std::string *error = nullptr);
	void TickLiveMode();
	bool CallGameModeHook(std::string_view hook, bool finished, std::string *error = nullptr);
	void PushGameModeContext(lua_State *L, bool finished);
	void ClearGameModeHandlers();
	static int LuaModeRegister(lua_State *L);
	static int LuaModeContext(lua_State *L);
	static int LuaModeConfig(lua_State *L);
	static int LuaModeObjectType(lua_State *L);
	static int LuaModeFinish(lua_State *L);
	static int LuaModeSetCompass(lua_State *L);
	static int LuaModeSetSpawn(lua_State *L);
	static int LuaModeMessage(lua_State *L);
	static int LuaModeDispatch(lua_State *L);
	bool ApplyCommands(std::string *error = nullptr);
	bool DrainIntents(std::string *error = nullptr);
	void DrainNetworkIntents();
	static const char *CommandDomain(LiveCommandType type);
	bool CommandDomainAllowed(LiveCommandType type) const;

	ScriptEngine engine_;
	GameData data_;
	TypeRegistry mod_types_;
	GameModeRegistry mod_modes_;
	std::map<std::uint32_t, core::ActorState> actors_;
	LiveShop shop_;
	std::unique_ptr<LuaGameplayHooks> hooks_;
	std::unique_ptr<ScriptHost> host_;
	std::unique_ptr<ScriptedObjectRuntime> scripted_runtime_;
	std::unique_ptr<ScriptedObjectRuntime> scripted_effects_;
	std::unique_ptr<ScriptedObjectRuntime> scripted_sensors_;
	std::unique_ptr<ScriptedObjectRuntime> scripted_engines_;
	std::unique_ptr<ScriptedObjectRuntime> scripted_bullets_;
	std::unique_ptr<ScriptedObjectRuntime> scripted_devices_;
	std::unique_ptr<TabutaskHost> tabutask_;
	std::vector<TabutaskState> tabutasks_;
	std::vector<int> completed_tabutasks_;
	std::uint64_t tabutask_failures_ = 0;
	std::string last_tabutask_error_;
	std::string last_scripted_error_;
	bool save_recovery_enabled_ = false;
	std::vector<std::string> last_save_warnings_;
	std::vector<LiveCommand> commands_;
	std::vector<LiveCommandResult> command_results_;
	std::vector<LiveModuleInfo> modules_;
	core::GameplayDecisions decisions_;
	core::TextBridge text_bridge_;
	std::uint64_t decision_failures_ = 0;
	std::string last_decision_error_;
	std::string mod_error_;
	bool decisions_installed_ = false;
	bool text_bridge_installed_ = false;
	LiveCommandSink *command_sink_ = nullptr;
	LiveEffectSink *effect_sink_ = nullptr;
	LiveAudioSink *audio_sink_ = nullptr;
	LivePhysicalSink *physical_sink_ = nullptr;
	LiveNetworkSink *network_sink_ = nullptr;
	LiveModeSink *mode_sink_ = nullptr;
	LiveGameModeContext game_mode_context_;
	std::int64_t now_ms_ = 0;
	std::map<std::string, int> game_mode_handlers_;
	std::string active_game_mode_name_;
	std::string game_mode_finish_reason_;
	bool game_mode_started_ = false;
	bool game_mode_host_ = false;
	bool game_mode_finished_ = false;
	bool game_mode_finish_requested_ = false;
	std::string live_mode_name_;
	bool live_mode_started_ = false;
	bool live_mode_host_ = false;
	bool live_mode_finished_reported_ = false;
	std::int64_t live_mode_last_now_ms_ = 0;
	std::uint64_t mode_failures_ = 0;
	std::string last_mode_error_;
	std::vector<LiveNetworkCreateRequest> network_creates_;
	std::vector<LiveNetworkUpdateRequest> network_updates_;
	std::vector<std::uint64_t> network_deletes_;
	std::vector<LiveNetworkAction> net_actions_;
	struct QueuedNetworkEvent {
		LiveNetworkEventKind kind = LiveNetworkEventKind::Created;
		LiveNetworkEntity entity;
	};
	std::vector<QueuedNetworkEvent> network_events_;
	std::vector<LiveNetworkRejection> network_rejections_;
	std::uint64_t network_intents_applied_ = 0;
	std::uint64_t network_events_dropped_ = 0;
	std::string last_network_error_;
	std::uint64_t effect_requests_applied_ = 0;
	std::uint64_t audio_requests_applied_ = 0;
	std::uint64_t intent_requests_dropped_ = 0;
	std::string last_intent_error_;
	std::vector<std::string> allowed_domains_;
	bool ext_types_enabled_ = false;
	bool command_application_enabled_ = true;
	std::string scripts_root_;
	std::string data_root_;
	std::uint64_t tick_ = 0;
	std::unique_ptr<WorldReadAdapter> world_adapter_;
	std::vector<LiveInputEvent> input_events_;
	bool initialized_ = false;
	bool reload_requested_ = false;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_LIVE_SESSION_H
