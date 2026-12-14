#ifndef VANGERS_SCRIPT_MOD_BEHAVIOR_H
#define VANGERS_SCRIPT_MOD_BEHAVIOR_H

#include "mod_schema.h"

#include <filesystem>
#include <string>
#include <vector>

namespace vangers::script {

// Default view registered by `ObjectType:set_*` in `mod:start`.
struct BehaviorObjectType {
	std::string name;
	std::string model;
	int height = 0;
	double scale = 1.0;
	std::string label;
	bool has_create = false;
	bool has_tick = false;
	bool has_damage = false;
	bool has_destroy = false;
};

// Validation-phase behavior produced by `mod:start`. Callbacks are recorded by
// presence only: the sandbox state is closed after validation, and the live
// runtime rebuilds the actual references in its own VM.
struct CompiledModBehavior {
	std::vector<BehaviorObjectType> object_types;
};

// Runs `main.lua` in a separate behavior sandbox, calls `mod:start(ctx)` with a
// safe validation context and records object type registration. Host
// namespaces return inert stubs; mutations return `nil, "not_available"`.
bool RunModBehaviorSandbox(
	const std::filesystem::path &main_lua,
	const CompiledModSchema &schema,
	CompiledModBehavior *behavior,
	std::string *error = nullptr
);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_MOD_BEHAVIOR_H
