#ifndef VANGERS_SCRIPT_MOD_SCHEMA_COMPILE_H
#define VANGERS_SCRIPT_MOD_SCHEMA_COMPILE_H

#include "game_mode.h"
#include "mod_schema.h"
#include "type_registry.h"

#include <cstdint>
#include <string>

namespace vangers::script {

struct CompiledModBehavior;

// Compiles one normalized mod schema into the runtime registries:
// - each object type becomes a TypeCategory::Object TypeRecord whose properties
//   schema is the declared property table;
// - each multiplayer mode becomes a Lua GameModeDefinition with slots,
//   access rules and settings. When `behavior` is provided, the defaults
//   recorded by `mode:set_setting_default` become the initial setting values.
// The input is validated first. Both registries must be open (not sealed).
bool CompileModSchema(
	CompiledModSchema schema,
	TypeRegistry *types,
	GameModeRegistry *modes,
	std::uint64_t *mod_schema_hash = nullptr,
	std::string *error = nullptr,
	const CompiledModBehavior *behavior = nullptr
);

// FNV-1a 64 over the normalized compiled schema, per 08-multiplayer.md, 8.6.
// The result is never zero; zero is reserved for "no schema".
std::uint64_t ComputeModSchemaHash(const CompiledModSchema &schema);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_MOD_SCHEMA_COMPILE_H
