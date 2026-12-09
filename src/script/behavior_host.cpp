#include "behavior_host.h"

#include "script_engine.h"
#include "script_host.h"
#include "type_registry.h"

#include <algorithm>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

namespace vangers::script {
namespace {

constexpr std::size_t kMaxBehaviors = 64;

void PushContext(lua_State *L, const BehaviorContext &context) {
	lua_newtable(L);
	lua_pushinteger(L, static_cast<lua_Integer>(context.id));
	lua_setfield(L, -2, "id");
	lua_pushlstring(L, context.type.data(), context.type.size());
	lua_setfield(L, -2, "type");
	lua_pushlstring(L, context.name.data(), context.name.size());
	lua_setfield(L, -2, "name");
	lua_pushinteger(L, static_cast<lua_Integer>(context.x));
	lua_setfield(L, -2, "x");
	lua_pushinteger(L, static_cast<lua_Integer>(context.y));
	lua_setfield(L, -2, "y");
	lua_pushinteger(L, static_cast<lua_Integer>(context.z));
	lua_setfield(L, -2, "z");
	lua_pushinteger(L, static_cast<lua_Integer>(context.tick));
	lua_setfield(L, -2, "tick");
	lua_pushinteger(L, static_cast<lua_Integer>(context.owner_id));
	lua_setfield(L, -2, "owner_id");
	lua_pushinteger(L, static_cast<lua_Integer>(context.slot));
	lua_setfield(L, -2, "slot");
	lua_pushinteger(L, static_cast<lua_Integer>(context.ammo));
	lua_setfield(L, -2, "ammo");
	lua_pushinteger(L, static_cast<lua_Integer>(context.cooldown));
	lua_setfield(L, -2, "cooldown");
}

} // namespace

BehaviorHost::BehaviorHost(ScriptEngine &engine, ScriptHost &host): engine_(engine), host_(host) {}

bool BehaviorHost::Register(
	std::string_view type,
	std::string_view module,
	std::string *error,
	TypeCategory category
) {
	if (type.empty() || type.size() > 96) {
		if (error != nullptr) {
			*error = "behavior type must be 1..96 bytes";
		}
		return false;
	}
	if (!TypeRegistry::ValidateName(type, category, error)) {
		return false;
	}
	if (module.empty() || module.size() > 96) {
		if (error != nullptr) {
			*error = "behavior module must be 1..96 bytes";
		}
		return false;
	}
	if (modules_.size() >= kMaxBehaviors) {
		if (error != nullptr) {
			*error = "behavior registry is full";
		}
		return false;
	}
	if (modules_.find(std::string(type)) != modules_.end()) {
		if (error != nullptr) {
			*error = "behavior already registered: " + std::string(type);
		}
		return false;
	}
	if (!host_.RequireModule(module, error)) {
		return false;
	}
	if (!host_.PushModuleValue(module)) {
		if (error != nullptr) {
			*error = "behavior module did not return a value: " + std::string(module);
		}
		return false;
	}
	lua_State *L = engine_.LuaState();
	if (L == nullptr) {
		return false;
	}
	if (!lua_istable(L, -1)) {
		lua_pop(L, 1);
		if (error != nullptr) {
			*error = "behavior module must return a table: " + std::string(module);
		}
		return false;
	}
	static const char *const hooks[] = {
		"spawn",
		"tick",
		"touch",
		"destroy",
		"device_in",
		"device_out",
		"device_active",
		"device_deactive",
		"device_quant",
		"device_empty",
	};
	for (const char *hook : hooks) {
		lua_getfield(L, -1, hook);
		if (!lua_isnil(L, -1) && !lua_isfunction(L, -1)) {
			lua_pop(L, 2);
			if (error != nullptr) {
				*error = "behavior hook " + std::string(hook) + " must be a function";
			}
			return false;
		}
		lua_pop(L, 1);
	}
	lua_pop(L, 1);
	modules_.emplace(std::string(type), std::string(module));
	return true;
}

std::size_t BehaviorHost::RegisterFromRegistry(
	const TypeRegistry &registry,
	std::string *error
) {
	if (!registry.IsSealed()) {
		if (error != nullptr) {
			*error = "type registry must be sealed before behavior registration";
		}
		return 0;
	}
	std::size_t registered = 0;
	std::string first_error;
	static const TypeCategory categories[] = {
		TypeCategory::Object,
		TypeCategory::Effect,
		TypeCategory::Sensor,
		TypeCategory::Engine,
		TypeCategory::Bullet,
		TypeCategory::Device,
	};
	for (TypeCategory category : categories) {
		for (const TypeRecord &record : registry.List(category)) {
			if (record.behavior.empty() || Has(record.name)) {
				continue;
			}
			std::string register_error;
			if (Register(
					record.name,
					record.behavior,
					&register_error,
					record.category
				)) {
				++registered;
			} else if (first_error.empty()) {
				first_error = register_error;
			}
		}
	}
	if (!first_error.empty() && error != nullptr) {
		*error = first_error;
	}
	return registered;
}

bool BehaviorHost::Spawn(const BehaviorContext &context, std::string *error) {
	return Call(context.type, "spawn", &context, nullptr, error);
}

bool BehaviorHost::Tick(const BehaviorContext &context, std::string *error) {
	return Call(context.type, "tick", &context, nullptr, error);
}

bool BehaviorHost::Touch(
	const BehaviorContext &context,
	const BehaviorContext &other,
	std::string *error
) {
	return Call(context.type, "touch", &context, &other, error);
}

bool BehaviorHost::Destroy(const BehaviorContext &context, std::string *error) {
	return Call(context.type, "destroy", &context, nullptr, error);
}

bool BehaviorHost::CallHook(
	std::string_view type,
	std::string_view hook,
	const BehaviorContext &context,
	std::string *error
) {
	const std::string hook_name(hook);
	return Call(type, hook_name.c_str(), &context, nullptr, error);
}

bool BehaviorHost::Has(std::string_view type) const {
	return modules_.find(std::string(type)) != modules_.end();
}

bool BehaviorHost::Call(
	std::string_view type,
	const char *hook,
	const BehaviorContext *context,
	const BehaviorContext *other,
	std::string *error
) {
	const auto found = modules_.find(std::string(type));
	if (found == modules_.end()) {
		if (error != nullptr) {
			*error = "unknown behavior type: " + std::string(type);
		}
		return false;
	}
	if (!host_.PushModuleValue(found->second)) {
		if (error != nullptr) {
			*error = "behavior module value is unavailable: " + found->second;
		}
		return false;
	}
	lua_State *L = engine_.LuaState();
	if (L == nullptr || !lua_istable(L, -1)) {
		lua_pop(L, 1);
		if (error != nullptr) {
			*error = "behavior module is not a table: " + found->second;
		}
		return false;
	}
	lua_getfield(L, -1, hook);
	if (lua_isnil(L, -1)) {
		lua_pop(L, 2);
		return true;
	}
	if (!lua_isfunction(L, -1)) {
		lua_pop(L, 2);
		if (error != nullptr) {
			*error = "behavior hook " + std::string(hook) + " is not a function";
		}
		return false;
	}
	PushContext(L, *context);
	int arguments = 1;
	if (other != nullptr) {
		PushContext(L, *other);
		arguments = 2;
	}
	std::string call_error;
	if (!engine_.CallWithBudget(arguments, 0, &call_error)) {
		if (error != nullptr) {
			*error = call_error.empty() ? "behavior hook failed" : call_error;
		}
		lua_pop(L, 1); // module table
		return false;
	}
	lua_pop(L, 1); // module table
	return true;
}

} // namespace vangers::script
