#include "scripting_config.h"

#include <cctype>
#include <cstdlib>

namespace vangers::core {
namespace {

std::string_view Trim(std::string_view text) {
	while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0) {
		text.remove_prefix(1);
	}
	while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0) {
		text.remove_suffix(1);
	}
	return text;
}

bool ValidDomain(std::string_view domain) {
	if (domain.empty()) {
		return false;
	}
	for (char character : domain) {
		const unsigned char value = static_cast<unsigned char>(character);
		if (std::isalnum(value) == 0 && character != '_' && character != '-') {
			return false;
		}
	}
	return true;
}

const char *EnvironmentValue(const char *name) {
	const char *value = std::getenv(name);
	if (value == nullptr || value[0] == '\0') {
		return nullptr;
	}
	return value;
}

bool ParseToggle(std::string_view text, bool *value) {
	if (value == nullptr) {
		return false;
	}
	if (text == "on") {
		*value = true;
		return true;
	}
	if (text == "off") {
		*value = false;
		return true;
	}
	return false;
}

} // namespace

bool ParseScriptingMode(std::string_view text, ScriptingMode *mode) {
	if (mode == nullptr) {
		return false;
	}
	if (text == "off") {
		*mode = ScriptingMode::Off;
		return true;
	}
	if (text == "shadow") {
		*mode = ScriptingMode::Shadow;
		return true;
	}
	if (text == "on") {
		*mode = ScriptingMode::On;
		return true;
	}
	return false;
}

const char *ScriptingModeName(ScriptingMode mode) {
	switch (mode) {
	case ScriptingMode::Off:
		return "off";
	case ScriptingMode::Shadow:
		return "shadow";
	case ScriptingMode::On:
		return "on";
	}
	return "off";
}

bool DomainEnabled(const std::vector<std::string> &domains, std::string_view domain) {
	if (domains.empty()) {
		return true;
	}
	for (const std::string &candidate : domains) {
		if (candidate == domain) {
			return true;
		}
	}
	return false;
}

bool ParseScriptingDomains(
	std::string_view text,
	std::vector<std::string> *domains,
	std::string *error
) {
	if (domains == nullptr) {
		if (error != nullptr) {
			*error = "script domain output is null";
		}
		return false;
	}
	domains->clear();

	std::size_t start = 0;
	while (start <= text.size()) {
		const std::size_t comma = text.find(',', start);
		const std::string_view raw = comma == std::string_view::npos
										 ? text.substr(start)
										 : text.substr(start, comma - start);
		const std::string_view domain = Trim(raw);
		if (domain.empty()) {
			if (error != nullptr) {
				*error = "empty scripting domain";
			}
			domains->clear();
			return false;
		}
		if (!ValidDomain(domain)) {
			if (error != nullptr) {
				*error = "invalid scripting domain: " + std::string(domain);
			}
			domains->clear();
			return false;
		}
		bool duplicate = false;
		for (const std::string &existing : *domains) {
			if (existing == domain) {
				duplicate = true;
				break;
			}
		}
		if (!duplicate) {
			domains->push_back(std::string(domain));
		}
		if (comma == std::string_view::npos) {
			break;
		}
		start = comma + 1;
	}
	return true;
}

