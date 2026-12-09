#include "scripted_runtime.h"

#include "game_data.h"
#include "script_engine.h"
#include "script_host.h"

namespace vangers::script {

ScriptedObjectRuntime::ScriptedObjectRuntime(
	ScriptEngine &engine,
	ScriptHost &host,
	GameData &data,
	TypeCategory category
)
	: engine_(engine)
	, host_(host)
	, data_(data)
	, behaviors_(engine, host)
	, objects_(behaviors_, 256, category) {}

bool ScriptedObjectRuntime::Initialize(std::string *error) {
	if (initialized_) {
		return true;
	}
	if (!data_.Types().IsSealed()) {
		if (error != nullptr) {
			*error = "scripted object runtime requires a sealed type registry";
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
	objects_.SetRegistry(&data_.Types());
	initialized_ = true;
	return true;
}

std::uint32_t ScriptedObjectRuntime::Spawn(
	std::string_view type,
	std::string_view name,
	std::int64_t x,
	std::int64_t y,
	std::int64_t z,
	std::string *error
) {
	if (!initialized_) {
		if (error != nullptr) {
			*error = "scripted object runtime is not initialized";
		}
		return 0;
	}
	return objects_.Spawn(type, name, x, y, z, error);
}

bool ScriptedObjectRuntime::Despawn(std::uint32_t id, std::string *error) {
	if (!initialized_) {
		if (error != nullptr) {
			*error = "scripted object runtime is not initialized";
		}
		return false;
	}
	return objects_.Despawn(id, error);
}

bool ScriptedObjectRuntime::Tick(std::uint64_t tick, std::string *error) {
	if (!initialized_) {
		if (error != nullptr) {
			*error = "scripted object runtime is not initialized";
		}
		return false;
	}
	return objects_.Tick(tick, error);
}

bool ScriptedObjectRuntime::Touch(
	std::uint32_t id,
	const ScriptedObject &other,
	std::string *error
) {
	if (!initialized_) {
		if (error != nullptr) {
			*error = "scripted object runtime is not initialized";
		}
		return false;
	}
	return objects_.Touch(id, other, error);
}

std::string ScriptedObjectRuntime::Save() const {
	return objects_.Save();
}

bool ScriptedObjectRuntime::Load(
	std::string_view blob,
	std::string *error,
	bool recover,
	ScriptedLoadReport *report
) {
	if (!initialized_) {
		if (error != nullptr) {
			*error = "scripted object runtime is not initialized";
		}
		return false;
	}
	return objects_.Load(blob, error, recover, report);
}

} // namespace vangers::script
