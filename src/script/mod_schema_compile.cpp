#include "mod_schema_compile.h"

#include "mod_behavior.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

namespace vangers::script {
namespace {

constexpr std::uint64_t kFnvOffset = 14695981039346656037ull;
constexpr std::uint64_t kFnvPrime = 1099511628211ull;

void HashU8(std::uint64_t *hash, std::uint8_t value) {
	*hash ^= value;
	*hash *= kFnvPrime;
}

void HashU16(std::uint64_t *hash, std::uint16_t value) {
	HashU8(hash, static_cast<std::uint8_t>(value & 0xffu));
	HashU8(hash, static_cast<std::uint8_t>((value >> 8) & 0xffu));
}

void HashU64(std::uint64_t *hash, std::uint64_t value) {
	for (int shift = 0; shift < 64; shift += 8) {
		HashU8(hash, static_cast<std::uint8_t>((value >> shift) & 0xffu));
	}
}

void HashString(std::uint64_t *hash, const std::string &value) {
	HashU16(hash, static_cast<std::uint16_t>(value.size()));
	for (const char character : value) {
		HashU8(hash, static_cast<std::uint8_t>(character));
	}
}

void HashBool(std::uint64_t *hash, bool value) {
	HashU8(hash, value ? 1 : 0);
}

std::uint64_t HashSigned(std::int64_t value) {
	return static_cast<std::uint64_t>(value);
}

GameModeSettingType ToModeSettingType(ObjectPropertyType type) {
	switch (type) {
	case ObjectPropertyType::Int:
		return GameModeSettingType::Int;
	case ObjectPropertyType::Bool:
		return GameModeSettingType::Bool;
	case ObjectPropertyType::Text:
		return GameModeSettingType::Text;
	}
	return GameModeSettingType::Int;
}

GameModeAccess ToGameModeAccess(ModAccess access) {
	switch (access) {
	case ModAccess::Owner:
		return GameModeAccess::Owner;
	case ModAccess::Host:
		return GameModeAccess::Host;
	case ModAccess::Everyone:
		return GameModeAccess::Everyone;
	}
	return GameModeAccess::Owner;
}

bool Fail(const std::string &message, std::string *error) {
	if (error != nullptr) {
		*error = message;
	}
	return false;
}

} // namespace

std::uint64_t ComputeModSchemaHash(const CompiledModSchema &schema) {
	CompiledModSchema normalized = schema;
	NormalizeModSchema(&normalized);

	std::uint64_t hash = kFnvOffset;
	HashU16(&hash, static_cast<std::uint16_t>(normalized.schema));
	HashU16(&hash, static_cast<std::uint16_t>(normalized.api));

	HashU16(&hash, static_cast<std::uint16_t>(normalized.object_types.size()));
	for (const ObjectTypeSchema &object : normalized.object_types) {
		HashString(&hash, object.name);
		HashU16(&hash, object.version);
		HashU8(&hash, static_cast<std::uint8_t>(object.visible_to));
		HashBool(&hash, object.team.has_value());
		if (object.team.has_value()) {
			HashU8(&hash, object.team.value());
		}
		HashU16(&hash, static_cast<std::uint16_t>(object.properties.size()));
		for (const PropertySchema &property : object.properties) {
			HashString(&hash, property.name);
			HashU8(&hash, static_cast<std::uint8_t>(SchemaFieldTypeTag(property.type)));
			HashU64(&hash, HashSigned(property.min_value));
			HashU64(&hash, HashSigned(property.max_value));
			HashU16(&hash, static_cast<std::uint16_t>(property.max_text_bytes));
			HashBool(&hash, property.required);
			HashBool(&hash, property.opaque);
		}
	}

	HashU16(&hash, static_cast<std::uint16_t>(normalized.modes.size()));
	for (const MultiplayerModeSchema &mode : normalized.modes) {
		HashString(&hash, mode.name);
		HashU16(&hash, mode.version);
		HashU8(&hash, static_cast<std::uint8_t>(mode.default_access));
		HashU16(&hash, static_cast<std::uint16_t>(mode.slots.size()));
		for (const ObjectTypeSlot &slot : mode.slots) {
			HashString(&hash, slot.slot);
			HashString(&hash, slot.object_type_name);
		}
		HashU16(&hash, static_cast<std::uint16_t>(mode.access.size()));
		for (const AccessEntry &entry : mode.access) {
			HashString(&hash, entry.slot);
			HashU8(&hash, static_cast<std::uint8_t>(entry.access.create));
			HashU8(&hash, static_cast<std::uint8_t>(entry.access.update));
			HashU8(&hash, static_cast<std::uint8_t>(entry.access.remove));
		}
		HashU16(&hash, static_cast<std::uint16_t>(mode.settings.size()));
		for (const SettingSchema &setting : mode.settings) {
			HashString(&hash, setting.name);
			HashU8(&hash, static_cast<std::uint8_t>(SchemaFieldTypeTag(setting.type)));
			HashU64(&hash, HashSigned(setting.min_value));
			HashU64(&hash, HashSigned(setting.max_value));
			HashU16(&hash, static_cast<std::uint16_t>(setting.max_text_bytes));
		}
	}
	return hash == 0 ? 1 : hash;
}

bool CompileModSchema(
	CompiledModSchema schema,
	TypeRegistry *types,
	GameModeRegistry *modes,
	std::uint64_t *mod_schema_hash,
	std::string *error,
	const CompiledModBehavior *behavior
) {
	if (types == nullptr || modes == nullptr) {
		return Fail("mod_schema_compile: registry output is null", error);
	}
	NormalizeModSchema(&schema);
	ModSchemaDiagnostic diagnostic;
	if (!ValidateModSchema(schema, &diagnostic)) {
		return Fail(
			"mod_schema_compile: " + diagnostic.code + ": " + diagnostic.message,
			error
		);
	}

	for (const ObjectTypeSchema &object : schema.object_types) {
		TypeRecord record;
		record.category = TypeCategory::Object;
		// Schema names use "mod:tail" where tail may contain "/" segments. The
		// runtime canonical form reserves the first slash for the category.
		const std::string prefix = schema.name + ":";
		record.name = schema.name + ":object/" + object.name.substr(prefix.size());
		record.source_mod = schema.name;
		record.version = object.version;
		record.visible_to = static_cast<std::uint8_t>(object.visible_to);
		record.team = object.team.has_value() ? static_cast<int>(*object.team) : -1;
		record.properties_schema.reserve(object.properties.size());
		for (const PropertySchema &property : object.properties) {
			ObjectPropertySchema field;
			field.name = property.name;
			field.type = property.type;
			field.min_value = property.min_value;
			field.max_value = property.max_value;
			field.max_text_bytes = property.max_text_bytes;
			field.required = property.required;
			field.opaque = property.opaque;
			record.properties_schema.push_back(std::move(field));
		}
		if (behavior != nullptr) {
			for (const BehaviorObjectType &behavior_type : behavior->object_types) {
				if (behavior_type.name != object.name) {
					continue;
				}
				record.model = behavior_type.model;
				record.height = behavior_type.height;
				break;
			}
		}
		std::string register_error;
		if (!types->Register(std::move(record), &register_error)) {
			return Fail(
				"mod_schema_compile: object type '" + object.name + "': " +
					register_error,
				error
			);
		}
	}

	for (const MultiplayerModeSchema &mode : schema.modes) {
		GameModeDefinition definition;
		definition.name = mode.name;
		definition.version = mode.version;
		definition.kind = "lua";
		definition.win_condition = "lua";
		definition.default_access = ToGameModeAccess(mode.default_access);
		if (behavior != nullptr) {
			for (const BehaviorMultiplayerMode &behavior_mode : behavior->modes) {
				if (behavior_mode.name == mode.name && !behavior_mode.title.empty()) {
					definition.title = behavior_mode.title;
					break;
				}
			}
		}
		for (const ObjectTypeSlot &slot : mode.slots) {
			GameModeObjectSlot object_slot;
			object_slot.slot = slot.slot;
			object_slot.object_type = slot.object_type_name;
			definition.object_slots.push_back(std::move(object_slot));
			if (slot.slot == "checkpoint" && definition.checkpoint_object_type.empty()) {
				definition.checkpoint_object_type = slot.object_type_name;
			}
		}
		for (const AccessEntry &entry : mode.access) {
			GameModeAccessRule rule;
			rule.slot = entry.slot;
			rule.create = ToGameModeAccess(entry.access.create);
			rule.update = ToGameModeAccess(entry.access.update);
			rule.remove = ToGameModeAccess(entry.access.remove);
			definition.access_rules.push_back(std::move(rule));
		}
		for (const SettingSchema &setting : mode.settings) {
			GameModeSetting field;
			field.name = setting.name;
			field.type = ToModeSettingType(setting.type);
			field.min_value = setting.min_value;
			field.max_value = setting.max_value;
			field.max_text_bytes = setting.max_text_bytes;
			if (behavior != nullptr) {
				for (const BehaviorMultiplayerMode &behavior_mode : behavior->modes) {
					if (behavior_mode.name != mode.name) {
						continue;
					}
					for (const BehaviorSettingDefault &value :
						 behavior_mode.setting_defaults) {
						if (value.name != setting.name || !value.is_set) {
							continue;
						}
						field.int_value = value.int_value;
						field.text_value = value.text_value;
					}
				}
			}
			definition.settings.push_back(std::move(field));
		}
		std::string add_error;
		if (!modes->Add(std::move(definition), &add_error)) {
			return Fail(
				"mod_schema_compile: multiplayer mode '" + mode.name + "': " +
					add_error,
				error
			);
		}
	}

	if (mod_schema_hash != nullptr) {
		*mod_schema_hash = ComputeModSchemaHash(schema);
	}
	return true;
}

} // namespace vangers::script
