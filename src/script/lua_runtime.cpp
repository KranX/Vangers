#include "lua_runtime.h"

#include "game_data.h"
#include "script_engine.h"
#include "script_host.h"

namespace vangers::script {

LuaObjectRuntime::LuaObjectRuntime(
	ScriptEngine &engine,
	ScriptHost &host,
	GameData &data,
	TypeCategory category
)
	: engine_(engine), host_(host), data_(data), category_(category),
	  behaviors_(engine, host), objects_(behaviors_, 256, category) {}

bool LuaObjectRuntime::Initialize(std::string *error) {
	if (initialized_) {
		return true;
	}
	if (!data_.Types().IsSealed()) {
		if (error != nullptr) {
			*error = "lua object runtime requires a sealed type registry";
		}
		return false;
	}
	std::string behavior_error;
	behaviors_.RegisterFromRegistry(data_.Types(), &behavior_error);
	if (!behavior_error.empty()) {
		if (error != nullptr) {
			*error = behavior_error;
		}
		return false;
	}
	if (category_ == TypeCategory::Object) {
		for (const ModPackage &package : host_.Packages()) {
			if (package.status != ModPackageStatus::Loaded ||
				!package.mod_schema.has_value() || !package.behavior.has_value() ||
				!package.behavior->has_start) {
				continue;
			}
			std::string mod_error;
			if (!behaviors_.RegisterModBehavior(
					package.info.name,
					*package.mod_schema,
					*package.behavior,
					&mod_error
				)) {
				behavior_warnings_.push_back(
					"mod " + package.info.name + ": " + mod_error
				);
			}
		}
	}
	objects_.SetRegistry(&data_.Types());
	initialized_ = true;
	return true;
}

bool LuaObjectRuntime::Stop(std::string *error) {
	if (!initialized_) {
		return true;
	}
	const bool stopped = behaviors_.StopMods(error);
	initialized_ = false;
	return stopped;
}

std::uint32_t LuaObjectRuntime::Spawn(
	std::string_view type,
	std::string_view name,
	std::int64_t x,
	std::int64_t y,
	std::int64_t z,
	std::string *error
) {
	if (!initialized_) {
		if (error != nullptr) {
			*error = "lua object runtime is not initialized";
		}
		return 0;
	}
	return objects_.Spawn(type, name, x, y, z, error);
}

bool LuaObjectRuntime::Despawn(std::uint32_t id, std::string *error) {
	if (!initialized_) {
		if (error != nullptr) {
			*error = "lua object runtime is not initialized";
		}
		return false;
	}
	return objects_.Despawn(id, error);
}

bool LuaObjectRuntime::Tick(std::uint64_t tick, std::string *error) {
	if (!initialized_) {
		if (error != nullptr) {
			*error = "lua object runtime is not initialized";
		}
		return false;
	}
	return objects_.Tick(tick, error);
}

bool LuaObjectRuntime::Touch(
	std::uint32_t id,
	const LuaObject &other,
	std::string *error
) {
	if (!initialized_) {
		if (error != nullptr) {
			*error = "lua object runtime is not initialized";
		}
		return false;
	}
	return objects_.Touch(id, other, error);
}

bool LuaObjectRuntime::Damage(
	std::uint32_t id,
	int amount,
	std::uint32_t source_actor_id,
	std::string *error
) {
	if (!initialized_) {
		if (error != nullptr) {
			*error = "lua object runtime is not initialized";
		}
		return false;
	}
	return objects_.Damage(id, amount, source_actor_id, error);
}

std::string LuaObjectRuntime::Save() const {
	return objects_.Save();
}

bool LuaObjectRuntime::Load(
	std::string_view blob,
	std::string *error,
	bool recover,
	LuaLoadReport *report
) {
	if (!initialized_) {
		if (error != nullptr) {
			*error = "lua object runtime is not initialized";
		}
		return false;
	}
	return objects_.Load(blob, error, recover, report);
}

} // namespace vangers::script
