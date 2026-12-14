#ifndef VANGERS_SCRIPT_ENGINE_H
#define VANGERS_SCRIPT_ENGINE_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "object_handle.h"

struct lua_State;

namespace vangers::script {

// Resource limits for one script engine/VM. The defaults are deliberately
// conservative: gameplay scripts should be cheap, and a runaway mod must not
// take down the game.
struct ScriptLimits {
	std::size_t memory_bytes = 64u * 1024u * 1024u;
	std::uint64_t instruction_budget = 10'000'000;
	int instruction_check_interval = 1'000;
	// Optional wall-clock guard for expensive C-level work. Zero disables it.
	int wall_clock_budget_ms = 0;
};

enum class EventFieldType {
	String,
	Integer,
	Boolean,
};

struct EventField {
	std::string name;
	EventFieldType type = EventFieldType::String;
	std::string string_value;
	std::int64_t integer_value = 0;
	bool boolean_value = false;
};

// Scalar value passed to/from a live decision function. Decisions stay
// intentionally small: numbers, booleans and strings cover the pure gameplay
// rules without exposing Lua tables or handles to C++ callers.
enum class DecisionValueKind {
	Number,
	Boolean,
	String,
};

struct DecisionValue {
	DecisionValueKind kind = DecisionValueKind::Number;
	double number = 0.0;
	bool boolean = false;
	std::string text;

	static DecisionValue Number(double value);
	static DecisionValue Boolean(bool value);
	static DecisionValue String(std::string value);

	int AsInt() const;
	bool AsBool() const;
};

struct ScriptStats {
	std::size_t memory_used = 0;
	std::size_t memory_peak = 0;
	std::uint64_t instructions = 0;
	std::uint64_t calls = 0;
	std::uint64_t errors = 0;
};

// Transient host requests emitted by `vangers.fx`/`vangers.audio`. The host
// drains them after the Lua phase; they are not persisted in save state.
struct EffectRequest {
	std::string kind;
	std::string name;
	std::string placement;
	int x = 0;
	int y = 0;
	int power = 0;
	int effect_id = 0;
};

enum class AudioRequestKind {
	Effect,
	Music,
};

struct AudioRequest {
	std::string name;
	int distance = 0;
	AudioRequestKind kind = AudioRequestKind::Effect;
};

// Owns an isolated Lua state. The engine opens only the safe standard
// libraries (base, table, string, math, utf8, coroutine); io, os, package,
// debug and the file-loading base functions are not exposed.
struct ReplayMetadata {
	// Wire metadata version, independent from `kApiVersion`.
	std::uint32_t format_version = 1;
	int api_version = 0;
	std::uint64_t source_hash = 0;
	std::uint64_t tick = 0;
	// Empty for version 1 metadata.
	std::string engine_version;
};

class ScriptEngine {
  public:
	static constexpr int kApiVersion = 2;

	explicit ScriptEngine(ScriptLimits limits = {});
	~ScriptEngine();

	ScriptEngine(const ScriptEngine &) = delete;
	ScriptEngine &operator=(const ScriptEngine &) = delete;

	bool Initialize(std::string *error = nullptr);
	void Shutdown();
	bool IsInitialized() const noexcept;

	// Loads and executes a chunk. The chunk is expected to define functions or
	// tables; return values are discarded. `chunk_name` is used in errors.
	bool
	LoadString(std::string_view chunk, std::string_view chunk_name, std::string *error = nullptr);

	// Reads a script through the host file API, then calls LoadString.
	bool LoadFile(const std::string &path, std::string *error = nullptr);

	// Executes a file without resetting the outer protected call's instruction
	// budget or hook. Used by the module loader from inside a host callback.
	bool ExecuteFileNested(const std::string &path, std::string *error = nullptr);

	// Executes a module file in a fresh environment whose reads fall back to
	// the global table, so one module's globals do not leak into another.
	// The chunk's return value (or `true` when it returns nothing) becomes the
	// value returned by `vangers.api.require`. Event subscriptions and timers
	// created while the chunk runs, or from its later callbacks, are tagged
	// with `module_name` for ClearModuleRuntime.
	bool ExecuteFileIsolated(
		const std::string &path,
		std::string_view module_name,
		std::string *error = nullptr,
		bool hide_vangers = false
	);

	// Pushes the cached module value onto the Lua stack. Returns false and
	// pushes nothing when the module has no cached value.
	bool PushModuleValue(std::string_view module_name);

	// Publishes loaded mod tables as a read-only `vangers.mods` table for core
	// scripts. Missing module values are skipped.
	bool PublishMods(
		const std::vector<std::string> &module_names,
		std::string *error = nullptr
	);

	// Removes event subscriptions and timers owned by `module_name`, then
	// releases its environment and cached value. Other modules are unaffected.
	void ClearModuleRuntime(std::string_view module_name);

	// Re-executes a previously loaded file in the same VM. The file is read
	// again, so this is suitable for development hot reload.
	bool ReloadFile(const std::string &path, std::string *error = nullptr);

	// Calls a global function with no arguments. Used by the event scheduler
	// until the full host API lands.
	bool Call(std::string_view function_name, std::string *error = nullptr);

