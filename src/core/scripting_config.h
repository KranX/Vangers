#ifndef VANGERS_CORE_SCRIPTING_CONFIG_H
#define VANGERS_CORE_SCRIPTING_CONFIG_H

#include <string>
#include <string_view>
#include <vector>

namespace vangers::core {

enum class ScriptingMode {
	Off,
	Shadow,
	On,
};

struct ScriptingConfig {
	// Live scripting is on by default. `--scripting=off` (or
	// `VANGERS_SCRIPTING_MODE=off`) restores the legacy no-script runtime.
	ScriptingMode mode = ScriptingMode::On;
	// Empty means every domain is enabled. Domains gate live command
	// categories and the gameplay modules declared in live/modules.toml.
	std::vector<std::string> domains;
	// Transition policy: legacy screens/save UI remain available until the Lua
	// screen flow is fully wired. `--legacy-screens=off` disables that fallback.
	bool legacy_screens = true;
	// Use the C++ layout renderer (Lua/TOML screens) for the main menu when
	// scripting is on. It falls back to the legacy menu if the model cannot
	// load. `--ui-renderer=off` forces the legacy menu.
	bool ui_renderer = true;
	// Publish the sealed extensible-type registry as `vangers.content.types` and load
	// startup content packs. On by default; `--ext-types=off` keeps the legacy
	// save byte shape and skips pack loading.
	bool ext_types = true;
};

bool ParseScriptingMode(std::string_view text, ScriptingMode *mode);
const char *ScriptingModeName(ScriptingMode mode);

// Empty domain list enables everything; otherwise `domain` must be listed.
bool DomainEnabled(const std::vector<std::string> &domains, std::string_view domain);

// Comma-separated names, surrounding whitespace is trimmed, duplicates are
// dropped. Empty or malformed segments are errors.
bool ParseScriptingDomains(
	std::string_view text,
	std::vector<std::string> *domains,
	std::string *error = nullptr
);

// Applies `--scripting=<off|shadow|on>`, `--script-domain=<a,b>`,
// `--ui-renderer=<on|off>`, `--legacy-screens=<on|off>` and
// `--ext-types=<on|off>`. Other arguments are ignored. Returns false on a
// malformed value.
bool ApplyScriptingArgument(
	std::string_view argument,
	ScriptingConfig *config,
	std::string *error = nullptr
);

// Environment names: VANGERS_SCRIPTING_MODE, VANGERS_SCRIPTING_DOMAINS,
// VANGERS_UI_RENDERER, VANGERS_LEGACY_SCREENS, VANGERS_EXT_TYPES.
// VANGERS_LIVE_SCRIPTING (any non-empty value) is the legacy switch and turns
// scripting on unless VANGERS_SCRIPTING_MODE already set a mode. Command-line
// arguments override the environment.
bool LoadScriptingConfig(
	int argc,
	char **argv,
	ScriptingConfig *config,
	std::string *error = nullptr
);

} // namespace vangers::core

#endif // VANGERS_CORE_SCRIPTING_CONFIG_H
