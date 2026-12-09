#include "scripted_object.h"

#include "type_registry.h"

#include <algorithm>

namespace vangers::script {
namespace {

constexpr std::int64_t kMaxCoordinate = 1000000;
constexpr std::uint32_t kMaxId = 0xffffffffu;

bool ValidCoordinate(std::int64_t value) {
	return value >= -kMaxCoordinate && value <= kMaxCoordinate;
}

bool ValidName(std::string_view name) {
	return !name.empty() && name.size() <= 96 &&
		name.find('\0') == std::string_view::npos;
}

} // namespace

ScriptedObjectStore::ScriptedObjectStore(BehaviorHost &behaviors, std::size_t max_objects)
	: behaviors_(behaviors), max_objects_(max_objects) {}

std::uint32_t ScriptedObjectStore::Spawn(
	std::string_view type,
	std::string_view name,
	std::int64_t x,
	std::int64_t y,
	std::int64_t z,
	std::string *error
) {
	if (type.empty() || type.size() > 96) {
		if (error != nullptr) {
			*error = "scripted object type must be 1..96 bytes";
		}
		return 0;
	}
	if (!ValidName(name)) {
		if (error != nullptr) {
			*error = "scripted object name must be 1..96 bytes";
		}
		return 0;
	}
	if (!ValidCoordinate(x) || !ValidCoordinate(y) || !ValidCoordinate(z)) {
		if (error != nullptr) {
			*error = "scripted object coordinates are out of range";
		}
		return 0;
	}
	if (objects_.size() >= max_objects_) {
		if (error != nullptr) {
			*error = "scripted object limit reached";
		}
		return 0;
	}
	if (registry_ != nullptr) {
		if (!registry_->IsSealed()) {
			if (error != nullptr) {
				*error = "type registry must be sealed before spawning";
			}
			return 0;
		}
		if (registry_->Find(TypeCategory::Object, type) == nullptr) {
			if (error != nullptr) {
				*error = "unknown scripted object type: " + std::string(type);
			}
			return 0;
		}
	}
	if (!behaviors_.Has(type)) {
		if (error != nullptr) {
			*error = "unknown scripted object type: " + std::string(type);
		}
		return 0;
	}
	if (next_id_ == 0 || next_id_ == kMaxId) {
		if (error != nullptr) {
			*error = "scripted object id space exhausted";
		}
		return 0;
	}

	ScriptedObject object;
	object.id = next_id_;
	object.type = std::string(type);
	object.name = std::string(name);
	object.x = x;
	object.y = y;
	object.z = z;

	std::string hook_error;
	if (!behaviors_.Spawn(MakeContext(object, 0), &hook_error)) {
		if (error != nullptr) {
			*error = "scripted object spawn failed: " + hook_error;
		}
		return 0;
	}
	++next_id_;
	objects_.push_back(std::move(object));
	return objects_.back().id;
}

bool ScriptedObjectStore::Despawn(std::uint32_t id, std::string *error) {
	const auto found = std::find_if(
		objects_.begin(),
		objects_.end(),
		[&](const ScriptedObject &object) { return object.id == id; }
	);
	if (found == objects_.end()) {
		if (error != nullptr) {
			*error = "unknown scripted object id";
		}
		return false;
	}
	std::string hook_error;
	const bool hook_ok = behaviors_.Destroy(MakeContext(*found, 0), &hook_error);
	objects_.erase(found);
	if (!hook_ok) {
		if (error != nullptr) {
			*error = "scripted object destroy failed: " + hook_error;
		}
		return false;
	}
	return true;
}

bool ScriptedObjectStore::Tick(std::uint64_t tick, std::string *error) {
	bool ok = true;
	for (const ScriptedObject &object : objects_) {
		std::string hook_error;
		if (!behaviors_.Tick(MakeContext(object, tick), &hook_error)) {
			if (ok && error != nullptr) {
				*error = "scripted object tick failed: " + hook_error;
			}
			ok = false;
		}
	}
	return ok;
}

bool ScriptedObjectStore::Touch(
	std::uint32_t id,
	const ScriptedObject &other,
	std::string *error
) {
	const ScriptedObject *object = Find(id);
	if (object == nullptr) {
		if (error != nullptr) {
			*error = "unknown scripted object id";
		}
		return false;
	}
	std::string hook_error;
	if (!behaviors_.Touch(MakeContext(*object, 0), MakeContext(other, 0), &hook_error)) {
		if (error != nullptr) {
			*error = "scripted object touch failed: " + hook_error;
		}
		return false;
	}
	return true;
}

const ScriptedObject *ScriptedObjectStore::Get(std::uint32_t id) const {
	return Find(id);
}

std::vector<ScriptedObject> ScriptedObjectStore::Objects() const {
	return objects_;
}

ScriptedObject *ScriptedObjectStore::Find(std::uint32_t id) {
	const auto found = std::find_if(
		objects_.begin(),
		objects_.end(),
		[&](const ScriptedObject &object) { return object.id == id; }
	);
	return found == objects_.end() ? nullptr : &*found;
}

const ScriptedObject *ScriptedObjectStore::Find(std::uint32_t id) const {
	const auto found = std::find_if(
		objects_.begin(),
		objects_.end(),
		[&](const ScriptedObject &object) { return object.id == id; }
	);
	return found == objects_.end() ? nullptr : &*found;
}

BehaviorContext ScriptedObjectStore::MakeContext(
	const ScriptedObject &object,
	std::uint64_t tick
) {
	BehaviorContext context;
	context.id = object.id;
	context.type = object.type;
	context.name = object.name;
	context.x = object.x;
	context.y = object.y;
	context.z = object.z;
	context.tick = tick;
	return context;
}

} // namespace vangers::script
