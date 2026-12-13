#ifndef VANGERS_SCRIPT_MOD_SCHEMA_H
#define VANGERS_SCRIPT_MOD_SCHEMA_H

#include "type_registry.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::script {

enum class ObjectVisibility : std::uint8_t {
	SameWorld = 1,
	Owner = 2,
	Team = 3,
	Everyone = 4,
};

const char *ObjectVisibilityName(ObjectVisibility visibility);
bool ParseObjectVisibility(std::string_view text, ObjectVisibility *visibility);

enum class ModAccess : std::uint8_t {
	Owner = 1,
	Host = 2,
	Everyone = 3,
};

const char *ModAccessName(ModAccess access);
bool ParseModAccess(std::string_view text, ModAccess *access);

struct PropertySchema {
	std::string name;
	EntityStateFieldType type = EntityStateFieldType::Int;
	std::int64_t min_value = 0;
	std::int64_t max_value = 0;
	int max_text_bytes = 256;
	bool required = false;
	bool opaque = false;
};

// Declares one object type. Runtime instances are separate Object records.
struct ObjectTypeSchema {
	std::string name;
	std::uint16_t version = 1;
	ObjectVisibility visible_to = ObjectVisibility::SameWorld;
	std::optional<std::uint8_t> team;
	std::vector<PropertySchema> properties;
};

struct AccessRule {
	ModAccess create = ModAccess::Owner;
	ModAccess update = ModAccess::Owner;
	ModAccess remove = ModAccess::Owner;
};

struct ObjectTypeSlot {
	std::string slot;
	std::string object_type_name;
};

struct AccessEntry {
	std::string slot;
	AccessRule access;
};

struct SettingSchema {
	std::string name;
	EntityStateFieldType type = EntityStateFieldType::Int;
	std::int64_t min_value = 0;
	std::int64_t max_value = 0;
	int max_text_bytes = 256;
};

struct MultiplayerModeSchema {
	std::string name;
	std::uint16_t version = 1;
	ModAccess default_access = ModAccess::Owner;
	std::vector<ObjectTypeSlot> slots;
	std::vector<AccessEntry> access;
	std::vector<SettingSchema> settings;
};

// Fully normalized schema of one mod. The Lua `mod_schema` object builds this
// structure during `mod:init`; later phases compile it into TypeRegistry and
// GameModeRegistry entries and hash it.
struct CompiledModSchema {
	int schema = 2;
	std::string name;
	std::string version;
	int api = 2;
	std::vector<std::string> requires;
	std::vector<std::string> dependencies;
	std::vector<ObjectTypeSchema> object_types;
	std::vector<MultiplayerModeSchema> modes;
};

struct ModSchemaDiagnostic {
	std::string code;
	std::string message;
	std::string path;
	int line = 0;
};

bool IsValidSchemaIdentifier(std::string_view name);
bool IsValidObjectName(std::string_view name, std::string_view mod_name);
bool IsReservedPropertyName(std::string_view name);
bool IsReservedSettingName(std::string_view name);

// Sorts objects, properties, modes, slots, access entries, settings and
// requires. The result is deterministic and suitable for hashing.
void NormalizeModSchema(CompiledModSchema *schema);

// Validates names, ranges, slots, access and settings. The input does not have
// to be normalized.
bool ValidateModSchema(
	const CompiledModSchema &schema,
	ModSchemaDiagnostic *diagnostic = nullptr
);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_MOD_SCHEMA_H
