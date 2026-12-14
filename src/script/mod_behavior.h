#ifndef VANGERS_SCRIPT_MOD_BEHAVIOR_H
#define VANGERS_SCRIPT_MOD_BEHAVIOR_H

#include "mod_schema.h"

#include <cstdint>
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

struct BehaviorSettingDefault {
	std::string name;
	std::int64_t int_value = 0;
	std::string text_value;
	bool is_set = false;
};

// Behavior registered by `MultiplayerMode:*` in `mod:start`.
struct BehaviorMultiplayerMode {
	std::string name;
	std::string title;
	std::vector<BehaviorSettingDefault> setting_defaults;
	bool has_start = false;
	bool has_tick = false;
	bool has_finish = false;
	bool has_host_start = false;
	// Empty, "checkpoint_race" or "timed_race".
	std::string driver;
	// Driver helpers recorded by `use_*` setters.
	int pass_radius = 48;
	int spawn_radius = 400;
	int spawn_ring_slots = 8;
	double checkpoint_scale = 1.0;
	std::string checkpoint_model;
	std::string start_message;
	bool has_progress_field = false;
	std::string progress_field;
	bool has_timer_field = false;
	std::string timer_field;
	bool has_checkpoint_callback = false;
	bool has_finish_callback = false;
};

// Validation-phase behavior produced by `mod:start`. Callbacks are recorded by
// presence only: the sandbox state is closed after validation, and the live
// runtime rebuilds the actual references in its own VM.
struct CompiledModBehavior {
	std::vector<BehaviorObjectType> object_types;
	std::vector<BehaviorMultiplayerMode> modes;
	bool has_start = false;
	// `mod:on_stop` is optional but must be a function when present.
	bool has_stop = false;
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
