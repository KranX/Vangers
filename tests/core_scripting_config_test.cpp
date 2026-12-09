#include "core/scripting_config.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

void SetEnvironment(const char *name, const char *value) {
#ifdef _WIN32
	_putenv_s(name, value == nullptr ? "" : value);
#else
	if (value == nullptr) {
		unsetenv(name);
	} else {
		setenv(name, value, 1);
	}
#endif
}

} // namespace

int main() {
	namespace core = vangers::core;

	core::ScriptingMode mode = core::ScriptingMode::Off;
	Check(
		core::ParseScriptingMode("off", &mode) && mode == core::ScriptingMode::Off,
		"parse off"
	);
	Check(
		core::ParseScriptingMode("shadow", &mode) && mode == core::ScriptingMode::Shadow,
		"parse shadow"
	);
	Check(
		core::ParseScriptingMode("on", &mode) && mode == core::ScriptingMode::On,
		"parse on"
	);
	Check(!core::ParseScriptingMode("loud", &mode), "reject unknown mode");
	Check(!core::ParseScriptingMode("", &mode), "reject empty mode");
	Check(
		std::string(core::ScriptingModeName(core::ScriptingMode::Shadow)) == "shadow",
		"mode name"
	);

	std::vector<std::string> domains;
	std::string error;
	Check(
		core::ParseScriptingDomains(" items, trade ,items", &domains, &error),
		"parse domains",
		error
	);
	Check(
		domains.size() == 2 && domains[0] == "items" && domains[1] == "trade",
		"domains trimmed and deduplicated"
	);
	Check(!core::ParseScriptingDomains("items,,trade", &domains, &error), "reject empty domain");
	Check(!error.empty(), "empty domain error");
	Check(!core::ParseScriptingDomains("items,$bad", &domains, &error), "reject bad domain");
	Check(!error.empty(), "bad domain error");

	Check(core::DomainEnabled({}, "trade"), "empty domain list enables all");
	Check(core::DomainEnabled({"items", "trade"}, "trade"), "listed domain enabled");
	Check(!core::DomainEnabled({"items"}, "trade"), "missing domain disabled");

	core::ScriptingConfig config;
	Check(
		core::ApplyScriptingArgument("--scripting=shadow", &config, &error),
		"apply scripting arg",
		error
	);
	Check(config.mode == core::ScriptingMode::Shadow, "scripting arg sets mode");
	Check(
		core::ApplyScriptingArgument("--script-domain=items, movement", &config, &error),
		"apply domain arg",
		error
	);
	Check(
		config.domains.size() == 2 && config.domains[0] == "items" &&
			config.domains[1] == "movement",
		"domain arg sets domains"
	);
	Check(
		core::ApplyScriptingArgument("--unrelated=1", &config, &error),
		"ignore unrelated arg"
	);
	Check(!core::ApplyScriptingArgument("--scripting=loud", &config, &error), "reject bad arg");
	Check(!error.empty(), "bad arg error");

	SetEnvironment("VANGERS_SCRIPTING_MODE", nullptr);
	SetEnvironment("VANGERS_SCRIPTING_DOMAINS", nullptr);
	SetEnvironment("VANGERS_LIVE_SCRIPTING", nullptr);

	Check(
		core::LoadScriptingConfig(0, nullptr, &config, &error),
		"load defaults",
		error
	);
	Check(config.mode == core::ScriptingMode::On, "scripting default on");
	Check(config.ext_types == true, "ext types default on");
	char *script_off[] = {const_cast<char *>("vangers"), const_cast<char *>("--scripting=off")};
	Check(
		core::LoadScriptingConfig(2, script_off, &config, &error),
		"parse scripting off",
		error
	);
	Check(config.mode == core::ScriptingMode::Off, "scripting off opt-out");

	SetEnvironment("VANGERS_SCRIPTING_MODE", "shadow");
	SetEnvironment("VANGERS_SCRIPTING_DOMAINS", "trade, items");
	Check(
		core::LoadScriptingConfig(0, nullptr, &config, &error),
		"load environment config",
		error
	);
	Check(config.mode == core::ScriptingMode::Shadow, "environment mode");
	Check(
		config.domains.size() == 2 && config.domains[0] == "trade" &&
			config.domains[1] == "items",
		"environment domains"
	);

	char arg0[] = "vangers";
	char arg1[] = "--scripting=on";
	char arg2[] = "--script-domain=resources";
	char *argv[] = {arg0, arg1, arg2};
	Check(
		core::LoadScriptingConfig(3, argv, &config, &error),
		"load cli config",
		error
	);
	Check(config.mode == core::ScriptingMode::On, "cli overrides environment mode");
	Check(
		config.domains.size() == 1 && config.domains[0] == "resources",
		"cli overrides environment domains"
	);

	SetEnvironment("VANGERS_SCRIPTING_MODE", "off");
	SetEnvironment("VANGERS_LIVE_SCRIPTING", "1");
	Check(
		core::LoadScriptingConfig(0, nullptr, &config, &error),
		"load legacy switch with explicit mode",
		error
	);
	Check(config.mode == core::ScriptingMode::Off, "explicit environment mode wins");

	SetEnvironment("VANGERS_SCRIPTING_MODE", nullptr);
	SetEnvironment("VANGERS_SCRIPTING_DOMAINS", nullptr);
	SetEnvironment("VANGERS_LIVE_SCRIPTING", "1");
	Check(
		core::LoadScriptingConfig(0, nullptr, &config, &error),
		"load legacy switch",
		error
	);
	Check(config.mode == core::ScriptingMode::On, "legacy switch enables scripting");

	SetEnvironment("VANGERS_SCRIPTING_MODE", "loud");
	Check(!core::LoadScriptingConfig(0, nullptr, &config, &error), "reject bad environment mode");
	Check(!error.empty(), "bad environment mode error");

	SetEnvironment("VANGERS_SCRIPTING_MODE", "on");
	SetEnvironment("VANGERS_SCRIPTING_DOMAINS", "items,,trade");
	Check(
		!core::LoadScriptingConfig(0, nullptr, &config, &error),
		"reject bad environment domains"
	);
	Check(!error.empty(), "bad environment domains error");

	SetEnvironment("VANGERS_SCRIPTING_MODE", nullptr);
	SetEnvironment("VANGERS_SCRIPTING_DOMAINS", nullptr);

	Check(config.legacy_screens == true, "legacy screens default on");
	char *legacy_off[] = {const_cast<char *>("vangers"), const_cast<char *>("--legacy-screens=off")};
	Check(
		core::LoadScriptingConfig(2, legacy_off, &config, &error),
		"parse legacy screens off",
		error
	);
	Check(config.legacy_screens == false, "legacy screens off");
	char *legacy_on[] = {const_cast<char *>("vangers"), const_cast<char *>("--legacy-screens=on")};
	Check(
		core::LoadScriptingConfig(2, legacy_on, &config, &error),
		"parse legacy screens on",
		error
	);
	Check(config.legacy_screens == true, "legacy screens on");
	char *legacy_bad[] = {const_cast<char *>("vangers"), const_cast<char *>("--legacy-screens=maybe")};
	Check(
		!core::LoadScriptingConfig(2, legacy_bad, &config, &error),
		"reject bad legacy screens value"
	);
	Check(!error.empty(), "bad legacy screens error");

	Check(config.ui_renderer == true, "layout UI renderer default on");
	char *ui_off[] = {const_cast<char *>("vangers"), const_cast<char *>("--ui-renderer=off")};
	Check(
		core::LoadScriptingConfig(2, ui_off, &config, &error),
		"parse ui renderer off",
		error
	);
	Check(config.ui_renderer == false, "layout UI renderer off");
	char *ui_on[] = {const_cast<char *>("vangers"), const_cast<char *>("--ui-renderer=on")};
	Check(
		core::LoadScriptingConfig(2, ui_on, &config, &error),
		"parse ui renderer on",
		error
	);
	Check(config.ui_renderer == true, "layout UI renderer on");
	char *ui_bad[] = {const_cast<char *>("vangers"), const_cast<char *>("--ui-renderer=maybe")};
	Check(
		!core::LoadScriptingConfig(2, ui_bad, &config, &error),
		"reject bad ui renderer value"
	);
	Check(!error.empty(), "bad ui renderer error");
	SetEnvironment("VANGERS_UI_RENDERER", "off");
	Check(
		core::LoadScriptingConfig(0, nullptr, &config, &error),
		"ui renderer environment",
		error
	);
	Check(config.ui_renderer == false, "ui renderer environment off");
	SetEnvironment("VANGERS_UI_RENDERER", "bad");
	Check(
		!core::LoadScriptingConfig(0, nullptr, &config, &error),
		"reject bad ui renderer environment"
	);
	SetEnvironment("VANGERS_UI_RENDERER", nullptr);

	SetEnvironment("VANGERS_LEGACY_SCREENS", "off");
	Check(
		core::LoadScriptingConfig(0, nullptr, &config, &error),
		"legacy screens environment",
		error
	);
	Check(config.legacy_screens == false, "legacy screens environment off");
	SetEnvironment("VANGERS_LEGACY_SCREENS", "bad");
	Check(
		!core::LoadScriptingConfig(0, nullptr, &config, &error),
		"reject bad legacy screens environment"
	);
	SetEnvironment("VANGERS_LEGACY_SCREENS", nullptr);

	Check(config.ext_types == true, "ext types default on");
	char *ext_on[] = {const_cast<char *>("vangers"), const_cast<char *>("--ext-types=on")};
	Check(
		core::LoadScriptingConfig(2, ext_on, &config, &error),
		"parse ext types on",
		error
	);
	Check(config.ext_types == true, "ext types on");
	char *ext_off[] = {const_cast<char *>("vangers"), const_cast<char *>("--ext-types=off")};
	Check(
		core::LoadScriptingConfig(2, ext_off, &config, &error),
		"parse ext types off",
		error
	);
	Check(config.ext_types == false, "ext types off");
	char *ext_bad[] = {const_cast<char *>("vangers"), const_cast<char *>("--ext-types=maybe")};
	Check(
		!core::LoadScriptingConfig(2, ext_bad, &config, &error),
		"reject bad ext types value"
	);
	Check(!error.empty(), "bad ext types error");
	SetEnvironment("VANGERS_EXT_TYPES", "on");
	Check(
		core::LoadScriptingConfig(0, nullptr, &config, &error),
		"ext types environment",
		error
	);
	Check(config.ext_types == true, "ext types environment on");
	SetEnvironment("VANGERS_EXT_TYPES", "bad");
	Check(
		!core::LoadScriptingConfig(0, nullptr, &config, &error),
		"reject bad ext types environment"
	);
	SetEnvironment("VANGERS_EXT_TYPES", nullptr);

	SetEnvironment("VANGERS_LIVE_SCRIPTING", nullptr);
	return failures == 0 ? 0 : 1;
}
