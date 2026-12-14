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
	return !name.empty() && name.size() <= 96 && name.find('\0') == std::string_view::npos &&
		   name.find('\t') == std::string_view::npos && name.find('\r') == std::string_view::npos &&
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
	if (type.find('\t') != std::string_view::npos || type.find('\r') != std::string_view::npos ||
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
		if (registry_->Find(category_, type) == nullptr && !behaviors_.Has(type)) {
			if (error != nullptr) {
				*error = "unknown scripted type: " + std::string(type);
			}
			return 0;
		}
	}
	const TypeRecord *record = registry_ != nullptr ? registry_->Find(category_, type) : nullptr;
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
	object.version = record != nullptr ? record->version : 0;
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
	const auto found =
		std::find_if(objects_.begin(), objects_.end(), [&](const ScriptedObject &object) {
			return object.id == id;
		});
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

bool ScriptedObjectStore::Touch(std::uint32_t id, const ScriptedObject &other, std::string *error) {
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

bool ScriptedObjectStore::Damage(
	std::uint32_t id,
	int amount,
	std::uint32_t source_actor_id,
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
	if (!behaviors_.Damage(MakeContext(*object, 0), amount, source_actor_id, &hook_error)) {
		if (error != nullptr) {
			*error = "scripted object damage failed: " + hook_error;
		}
		return false;
	}
	return true;
}

bool ScriptedObjectStore::DeviceEvent(
	std::uint32_t id,
	std::string_view hook,
	const BehaviorContext &extra,
	std::string *error
) {
	const ScriptedObject *object = Find(id);
	if (object == nullptr) {
		if (error != nullptr) {
			*error = "unknown scripted object id";
		}
		return false;
	}
	BehaviorContext context = MakeContext(*object, 0);
	context.owner_id = extra.owner_id;
	context.slot = extra.slot;
	context.ammo = extra.ammo;
	context.cooldown = extra.cooldown;
	std::string hook_error;
	if (!behaviors_.CallHook(object->type, hook, context, &hook_error)) {
		if (error != nullptr) {
			*error = "scripted device hook failed: " + hook_error;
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
	std::string result = "VSO2\n";
	for (const ScriptedObject &object : objects_) {
		result += std::to_string(object.id);
		result += '\t';
		result += std::to_string(object.version);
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

bool ScriptedObjectStore::Load(
	std::string_view blob,
	std::string *error,
	bool recover,
	ScriptedLoadReport *report
) {
	std::istringstream input{std::string(blob)};
	std::string line;
	if (!std::getline(input, line) || (line != "VSO1" && line != "VSO2")) {
		if (error != nullptr) {
			*error = "invalid scripted object snapshot header";
		}
		return false;
	}
	const bool versioned = line == "VSO2";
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
			fields.push_back(
				line.substr(start, tab == std::string::npos ? std::string::npos : tab - start)
			);
			if (tab == std::string::npos) {
				break;
			}
			start = tab + 1;
		}
		const std::size_t expected_fields = versioned ? 7 : 6;
		if (fields.size() != expected_fields) {
			if (error != nullptr) {
				*error = "invalid scripted object snapshot row";
			}
			return false;
		}
		const std::size_t type_index = versioned ? 2 : 1;
		const std::size_t name_index = versioned ? 3 : 2;
		const std::size_t x_index = versioned ? 4 : 3;
		const std::size_t y_index = versioned ? 5 : 4;
		const std::size_t z_index = versioned ? 6 : 5;
		std::uint32_t id = 0;
		std::uint32_t saved_version = 0;
		std::int64_t x = 0;
		std::int64_t y = 0;
		std::int64_t z = 0;
		const auto parse_id =
			std::from_chars(fields[0].data(), fields[0].data() + fields[0].size(), id);
		const auto parse_version =
			versioned ? std::from_chars(
							fields[1].data(), fields[1].data() + fields[1].size(), saved_version
						)
					  : std::from_chars(fields[0].data(), fields[0].data(), saved_version);
		const auto parse_x = std::from_chars(
			fields[x_index].data(), fields[x_index].data() + fields[x_index].size(), x
		);
		const auto parse_y = std::from_chars(
			fields[y_index].data(), fields[y_index].data() + fields[y_index].size(), y
		);
		const auto parse_z = std::from_chars(
			fields[z_index].data(), fields[z_index].data() + fields[z_index].size(), z
		);
		bool duplicate = false;
		for (const ScriptedObject &existing : next) {
			if (existing.id == id) {
				duplicate = true;
				break;
			}
		}
		const bool version_parsed =
			!versioned || (parse_version.ec == std::errc() &&
							  parse_version.ptr == fields[1].data() + fields[1].size());
		if (parse_id.ec != std::errc() || parse_id.ptr != fields[0].data() + fields[0].size() ||
			!version_parsed || parse_x.ec != std::errc() ||
			parse_x.ptr != fields[x_index].data() + fields[x_index].size() ||
			parse_y.ec != std::errc() ||
			parse_y.ptr != fields[y_index].data() + fields[y_index].size() ||
			parse_z.ec != std::errc() ||
			parse_z.ptr != fields[z_index].data() + fields[z_index].size() || id == 0 ||
			duplicate || !ValidName(fields[type_index]) || !ValidName(fields[name_index]) ||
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
		const TypeRecord *record = nullptr;
		if (registry_ != nullptr) {
			if (!registry_->IsSealed()) {
				if (error != nullptr) {
					*error = "scripted object snapshot requires a sealed registry";
				}
				return false;
			}
			record = registry_->Find(category_, fields[type_index]);
			if (record == nullptr) {
				if (!recover) {
					if (error != nullptr) {
						*error = "unknown scripted object type: " + fields[type_index];
					}
					return false;
				}
				if (report != nullptr) {
					report->warnings.push_back(
						"dropped unknown scripted object type: " + fields[type_index]
					);
					++report->dropped;
				}
				continue;
			}
		}
		const std::string type_name = record != nullptr ? record->name : fields[type_index];
		if (record != nullptr && saved_version != 0 && saved_version != record->version) {
			if (!recover) {
				if (error != nullptr) {
					*error = "scripted object type version mismatch: " + type_name;
				}
				return false;
			}
			if (report != nullptr) {
				report->warnings.push_back(
					"migrated scripted object type " + type_name + " from version " +
					std::to_string(saved_version) + " to " + std::to_string(record->version)
				);
				++report->migrated;
			}
		}
		if (!behaviors_.Has(type_name)) {
			if (!recover) {
				if (error != nullptr) {
					*error = "unknown scripted object type: " + type_name;
				}
				return false;
			}
			if (report != nullptr) {
				report->warnings.push_back(
					"dropped scripted object type without a behavior: " + type_name
				);
				++report->dropped;
			}
			continue;
		}
		ScriptedObject object;
		object.id = id;
		object.version = record != nullptr ? record->version : 0;
		object.type = type_name;
		object.name = fields[name_index];
		object.x = x;
		object.y = y;
		object.z = z;
		std::string hook_error;
		if (!behaviors_.Spawn(MakeContext(object, 0), &hook_error)) {
			if (!recover) {
				if (error != nullptr) {
					*error = "scripted object snapshot spawn failed: " + hook_error;
				}
				return false;
			}
			if (report != nullptr) {
				report->warnings.push_back(
					"dropped scripted object after a spawn hook error: " + hook_error
				);
				++report->dropped;
			}
			continue;
		}
		max_id = std::max(max_id, id);
		next.push_back(std::move(object));
	}
	objects_ = std::move(next);
	next_id_ = max_id == 0 ? 1 : (max_id >= kMaxId ? 0 : max_id + 1);
	return true;
}

ScriptedObject *ScriptedObjectStore::Find(std::uint32_t id) {
	const auto found =
		std::find_if(objects_.begin(), objects_.end(), [&](const ScriptedObject &object) {
			return object.id == id;
		});
	return found == objects_.end() ? nullptr : &*found;
}

const ScriptedObject *ScriptedObjectStore::Find(std::uint32_t id) const {
	const auto found =
		std::find_if(objects_.begin(), objects_.end(), [&](const ScriptedObject &object) {
			return object.id == id;
		});
	return found == objects_.end() ? nullptr : &*found;
}

BehaviorContext ScriptedObjectStore::MakeContext(const ScriptedObject &object, std::uint64_t tick) {
	BehaviorContext context;
	context.id = object.id;
	context.version = object.version;
	context.type = object.type;
	context.name = object.name;
	context.x = object.x;
	context.y = object.y;
	context.z = object.z;
	context.tick = tick;
	return context;
}

} // namespace vangers::script
