#include "tabutask_host.h"

#include "core/tabutask_names.h"
#include "game_data.h"
#include "script_engine.h"

#include <algorithm>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

namespace vangers::script {
namespace {

constexpr std::size_t kMaxHandlers = 64;
constexpr std::size_t kMaxConditionCalls = 32;
constexpr std::size_t kMaxNameLength = 96;
constexpr const char *kCanonicalPrefix = "base:tabutask/";

bool NormalizeWork(
	const GameData *data,
	std::string_view work,
	std::string *canonical,
	std::string *short_name,
	int *work_id,
	std::string *error
) {
	if (work.empty() || work.size() > kMaxNameLength ||
		work.find('\0') != std::string_view::npos) {
		if (error != nullptr) {
			*error = "tabutask work must be 1..96 bytes";
		}
		return false;
	}
	if (work == "*") {
		if (canonical != nullptr) {
			*canonical = "*";
		}
		if (short_name != nullptr) {
			short_name->clear();
		}
		if (work_id != nullptr) {
			*work_id = -1;
		}
		return true;
	}

	std::string_view short_view = work;
	const std::string_view prefix(kCanonicalPrefix);
	if (short_view.substr(0, prefix.size()) == prefix) {
		short_view.remove_prefix(prefix.size());
	}
	int id = core::TabutaskWorkId(short_view);
	if (id < 0 && data != nullptr) {
		// Pack works are registered under their canonical `<pack>:...` name.
		id = data->FindTabutaskWorkId(work);
		if (id >= 0) {
			if (canonical != nullptr) {
				canonical->assign(work);
			}
			if (short_name != nullptr) {
				const std::size_t slash = work.find_last_of('/');
				short_name->assign(
					slash == std::string_view::npos ? work : work.substr(slash + 1)
				);
			}
			if (work_id != nullptr) {
				*work_id = id;
			}
			return true;
		}
	}
	if (id < 0) {
		if (error != nullptr) {
			*error = "unknown tabutask work: " + std::string(work);
		}
		return false;
	}
	if (canonical != nullptr) {
		canonical->assign(kCanonicalPrefix);
		canonical->append(short_view);
	}
	if (short_name != nullptr) {
		short_name->assign(short_view);
	}
	if (work_id != nullptr) {
		*work_id = id;
	}
	return true;
}

const char *ResolutionText(int resolution) {
	if (resolution > 0) {
		return "good";
	}
	if (resolution < 0) {
		return "bad";
	}
	return nullptr;
}

} // namespace

const char *TabutaskEventName(TabutaskEventType type) {
	switch (type) {
	case TabutaskEventType::Activate:
		return "activate";
	case TabutaskEventType::Resolve:
		return "resolve";
	case TabutaskEventType::Erase:
		return "erase";
	case TabutaskEventType::Cycle:
		return "cycle";
	}
	return "activate";
}

bool ParseTabutaskEvent(std::string_view name, TabutaskEventType *type) {
	if (type == nullptr) {
		return false;
	}
	if (name == "activate") {
		*type = TabutaskEventType::Activate;
		return true;
	}
	if (name == "resolve") {
		*type = TabutaskEventType::Resolve;
		return true;
	}
	if (name == "erase") {
		*type = TabutaskEventType::Erase;
		return true;
	}
	if (name == "cycle") {
		*type = TabutaskEventType::Cycle;
		return true;
	}
	return false;
}

TabutaskHost::TabutaskHost(ScriptEngine &engine, const GameData *data)
	: engine_(engine), data_(data) {}

TabutaskHost::~TabutaskHost() {
	Clear();
}

bool TabutaskHost::Register(
	TabutaskEventType event,
	std::string_view work,
	lua_State *L,
	std::string *error
) {
	if (L == nullptr || L != engine_.LuaState()) {
		if (error != nullptr) {
			*error = "tabutask host Lua state is unavailable";
		}
		if (L != nullptr && lua_gettop(L) > 0) {
			lua_pop(L, 1);
		}
		return false;
	}
	const bool is_function = lua_isfunction(L, -1) != 0;
	int ref = -1;
	if (is_function) {
		ref = luaL_ref(L, LUA_REGISTRYINDEX);
	} else {
		lua_pop(L, 1);
	}
	if (!is_function) {
		if (error != nullptr) {
			*error = "tabutask hook must be a function";
		}
		return false;
	}
	std::string canonical;
	if (!NormalizeWork(data_, work, &canonical, nullptr, nullptr, error)) {
		luaL_unref(L, LUA_REGISTRYINDEX, ref);
		return false;
	}
	if (notifications_.size() + conditions_.size() >= kMaxHandlers) {
		luaL_unref(L, LUA_REGISTRYINDEX, ref);
		if (error != nullptr) {
			*error = "tabutask hook registry is full";
		}
		return false;
	}
	Notification notification;
	notification.event = event;
	notification.work = std::move(canonical);
	notification.ref = ref;
	notifications_.push_back(std::move(notification));
	return true;
}

bool TabutaskHost::RegisterCondition(
	std::string_view work,
	lua_State *L,
	std::string *error
) {
	if (L == nullptr || L != engine_.LuaState()) {
		if (error != nullptr) {
			*error = "tabutask host Lua state is unavailable";
		}
		if (L != nullptr && lua_gettop(L) > 0) {
			lua_pop(L, 1);
		}
		return false;
	}
	const bool is_function = lua_isfunction(L, -1) != 0;
	int ref = -1;
	if (is_function) {
		ref = luaL_ref(L, LUA_REGISTRYINDEX);
	} else {
		lua_pop(L, 1);
	}
	if (!is_function) {
		if (error != nullptr) {
			*error = "tabutask condition must be a function";
		}
		return false;
	}
	std::string canonical;
	if (!NormalizeWork(data_, work, &canonical, nullptr, nullptr, error)) {
		luaL_unref(L, LUA_REGISTRYINDEX, ref);
		return false;
	}
	if (notifications_.size() + conditions_.size() >= kMaxHandlers) {
		luaL_unref(L, LUA_REGISTRYINDEX, ref);
		if (error != nullptr) {
			*error = "tabutask hook registry is full";
		}
		return false;
	}
	Condition condition;
	condition.work = std::move(canonical);
	condition.ref = ref;
	conditions_.push_back(std::move(condition));
	return true;
}

bool TabutaskHost::Notify(const TabutaskEvent &event, std::string *error) {
	if (error != nullptr) {
		error->clear();
	}
	if (notifications_.empty()) {
		return true;
	}
	const char *resolution = ResolutionText(event.resolution);
	std::string first_error;
	for (const Notification &notification : notifications_) {
		if (notification.event != event.type) {
			continue;
		}
		if (notification.work != "*" && notification.work != event.task.work) {
			continue;
		}
		std::string call_error;
		if (!CallHandler(
				notification.ref,
				event.task,
				resolution,
				false,
				nullptr,
				&call_error
			) &&
			first_error.empty()) {
			first_error = std::move(call_error);
		}
	}
	if (!first_error.empty()) {
		if (error != nullptr) {
			*error = std::move(first_error);
		}
		return false;
	}
	return true;
}

bool TabutaskHost::EvaluateConditions(
	const std::vector<TabutaskState> &tasks,
	std::vector<int> *complete,
	std::string *error
) {
	if (error != nullptr) {
		error->clear();
	}
	if (complete != nullptr) {
		complete->clear();
	}
	if (conditions_.empty()) {
		return true;
	}

	std::size_t calls = 0;
	std::string first_error;
	for (const TabutaskState &task : tasks) {
		bool completed = false;
		for (const Condition &condition : conditions_) {
			if (condition.work != "*" && condition.work != task.work) {
				continue;
			}
			if (calls >= kMaxConditionCalls) {
				++dropped_condition_calls_;
				continue;
			}
			++calls;
			bool result = false;
			std::string call_error;
			if (!CallHandler(
					condition.ref,
					task,
					nullptr,
					true,
					&result,
					&call_error
				)) {
				if (first_error.empty()) {
					first_error = std::move(call_error);
				}
				continue;
			}
			if (result) {
				completed = true;
				break;
			}
		}
		if (completed && complete != nullptr) {
			if (std::find(complete->begin(), complete->end(), task.id) ==
				complete->end()) {
				complete->push_back(task.id);
			}
		}
	}
	if (!first_error.empty()) {
		if (error != nullptr) {
			*error = std::move(first_error);
		}
		return false;
	}
	return true;
}

bool TabutaskHost::HasCondition(std::string_view work) const {
	for (const Condition &condition : conditions_) {
		if (condition.work == work) {
			return true;
		}
	}
	return false;
}

void TabutaskHost::Clear() {
	lua_State *L = engine_.LuaState();
	if (L != nullptr) {
		for (const Notification &notification : notifications_) {
			luaL_unref(L, LUA_REGISTRYINDEX, notification.ref);
		}
		for (const Condition &condition : conditions_) {
			luaL_unref(L, LUA_REGISTRYINDEX, condition.ref);
		}
	}
	notifications_.clear();
	conditions_.clear();
	dropped_condition_calls_ = 0;
}

bool TabutaskHost::CallHandler(
	int ref,
	const TabutaskState &task,
	const char *resolution,
	bool want_result,
	bool *result,
	std::string *error
) {
	lua_State *L = engine_.LuaState();
	if (L == nullptr) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}
	if (ref < 0) {
		if (error != nullptr) {
			*error = "tabutask handler is invalid";
		}
		return false;
	}
	lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
	if (!lua_isfunction(L, -1)) {
		lua_pop(L, 1);
		if (error != nullptr) {
			*error = "tabutask handler is not a function";
		}
		return false;
	}
	PushContext(L, task, resolution);
	std::string call_error;
	if (!engine_.CallWithBudget(1, want_result ? 1 : 0, &call_error)) {
		if (error != nullptr) {
			*error = call_error.empty() ? "tabutask handler failed" : call_error;
		}
		return false;
	}
	if (!want_result) {
		return true;
	}
	bool value = false;
	if (lua_isboolean(L, -1)) {
		value = lua_toboolean(L, -1) != 0;
	} else if (!lua_isnil(L, -1)) {
		lua_pop(L, 1);
		if (error != nullptr) {
			*error = "tabutask condition must return a boolean or nil";
		}
		return false;
	}
	lua_pop(L, 1);
	if (result != nullptr) {
		*result = value;
	}
	return true;
}

