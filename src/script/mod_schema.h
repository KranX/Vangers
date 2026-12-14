#ifndef VANGERS_SCRIPT_MOD_SCHEMA_H
#define VANGERS_SCRIPT_MOD_SCHEMA_H

#include "type_registry.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::script {

// Limits from appendix B.2. The Lua builder and ValidateModSchema use the same
// constants so a rejected schema reports the same code before and after
// normalization.
inline constexpr std::size_t kMaxSchemaIdentifierBytes = 32;
inline constexpr std::size_t kMaxObjectNameBytes = 96;
inline constexpr std::size_t kMaxModObjectTypes = 64;
inline constexpr std::size_t kMaxModProperties = 32;
inline constexpr std::size_t kMaxModModes = 16;
inline constexpr std::size_t kMaxModeSlots = 32;
inline constexpr std::size_t kMaxModeAccessRules = 32;
inline constexpr std::size_t kMaxModeSettings = 32;
inline constexpr int kMaxSchemaTextBytes = 256;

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
	// Object type or multiplayer mode the error refers to, when known. The
	// sandbox uses it to attach the declaration's path:line.
	std::string subject;
	std::string path;
	int line = 0;
};

struct ModSchemaValidationPolicy {
	// `--ext-types=off` rejects a non-empty schema. Content-only mods with no
	// object types or modes still load.
	bool ext_types_enabled = true;
};

bool IsValidSchemaIdentifier(std::string_view name);
bool IsValidObjectName(std::string_view name, std::string_view mod_name);
bool IsReservedPropertyName(std::string_view name);
bool IsReservedSettingName(std::string_view name);

// Short stable tag used by mod_schema_hash and diagnostics: i / b / t.
char SchemaFieldTypeTag(EntityStateFieldType type);

// Sorts objects, properties, modes, slots, access entries, settings and
// requires. The result is deterministic and suitable for hashing.
void NormalizeModSchema(CompiledModSchema *schema);

// Validates names, ranges, slots, access and settings in the order documented
// in 03-mod-schema.md, 3.8. The input does not have to be normalized.
bool ValidateModSchema(
	const CompiledModSchema &schema,
	ModSchemaDiagnostic *diagnostic = nullptr,
	const ModSchemaValidationPolicy &policy = {}
);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_MOD_SCHEMA_H