bool ApplyScriptingArgument(
	std::string_view argument,
	ScriptingConfig *config,
	std::string *error
) {
	if (config == nullptr) {
		if (error != nullptr) {
			*error = "scripting config output is null";
		}
		return false;
	}

	constexpr std::string_view kModePrefix = "--scripting=";
	constexpr std::string_view kDomainPrefix = "--script-domain=";
	constexpr std::string_view kLegacyScreensPrefix = "--legacy-screens=";
	constexpr std::string_view kUiRendererPrefix = "--ui-renderer=";
	constexpr std::string_view kExtTypesPrefix = "--ext-types=";
	if (argument.substr(0, kExtTypesPrefix.size()) == kExtTypesPrefix) {
		const std::string_view value = argument.substr(kExtTypesPrefix.size());
		if (!ParseToggle(value, &config->ext_types)) {
			if (error != nullptr) {
				*error = "unknown ext-types value: " + std::string(value);
			}
			return false;
		}
		return true;
	}
	if (argument.substr(0, kUiRendererPrefix.size()) == kUiRendererPrefix) {
		const std::string_view value = argument.substr(kUiRendererPrefix.size());
		if (!ParseToggle(value, &config->ui_renderer)) {
			if (error != nullptr) {
				*error = "unknown ui renderer value: " + std::string(value);
			}
			return false;
		}
		return true;
	}
	if (argument.substr(0, kLegacyScreensPrefix.size()) == kLegacyScreensPrefix) {
		const std::string_view value = argument.substr(kLegacyScreensPrefix.size());
		if (!ParseToggle(value, &config->legacy_screens)) {
			if (error != nullptr) {
				*error = "unknown legacy screens value: " + std::string(value);
			}
			return false;
		}
		return true;
	}
	if (argument.substr(0, kModePrefix.size()) == kModePrefix) {
		const std::string_view value = argument.substr(kModePrefix.size());
		ScriptingMode mode = ScriptingMode::Off;
		if (!ParseScriptingMode(value, &mode)) {
			if (error != nullptr) {
				*error = "unknown scripting mode: " + std::string(value);
			}
			return false;
		}
		config->mode = mode;
		return true;
	}
	if (argument.substr(0, kDomainPrefix.size()) == kDomainPrefix) {
		const std::string_view value = argument.substr(kDomainPrefix.size());
		return ParseScriptingDomains(value, &config->domains, error);
	}
	return true;
}

bool LoadScriptingConfig(int argc, char **argv, ScriptingConfig *config, std::string *error) {
	if (config == nullptr) {
		if (error != nullptr) {
			*error = "scripting config output is null";
		}
		return false;
	}
	*config = ScriptingConfig{};
	if (error != nullptr) {
		error->clear();
	}

	bool mode_set = false;
	if (const char *value = EnvironmentValue("VANGERS_SCRIPTING_MODE")) {
		ScriptingMode mode = ScriptingMode::Off;
		if (!ParseScriptingMode(value, &mode)) {
			if (error != nullptr) {
				*error = "unknown VANGERS_SCRIPTING_MODE: " + std::string(value);
			}
			return false;
		}
		config->mode = mode;
		mode_set = true;
	}
	if (const char *value = EnvironmentValue("VANGERS_SCRIPTING_DOMAINS")) {
		if (!ParseScriptingDomains(value, &config->domains, error)) {
			return false;
		}
	}
	if (const char *value = EnvironmentValue("VANGERS_LEGACY_SCREENS")) {
		if (!ParseToggle(value, &config->legacy_screens)) {
			if (error != nullptr) {
				*error = "unknown VANGERS_LEGACY_SCREENS: " + std::string(value);
			}
			return false;
		}
	}
	if (const char *value = EnvironmentValue("VANGERS_UI_RENDERER")) {
		if (!ParseToggle(value, &config->ui_renderer)) {
			if (error != nullptr) {
				*error = "unknown VANGERS_UI_RENDERER: " + std::string(value);
			}
			return false;
		}
	}
	if (const char *value = EnvironmentValue("VANGERS_EXT_TYPES")) {
		if (!ParseToggle(value, &config->ext_types)) {
			if (error != nullptr) {
				*error = "unknown VANGERS_EXT_TYPES: " + std::string(value);
			}
			return false;
		}
	}
	if (!mode_set && EnvironmentValue("VANGERS_LIVE_SCRIPTING") != nullptr) {
		config->mode = ScriptingMode::On;
	}

	for (int i = 1; i < argc; ++i) {
		if (argv == nullptr || argv[i] == nullptr) {
			continue;
		}
		if (!ApplyScriptingArgument(argv[i], config, error)) {
			return false;
		}
	}
	return true;
}

} // namespace vangers::core
