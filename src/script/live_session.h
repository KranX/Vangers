#ifndef VANGERS_SCRIPT_LIVE_SESSION_H
#define VANGERS_SCRIPT_LIVE_SESSION_H

#include "core/universe.h"
#include "script_engine.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace vangers::script {

class LuaGameplayHooks;

// Read-only bridge from a running game's uvsVanger list into the scripting
// layer. It owns the Lua VM, publishes vangers.game snapshots and emits the
// normal entity/world tick events. Commands are intentionally not applied
// until the live command validators are in place.
class LiveScriptSession {
  public:
	explicit LiveScriptSession(std::string scripts_root = "scripts");
	~LiveScriptSession();

	LiveScriptSession(const LiveScriptSession &) = delete;
	LiveScriptSession &operator=(const LiveScriptSession &) = delete;

	bool Initialize(std::string *error = nullptr);
	void Shutdown();
	bool IsInitialized() const noexcept;

	bool SetActors(std::vector<core::ActorState> actors, std::string *error = nullptr);
	bool Tick(std::uint64_t tick, std::string *error = nullptr);

	const std::map<std::uint32_t, core::ActorState> &Actors() const noexcept {
		return actors_;
	}
	std::uint64_t CurrentTick() const noexcept {
		return tick_;
	}
	ScriptEngine &Engine() noexcept {
		return engine_;
	}

  private:
	bool RegisterLua(std::string *error);

	ScriptEngine engine_;
	std::map<std::uint32_t, core::ActorState> actors_;
	std::unique_ptr<LuaGameplayHooks> hooks_;
	std::string scripts_root_;
	std::uint64_t tick_ = 0;
	bool initialized_ = false;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_LIVE_SESSION_H
