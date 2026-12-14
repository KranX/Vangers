#ifndef VANGERS_SCRIPT_MOD_SCHEMA_LUA_H
#define VANGERS_SCRIPT_MOD_SCHEMA_LUA_H

#include "mod_schema.h"

#include <filesystem>
#include <string>
#include <vector>

namespace vangers::script {

// Runs `main.lua` in a separate schema sandbox, calls `mod:init(mod_schema)`
// and returns the normalized, validated schema. The sandbox has no `vangers`,
// I/O, `require`, `debug`, `coroutine` or `math.random`.
bool RunModSchemaSandbox(
	const std::filesystem::path &main_lua,
	const std::string &mod_name,
	const std::string &mod_version,
	int api,
	const std::vector<std::string> &requires,
	CompiledModSchema *schema,
	std::string *error = nullptr,
	bool ext_types_enabled = true
);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_MOD_SCHEMA_LUA_H