	// Protected-calls the function at the top of the stack (with `nargs`
	// arguments above it) under the instruction budget and error hook. Host
	// callbacks that invoke Lua directly must use this instead of lua_pcall.
	// Nested calls keep the outer budget and hook. On failure the stack is
	// restored to the function's table while `error` receives the message.
	bool CallWithBudget(int nargs, int nresults, std::string *error = nullptr);
	// Same protected call with an explicit phase instruction budget (appendix
	// B.4). A nested call keeps the outer budget.
	bool CallWithBudget(
		int nargs,
		int nresults,
		std::uint64_t instruction_budget,
		std::string *error = nullptr
	);

	// Dispatches a named event to Lua subscribers registered through
	// `vangers.events.on`. The event table contains `kind` and `tick`.
	bool Emit(std::string_view event_name, std::uint64_t tick, std::string *error = nullptr);
	bool Emit(
		std::string_view event_name,
		std::uint64_t tick,
		const std::vector<EventField> &fields,
		std::string *error = nullptr
	);

	// Dispatches an actor-scoped event. The event table also contains an
	// `entity` table with `index` and `generation`.
	bool Emit(
		std::string_view event_name,
		std::uint64_t tick,
		ObjectHandle object,
		std::string *error = nullptr
	);

	// Removes all Lua event subscriptions. Call this before reloading a module
	// that registers callbacks, or when tearing down a game session.
	void ClearEventSubscriptions();

	// Advances deterministic script timers to `tick`. Timers are driven by the
	// game tick, never by wall-clock time. Repeating timers are rescheduled from
	// the current tick to avoid catch-up bursts after a pause.
	bool UpdateTimers(std::uint64_t tick, std::string *error = nullptr);
	void ClearTimers();

	// Clears named RNG streams. The next access reseeds each stream
	// deterministically from its name; use on a new game/session.
	void ResetRandomStreams();

	// Transient effect/audio intents. The host drains them after the Lua phase;
	// `Clear...` is called at the start or end of a frame. They do not enter
	// save state or replay hashes.
	const std::vector<EffectRequest> &EffectRequests() const noexcept;
	const std::vector<AudioRequest> &AudioRequests() const noexcept;
	void ClearEffectRequests();
	void ClearAudioRequests();

	// Sorted snapshot of named RNG stream states. Replay diagnostics use it to
	// hash script randomness without changing save-state compatibility.
	std::vector<std::pair<std::string, std::uint32_t>> RandomStreams() const;

	// Serializes/restores modern and legacy RNG stream states in a separate
	// VRS1 container. Kept out of VSS1 so older script saves stay compatible.
	bool SaveRandomStreams(std::string *data, std::string *error = nullptr) const;
	bool LoadRandomStreams(std::string_view data, std::string *error = nullptr);

	// Serializes named timer schedules and named event subscriptions in a VTS1
	// container. Timers store their remaining tick distance, so the state is
	// independent of the absolute tick of the save. On load, a script must have
	// re-registered the same names; unmatched records are ignored because
	// callbacks cannot be serialized.
	bool SaveRuntimeState(std::string *data, std::string *error = nullptr) const;
	bool LoadRuntimeState(std::string_view data, std::string *error = nullptr);

	// Replay metadata: API version, deterministic hash of the source files
	// loaded through LoadFile/ExecuteFileNested, and the current tick.
	ReplayMetadata CurrentReplayMetadata() const noexcept;
	bool SaveReplayMetadata(std::string *data, std::string *error = nullptr) const;
	bool LoadReplayMetadata(
		std::string_view data,
		ReplayMetadata *metadata,
		std::string *error = nullptr
	) const;

	// Serializes the data registered through `vangers.save` (primitives and
	// nested tables only). Functions, userdata and threads are rejected.
	bool SaveState(std::string *data, std::string *error = nullptr);
	bool LoadState(std::string_view data, std::string *error = nullptr);
	void ClearState();

	// Evaluates an expression in the current global environment and returns a
	// number. Intended for diagnostics and tests, not for gameplay code.
	bool EvaluateNumber(std::string_view expression, double *result, std::string *error = nullptr);

	// Calls a scalar decision function by dotted path (for example
	// `vangers.live.decisions.vanger_event`). Arguments are positional; the
	// return values are collected in order. Errors leave `results` empty and
	// never unwind the host; callers should fall back to their C++ rule.
	bool CallDecision(
		std::string_view function_name,
		const std::vector<DecisionValue> &arguments,
		std::vector<DecisionValue> *results,
		std::string *error = nullptr
	);

	ScriptStats Stats() const noexcept;
	const ScriptLimits &Limits() const noexcept;

	// Optional sink for `vangers.log` lines. When unset, lines go to stderr.
	using LogCallback = std::function<void(std::string_view line)>;
	void SetLogCallback(LogCallback callback);

	// Host-binding escape hatch. Returns null before Initialize()/after
	// Shutdown(). Gameplay scripts must use the vangers.* modules, not this.
	lua_State *LuaState() noexcept;

  private:
	struct Impl;
	std::unique_ptr<Impl> impl_;

	bool ProtectedCall(
		int nargs,
		int nresults,
		std::string *error,
		std::uint64_t instruction_budget = 0
	);
	bool DispatchEvent(std::string_view event_name, std::string *error);
	bool EmitImpl(
		std::string_view event_name,
		std::uint64_t tick,
		const ObjectHandle *object,
		std::string *error
	);
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_ENGINE_H
