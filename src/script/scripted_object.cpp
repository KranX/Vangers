#include "scripted_object.h"

#include "type_registry.h"

#include <algorithm>
#include <charconv>
#include <sstream>

namespace vangers::script {
namespace {

constexpr std::int64_t kMaxCoordinate = 1000000;
constexpr std::uint32_t kMaxId = 0xffffffffu;

bool ValidCoordinate(std::int64_t value) {
	return value >= -kMaxCoordinate && value <= kMaxCoordinate;
}

bool ValidName(std::string_view name) {
	return !name.empty() && name.size() <= 96 &&
		name.find('\0') == std::string_view::npos &&
		name.find('\t') == std::string_view::npos &&
		name.find('\r') == std::string_view::npos &&
		name.find('\n') == std::string_view::npos;
}

} // namespace

ScriptedObjectStore::ScriptedObjectStore(
	BehaviorHost &behaviors,
	std::size_t max_objects,
	TypeCategory category
)
	: behaviors_(behaviors), category_(category), max_objects_(max_objects) {}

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
	if (type.find('\t') != std::string_view::npos ||
		type.find('\r') != std::string_view::npos ||
		type.find('\n') != std::string_view::npos) {
		if (error != nullptr) {
			*error = "scripted object type contains unsupported characters";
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
		if (registry_->Find(category_, type) == nullptr) {
			if (error != nullptr) {
				*error = "unknown scripted type: " + std::string(type);
			}
			return 0;
		}
	}
	const TypeRecord *record = registry_ != nullptr
		? registry_->Find(category_, type)
		: nullptr;
	const std::string canonical_type = record != nullptr ? record->name : std::string(type);
	if (!behaviors_.Has(canonical_type)) {
		if (error != nullptr) {
			*error = "unknown scripted object type: " + canonical_type;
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
	object.type = canonical_type;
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

std::string ScriptedObjectStore::Save() const {
	std::string result = "VSO1\n";
	for (const ScriptedObject &object : objects_) {
		result += std::to_string(object.id);
		result += '\t';
		result += object.type;
		result += '\t';
		result += object.name;
		result += '\t';
		result += std::to_string(object.x);
		result += '\t';
		result += std::to_string(object.y);
		result += '\t';
		result += std::to_string(object.z);
		result += '\n';
	}
	return result;
}

bool ScriptedObjectStore::Load(std::string_view blob, std::string *error) {
	std::istringstream input{std::string(blob)};
	std::string line;
	if (!std::getline(input, line) || line != "VSO1") {
		if (error != nullptr) {
			*error = "invalid scripted object snapshot header";
		}
		return false;
	}
	std::vector<ScriptedObject> next;
	std::uint32_t max_id = 0;
	while (std::getline(input, line)) {
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		if (line.empty()) {
			continue;
		}
		std::vector<std::string> fields;
		std::size_t start = 0;
		while (true) {
			const std::size_t tab = line.find('\t', start);
			fields.push_back(line.substr(start, tab == std::string::npos ? std::string::npos : tab - start));
			if (tab == std::string::npos) {
				break;
			}
			start = tab + 1;
		}
		if (fields.size() != 6) {
			if (error != nullptr) {
				*error = "invalid scripted object snapshot row";
			}
			return false;
		}
		std::uint32_t id = 0;
		std::int64_t x = 0;
		std::int64_t y = 0;
		std::int64_t z = 0;
		const auto parse_id = std::from_chars(fields[0].data(), fields[0].data() + fields[0].size(), id);
		const auto parse_x = std::from_chars(fields[3].data(), fields[3].data() + fields[3].size(), x);
		const auto parse_y = std::from_chars(fields[4].data(), fields[4].data() + fields[4].size(), y);
		const auto parse_z = std::from_chars(fields[5].data(), fields[5].data() + fields[5].size(), z);
		bool duplicate = false;
		for (const ScriptedObject &existing : next) {
			if (existing.id == id) {
				duplicate = true;
				break;
			}
		}
		if (parse_id.ec != std::errc() || parse_id.ptr != fields[0].data() + fields[0].size() ||
			parse_x.ec != std::errc() || parse_x.ptr != fields[3].data() + fields[3].size() ||
			parse_y.ec != std::errc() || parse_y.ptr != fields[4].data() + fields[4].size() ||
			parse_z.ec != std::errc() || parse_z.ptr != fields[5].data() + fields[5].size() ||
			id == 0 || duplicate || !ValidName(fields[1]) || !ValidName(fields[2]) ||
			!ValidCoordinate(x) || !ValidCoordinate(y) || !ValidCoordinate(z)) {
			if (error != nullptr) {
				*error = "invalid scripted object snapshot row";
			}
			return false;
		}
		if (next.size() >= max_objects_) {
			if (error != nullptr) {
				*error = "scripted object snapshot exceeds the object limit";
			}
			return false;
		}
		if (registry_ != nullptr &&
			(!registry_->IsSealed() ||
			 registry_->Find(TypeCategory::Object, fields[1]) == nullptr)) {
			if (error != nullptr) {
				*error = "unknown scripted object type: " + fields[1];
			}
			return false;
		}
		if (!behaviors_.Has(fields[1])) {
			if (error != nullptr) {
				*error = "unknown scripted object type: " + fields[1];
			}
			return false;
		}
		ScriptedObject object;
		object.id = id;
		object.type = fields[1];
		object.name = fields[2];
		object.x = x;
		object.y = y;
		object.z = z;
		std::string hook_error;
		if (!behaviors_.Spawn(MakeContext(object, 0), &hook_error)) {
			if (error != nullptr) {
				*error = "scripted object snapshot spawn failed: " + hook_error;
			}
			return false;
		}
		max_id = std::max(max_id, id);
		next.push_back(std::move(object));
	}
	objects_ = std::move(next);
	next_id_ = max_id == 0 ? 1 : (max_id >= kMaxId ? 0 : max_id + 1);
	return true;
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
