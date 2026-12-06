#include "live_session.h"

#include "gameplay_hooks.h"
#include "script_host.h"

#include <utility>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

namespace vangers::script {
namespace {

LiveScriptSession *SessionFromUpvalue(lua_State *L) {
	return static_cast<LiveScriptSession *>(lua_touserdata(L, lua_upvalueindex(1)));
}

void PushActorTable(lua_State *L, const core::ActorState &actor) {
	lua_newtable(L);
	lua_pushinteger(L, static_cast<lua_Integer>(actor.id));
	lua_setfield(L, -2, "id");
	lua_pushlstring(L, actor.name.data(), actor.name.size());
	lua_setfield(L, -2, "name");
	lua_pushlstring(L, actor.kind.data(), actor.kind.size());
	lua_setfield(L, -2, "kind");
	lua_pushlstring(L, actor.world.data(), actor.world.size());
	lua_setfield(L, -2, "world");
	lua_pushlstring(L, actor.town.data(), actor.town.size());
	lua_setfield(L, -2, "town");
	lua_pushinteger(L, actor.x);
	lua_setfield(L, -2, "x");
	lua_pushinteger(L, actor.y);
	lua_setfield(L, -2, "y");
	lua_pushinteger(L, actor.armor);
	lua_setfield(L, -2, "armor");
	lua_pushinteger(L, actor.credits);
	lua_setfield(L, -2, "credits");

	lua_newtable(L);
	for (const auto &entry : actor.inventory.Items()) {
		lua_pushinteger(L, entry.second);
		lua_setfield(L, -2, entry.first.c_str());
	}
	lua_setfield(L, -2, "inventory");
}

int LuaGameGet(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	const lua_Integer id = luaL_checkinteger(L, 1);
	if (id < 0) {
		lua_pushnil(L);
		return 1;
	}
	const auto found = session->Actors().find(static_cast<std::uint32_t>(id));
	if (found == session->Actors().end()) {
		lua_pushnil(L);
		return 1;
	}
	PushActorTable(L, found->second);
	return 1;
}

int LuaGameActors(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}

	lua_newtable(L);
	lua_Integer position = 1;
	for (const auto &actor : session->Actors()) {
		PushActorTable(L, actor.second);
		lua_seti(L, -2, position++);
	}
	return 1;
}

int LuaGameTick(lua_State *L) {
	LiveScriptSession *session = SessionFromUpvalue(L);
	if (session == nullptr) {
		return luaL_error(L, "vangers.game is unavailable");
	}
	lua_pushinteger(L, static_cast<lua_Integer>(session->CurrentTick()));
	return 1;
}

} // namespace

LiveScriptSession::LiveScriptSession(std::string scripts_root)
	: scripts_root_(std::move(scripts_root)) {}

LiveScriptSession::~LiveScriptSession() {
	Shutdown();
}

bool LiveScriptSession::Initialize(std::string *error) {
	if (initialized_) {
		return true;
	}
	if (!engine_.Initialize(error)) {
		return false;
	}
	if (!RegisterLua(error)) {
		engine_.Shutdown();
		return false;
	}

	ScriptHost host(engine_, scripts_root_);
	if (!host.Load("live/init.lua", error)) {
		engine_.Shutdown();
		return false;
	}

	hooks_ = std::make_unique<LuaGameplayHooks>(engine_);
	initialized_ = true;
	return true;
}

void LiveScriptSession::Shutdown() {
	if (hooks_ != nullptr) {
		hooks_.reset();
	}
	if (engine_.IsInitialized()) {
		engine_.Shutdown();
	}
	actors_.clear();
	initialized_ = false;
	tick_ = 0;
}

bool LiveScriptSession::IsInitialized() const noexcept {
	return initialized_;
}

bool LiveScriptSession::SetActors(std::vector<core::ActorState> actors, std::string *error) {
	std::map<std::uint32_t, core::ActorState> next;
	for (core::ActorState &actor : actors) {
		if (next.find(actor.id) != next.end()) {
			if (error != nullptr) {
				*error = "duplicate live actor id";
			}
			return false;
		}
		next.emplace(actor.id, std::move(actor));
	}
	actors_ = std::move(next);
	return true;
}

bool LiveScriptSession::Tick(std::uint64_t tick, std::string *error) {
	if (!initialized_ || hooks_ == nullptr) {
		if (error != nullptr) {
			*error = "live script session is not initialized";
		}
		return false;
	}

	tick_ = tick;
	if (!engine_.UpdateTimers(tick, error)) {
		return false;
	}
	for (const auto &actor : actors_) {
		EntityHandle handle;
		handle.index = actor.first;
		handle.generation = 1;
		if (!hooks_->OnEntityTick(handle, tick, error)) {
			return false;
		}
	}
	return hooks_->OnGameEvent("world.tick", tick, error);
}

bool LiveScriptSession::RegisterLua(std::string *error) {
	lua_State *L = engine_.LuaState();
	if (L == nullptr) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}

	lua_getglobal(L, "vangers");
	if (!lua_istable(L, -1)) {
		lua_pop(L, 1);
		if (error != nullptr) {
			*error = "vangers host table is missing";
		}
		return false;
	}

	lua_newtable(L);
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameGet, 1);
	lua_setfield(L, -2, "get");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameActors, 1);
	lua_setfield(L, -2, "actors");

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, LuaGameTick, 1);
	lua_setfield(L, -2, "tick");

	lua_setfield(L, -2, "game");
	lua_pop(L, 1); // vangers
	return true;
}

} // namespace vangers::script