void TabutaskHost::PushContext(
	lua_State *L,
	const TabutaskState &task,
	const char *resolution
) const {
	lua_createtable(L, 0, 14);
	lua_pushinteger(L, static_cast<lua_Integer>(task.id));
	lua_setfield(L, -2, "id");
	lua_pushlstring(L, task.work.data(), task.work.size());
	lua_setfield(L, -2, "work");
	lua_pushlstring(L, task.work_name.data(), task.work_name.size());
	lua_setfield(L, -2, "work_name");
	lua_pushinteger(L, static_cast<lua_Integer>(task.work_id));
	lua_setfield(L, -2, "work_id");
	lua_pushlstring(L, task.target.data(), task.target.size());
	lua_setfield(L, -2, "target");
	lua_pushinteger(L, static_cast<lua_Integer>(task.target_id));
	lua_setfield(L, -2, "target_id");
	lua_pushinteger(L, static_cast<lua_Integer>(task.status));
	lua_setfield(L, -2, "status");
	lua_pushinteger(L, static_cast<lua_Integer>(task.cycle));
	lua_setfield(L, -2, "cycle");
	lua_pushinteger(L, static_cast<lua_Integer>(task.luck));
	lua_setfield(L, -2, "luck");
	lua_pushinteger(L, static_cast<lua_Integer>(task.param));
	lua_setfield(L, -2, "param");
	lua_pushinteger(L, static_cast<lua_Integer>(task.world));
	lua_setfield(L, -2, "world");
	if (resolution != nullptr) {
		lua_pushstring(L, resolution);
	} else {
		lua_pushnil(L);
	}
	lua_setfield(L, -2, "resolution");
	lua_pushinteger(
		L,
		resolution == nullptr ? 0 : (std::string_view(resolution) == "good" ? 1 : -1)
	);
	lua_setfield(L, -2, "resolution_value");

	lua_createtable(
		L,
		static_cast<int>(task.real_counts.size()),
		0
	);
	for (std::size_t index = 0; index < task.real_counts.size(); ++index) {
		lua_pushinteger(L, static_cast<lua_Integer>(task.real_counts[index]));
		lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
	}
	lua_setfield(L, -2, "real");

	lua_createtable(
		L,
		static_cast<int>(task.required_counts.size()),
		0
	);
	for (std::size_t index = 0; index < task.required_counts.size(); ++index) {
		lua_pushinteger(L, static_cast<lua_Integer>(task.required_counts[index]));
		lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
	}
	lua_setfield(L, -2, "required");
}

} // namespace vangers::script
