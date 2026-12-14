#ifndef VANGERS_SCRIPT_GAMEPLAY_HOOKS_H
#define VANGERS_SCRIPT_GAMEPLAY_HOOKS_H

#include "object_handle.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace vangers::script {

class ScriptEngine;

// Seam between the game/headless core and Lua behavior. The core calls
// hooks; hooks translate them into Lua events. The core remains responsible
// for validating and applying commands.
class GameplayHooks {
  public:
	virtual ~GameplayHooks() = default;

	// Hosts without timers can keep the default no-op.
	virtual bool OnTickStart(std::uint64_t tick, std::string *error) {
		(void)tick;
		(void)error;
		return true;
	}
	virtual bool OnObjectTick(ObjectHandle object, std::uint64_t tick, std::string *error) = 0;
	virtual bool OnGameEvent(std::string_view event, std::uint64_t tick, std::string *error) = 0;
};

class LuaGameplayHooks: public GameplayHooks {
  public:
	explicit LuaGameplayHooks(ScriptEngine &engine);

	// Advances script timers before object/world events for the tick.
	bool OnTickStart(std::uint64_t tick, std::string *error) override;
	bool OnObjectTick(ObjectHandle object, std::uint64_t tick, std::string *error) override;
	bool OnGameEvent(std::string_view event, std::uint64_t tick, std::string *error) override;

  private:
	ScriptEngine &engine_;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_GAMEPLAY_HOOKS_H
