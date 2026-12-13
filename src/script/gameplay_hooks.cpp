#include "gameplay_hooks.h"

#include "script_engine.h"

namespace vangers::script {

LuaGameplayHooks::LuaGameplayHooks(ScriptEngine &engine): engine_(engine) {}

bool LuaGameplayHooks::OnTickStart(std::uint64_t tick, std::string *error) {
	return engine_.UpdateTimers(tick, error);
}

bool LuaGameplayHooks::OnEntityTick(EntityHandle entity, std::uint64_t tick, std::string *error) {
	return engine_.Emit("entity.tick", tick, entity, error);
}

bool LuaGameplayHooks::OnGameEvent(std::string_view event, std::uint64_t tick, std::string *error) {
	return engine_.Emit(event, tick, error);
}

} // namespace vangers::script
