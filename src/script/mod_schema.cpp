#include "mod_schema.h"

#include "mod_manifest.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <unordered_set>
#include <utility>

namespace vangers::script {
namespace {

constexpr std::size_t kMaxSchemaIdentifierBytes = 32;
constexpr std::size_t kMaxObjectNameBytes = 96;
constexpr std::size_t kMaxObjects = 64;
constexpr std::size_t kMaxProperties = 32;
constexpr std::size_t kMaxModes = 16;
constexpr std::size_t kMaxSlots = 32;
constexpr std::size_t kMaxAccess = 32;
constexpr std::size_t kMaxSettings = 32;
constexpr int kMaxTextBytes = 256;

bool Fail(
	const char *code,
	const std::string &message,
	ModSchemaDiagnostic *diagnostic
) {
	if (diagnostic != nullptr) {
		diagnostic->code = code;
		diagnostic->message = message;
	}
	return false;
}

bool IsValueType(EntityStateFieldType type) {
	return type == EntityStateFieldType::Int || type == EntityStateFieldType::Bool ||
		   type == EntityStateFieldType::Text;
}

bool IsVisibility(ObjectVisibility visibility) {
	return visibility == ObjectVisibility::SameWorld || visibility == ObjectVisibility::Owner ||
		   visibility == ObjectVisibility::Team || visibility == ObjectVisibility::Everyone;
}

bool IsAccess(ModAccess access) {
	return access == ModAccess::Owner || access == ModAccess::Host ||
		   access == ModAccess::Everyone;
}

std::vector<std::string> SplitObjectName(std::string_view name) {
	std::vector<std::string> segments;
	std::size_t start = 0;
	while (start <= name.size()) {
		const std::size_t end = name.find('/', start);
		const std::size_t length = end == std::string_view::npos ? name.size() - start : end - start;
		segments.emplace_back(name.substr(start, length));
		if (end == std::string_view::npos) {
			break;
		}
		start = end + 1;
	}
	return segments;
}

} // namespace

const char *ObjectVisibilityName(ObjectVisibility visibility) {
	switch (visibility) {
	case ObjectVisibility::SameWorld:
		return "same_world";
	case ObjectVisibility::Owner:
		return "owner";
	case ObjectVisibility::Team:
		return "team";
	case ObjectVisibility::Everyone:
		return "everyone";
	}
	return "same_world";
}

bool ParseObjectVisibility(std::string_view text, ObjectVisibility *visibility) {
	if (visibility == nullptr) {
		return false;
	}
	if (text == "same_world") {
		*visibility = ObjectVisibility::SameWorld;
		return true;
	}
	if (text == "owner") {
		*visibility = ObjectVisibility::Owner;
		return true;
	}
	if (text == "team") {
		*visibility = ObjectVisibility::Team;
		return true;
	}
	if (text == "everyone") {
		*visibility = ObjectVisibility::Everyone;
		return true;
	}
	return false;
}

const char *ModAccessName(ModAccess access) {
	switch (access) {
	case ModAccess::Owner:
		return "owner";
	case ModAccess::Host:
		return "host";
	case ModAccess::Everyone:
		return "everyone";
	}
	return "owner";
}

bool ParseModAccess(std::string_view text, ModAccess *access) {
	if (access == nullptr) {
		return false;
	}
	if (text == "owner") {
		*access = ModAccess::Owner;
		return true;
	}
	if (text == "host") {
		*access = ModAccess::Host;
		return true;
	}
	if (text == "everyone") {
		*access = ModAccess::Everyone;
		return true;
	}
	return false;
}

bool IsValidSchemaIdentifier(std::string_view name) {
	if (name.empty() || name.size() > kMaxSchemaIdentifierBytes) {
		return false;
	}
	if (name.front() < 'a' || name.front() > 'z') {
		return false;
	}
	for (const char character : name) {
		if ((character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') ||
			character == '_') {
			continue;
		}
		return false;
	}
	return true;
}

bool IsValidObjectName(std::string_view name, std::string_view mod_name) {
	if (name.empty() || name.size() > kMaxObjectNameBytes || mod_name.empty()) {
		return false;
	}
	const std::string prefix = std::string(mod_name) + ":";
	if (name.substr(0, prefix.size()) != prefix) {
		return false;
	}
	const std::string_view tail = name.substr(prefix.size());
	if (tail.empty()) {
		return false;
	}
	for (const std::string &segment : SplitObjectName(tail)) {
		if (!IsValidSchemaIdentifier(segment)) {
			return false;
		}
	}
	return true;
}

bool IsReservedPropertyName(std::string_view name) {
	static const std::unordered_set<std::string> reserved = {
		"id",		  "object_id",	  "object_type", "type_version", "station_id",
		"world_id",	  "x",			  "y",			 "radius",		 "revision",
		"visible_to", "team",		  "properties",	 "view",		 "multiplayer_mode",
		"mode",
	};
	return reserved.find(std::string(name)) != reserved.end();
}

bool IsReservedSettingName(std::string_view name) {
	static const std::unordered_set<std::string> reserved = {
		"multiplayer_mode", "multiplayer_mode_name", "mode",			 "world",
		"world_id",			"station",				 "station_id",	 "host",
		"tick",				"time_ms",				 "map_size",	 "mod_schema_hash",
		"behavior_hash",
	};
	return reserved.find(std::string(name)) != reserved.end();
}

void NormalizeModSchema(CompiledModSchema *schema) {
	if (schema == nullptr) {
		return;
	}
	std::sort(schema->requires.begin(), schema->requires.end());
	std::sort(schema->dependencies.begin(), schema->dependencies.end());
	std::sort(
		schema->object_types.begin(),
		schema->object_types.end(),
		[](const ObjectTypeSchema &left, const ObjectTypeSchema &right) {
			return left.name < right.name;
		}
	);
	for (ObjectTypeSchema &object : schema->object_types) {
		std::sort(
			object.properties.begin(),
			object.properties.end(),
			[](const PropertySchema &left, const PropertySchema &right) {
				return left.name < right.name;
			}
		);
	}
	std::sort(
		schema->modes.begin(),
		schema->modes.end(),
		[](const MultiplayerModeSchema &left, const MultiplayerModeSchema &right) {
			return left.name < right.name;
		}
	);
	for (MultiplayerModeSchema &mode : schema->modes) {
		std::sort(
			mode.slots.begin(),
			mode.slots.end(),
			[](const ObjectTypeSlot &left, const ObjectTypeSlot &right) {
				return left.slot < right.slot;
			}
		);
		std::sort(
			mode.access.begin(),
			mode.access.end(),
			[](const AccessEntry &left, const AccessEntry &right) {
				return left.slot < right.slot;
			}
		);
		std::sort(
			mode.settings.begin(),
			mode.settings.end(),
			[](const SettingSchema &left, const SettingSchema &right) {
				return left.name < right.name;
			}
		);
	}
}

bool ValidateModSchema(
	const CompiledModSchema &schema,
	ModSchemaDiagnostic *diagnostic
) {
	if (diagnostic != nullptr) {
		*diagnostic = ModSchemaDiagnostic{};
	}
	if (schema.schema != 2) {
		return Fail("mod_schema_bad_schema", "schema must be 2", diagnostic);
	}
	if (schema.api != 2) {
		return Fail("mod_schema_bad_api", "api must be 2", diagnostic);
	}
	if (!IsValidModName(schema.name)) {
		return Fail("mod_schema_bad_mod_name", "invalid mod name '" + schema.name + "'", diagnostic);
	}
	if (!IsValidModVersion(schema.version)) {
		return Fail(
			"mod_schema_bad_mod_version",
			"invalid mod version '" + schema.version + "'",
			diagnostic
		);
	}
	if (schema.object_types.size() > kMaxObjects) {
		return Fail("mod_schema_limit_exceeded", "too many objects", diagnostic);
	}
	if (schema.modes.size() > kMaxModes) {
		return Fail("mod_schema_limit_exceeded", "too many multiplayer modes", diagnostic);
	}

	std::unordered_set<std::string> object_type_names;
	for (const ObjectTypeSchema &object : schema.object_types) {
		if (!object_type_names.insert(object.name).second) {
			return Fail(
				"mod_schema_duplicate_object_type",
				"duplicate object '" + object.name + "'",
				diagnostic
			);
		}
		if (!IsValidObjectName(object.name, schema.name)) {
			return Fail(
				"mod_schema_bad_object_type_name",
				"invalid object name '" + object.name + "'",
				diagnostic
			);
		}
		if (object.version == 0) {
			return Fail(
				"mod_schema_bad_version",
				"object '" + object.name + "' has version 0",
				diagnostic
			);
		}
		if (!IsVisibility(object.visible_to)) {
			return Fail(
				"mod_schema_bad_visible_to",
				"object '" + object.name + "' has invalid visible_to",
				diagnostic
			);
		}
		if (object.team.has_value() && object.visible_to != ObjectVisibility::Team) {
			return Fail(
				"mod_schema_bad_team",
				"object '" + object.name + "' has team without visible_to = team",
				diagnostic
			);
		}
		if (object.team.has_value() && object.team.value() > 31) {
			return Fail(
				"mod_schema_bad_team",
				"object '" + object.name + "' has team outside 0..31",
				diagnostic
			);
		}
		if (object.properties.size() > kMaxProperties) {
			return Fail(
				"mod_schema_limit_exceeded",
				"object '" + object.name + "' has too many properties",
				diagnostic
			);
		}
		std::unordered_set<std::string> property_names;
		for (const PropertySchema &property : object.properties) {
			if (!property_names.insert(property.name).second) {
				return Fail(
					"mod_schema_duplicate_property",
					"object '" + object.name + "' has duplicate property '" + property.name + "'",
					diagnostic
				);
			}
			if (!IsValidSchemaIdentifier(property.name)) {
				return Fail(
					"mod_schema_bad_property",
					"object '" + object.name + "' has invalid property name '" + property.name + "'",
					diagnostic
				);
			}
			if (IsReservedPropertyName(property.name)) {
				return Fail(
					"mod_schema_reserved_property",
					"object '" + object.name + "' uses reserved property '" + property.name + "'",
					diagnostic
				);
			}
			if (!IsValueType(property.type)) {
				return Fail(
					"mod_schema_bad_property",
					"object '" + object.name + "' property '" + property.name +
						"' has invalid type",
					diagnostic
				);
			}
			if (property.type == EntityStateFieldType::Int &&
				property.min_value > property.max_value) {
				return Fail(
					"mod_schema_bad_range",
					"object '" + object.name + "' property '" + property.name +
						"' has min > max",
					diagnostic
				);
			}
			if (property.type == EntityStateFieldType::Text &&
				(property.max_text_bytes < 1 || property.max_text_bytes > kMaxTextBytes)) {
				return Fail(
					"mod_schema_bad_range",
					"object '" + object.name + "' property '" + property.name +
						"' has max_text outside 1..256",
					diagnostic
				);
			}
		}
	}

	std::unordered_set<std::string> mode_names;
	for (const MultiplayerModeSchema &mode : schema.modes) {
		if (!mode_names.insert(mode.name).second) {
			return Fail(
				"mod_schema_duplicate_multiplayer_mode",
				"duplicate multiplayer mode '" + mode.name + "'",
				diagnostic
			);
		}
		if (!IsValidObjectName(mode.name, schema.name)) {
			return Fail(
				"mod_schema_bad_multiplayer_mode_name",
				"invalid multiplayer mode name '" + mode.name + "'",
				diagnostic
			);
		}
		if (mode.version == 0) {
			return Fail(
				"mod_schema_bad_version",
				"multiplayer mode '" + mode.name + "' has version 0",
				diagnostic
			);
		}
		if (!IsAccess(mode.default_access)) {
			return Fail(
				"mod_schema_bad_access",
				"multiplayer mode '" + mode.name + "' has invalid default_access",
				diagnostic
			);
		}
		if (mode.slots.size() > kMaxSlots) {
			return Fail(
				"mod_schema_limit_exceeded",
				"multiplayer mode '" + mode.name + "' has too many slots",
				diagnostic
			);
		}
		if (mode.access.size() > kMaxAccess) {
			return Fail(
				"mod_schema_limit_exceeded",
				"multiplayer mode '" + mode.name + "' has too many access rules",
				diagnostic
			);
		}
		if (mode.settings.size() > kMaxSettings) {
			return Fail(
				"mod_schema_limit_exceeded",
				"multiplayer mode '" + mode.name + "' has too many settings",
				diagnostic
			);
		}

		std::unordered_set<std::string> slots;
		for (const ObjectTypeSlot &slot : mode.slots) {
			if (!slots.insert(slot.slot).second) {
				return Fail(
					"mod_schema_duplicate_object_type_slot",
					"multiplayer mode '" + mode.name + "' has duplicate slot '" + slot.slot + "'",
					diagnostic
				);
			}
			if (!IsValidSchemaIdentifier(slot.slot)) {
				return Fail(
					"mod_schema_bad_object_type_slot",
					"multiplayer mode '" + mode.name + "' has invalid slot '" + slot.slot + "'",
					diagnostic
				);
			}
			if (object_type_names.find(slot.object_type_name) == object_type_names.end()) {
				return Fail(
					"mod_schema_unknown_object_type",
					"multiplayer mode '" + mode.name + "' slot '" + slot.slot +
						"' references unknown object '" + slot.object_type_name + "'",
					diagnostic
				);
			}
		}

		std::unordered_set<std::string> access_slots;
		for (const AccessEntry &entry : mode.access) {
			if (!access_slots.insert(entry.slot).second) {
				return Fail(
					"mod_schema_duplicate_access",
					"multiplayer mode '" + mode.name + "' has duplicate access for slot '" +
						entry.slot + "'",
					diagnostic
				);
			}
			if (slots.find(entry.slot) == slots.end()) {
				return Fail(
					"mod_schema_unknown_slot",
					"multiplayer mode '" + mode.name + "' access references unknown slot '" +
						entry.slot + "'",
					diagnostic
				);
			}
			if (!IsAccess(entry.access.create) || !IsAccess(entry.access.update) ||
				!IsAccess(entry.access.remove)) {
				return Fail(
					"mod_schema_bad_access",
					"multiplayer mode '" + mode.name + "' has invalid access for slot '" +
						entry.slot + "'",
					diagnostic
				);
			}
		}

		std::unordered_set<std::string> setting_names;
		for (const SettingSchema &setting : mode.settings) {
			if (!setting_names.insert(setting.name).second) {
				return Fail(
					"mod_schema_duplicate_setting",
					"multiplayer mode '" + mode.name + "' has duplicate setting '" + setting.name +
						"'",
					diagnostic
				);
			}
			if (!IsValidSchemaIdentifier(setting.name)) {
				return Fail(
					"mod_schema_bad_setting",
					"multiplayer mode '" + mode.name + "' has invalid setting '" + setting.name +
						"'",
					diagnostic
				);
			}
			if (IsReservedSettingName(setting.name)) {
				return Fail(
					"mod_schema_reserved_setting",
					"multiplayer mode '" + mode.name + "' uses reserved setting '" + setting.name +
						"'",
					diagnostic
				);
			}
			if (!IsValueType(setting.type)) {
				return Fail(
					"mod_schema_bad_setting",
					"multiplayer mode '" + mode.name + "' setting '" + setting.name +
						"' has invalid type",
					diagnostic
				);
			}
			if (setting.type == EntityStateFieldType::Int && setting.min_value > setting.max_value) {
				return Fail(
					"mod_schema_bad_range",
					"multiplayer mode '" + mode.name + "' setting '" + setting.name +
						"' has min > max",
					diagnostic
				);
			}
			if (setting.type == EntityStateFieldType::Text &&
				(setting.max_text_bytes < 1 || setting.max_text_bytes > kMaxTextBytes)) {
				return Fail(
					"mod_schema_bad_range",
					"multiplayer mode '" + mode.name + "' setting '" + setting.name +
						"' has max_text outside 1..256",
					diagnostic
				);
			}
		}
	}
	return true;
}

} // namespace vangers::script
