#include "mod_manifest.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_set>
#include <utility>

namespace vangers::script {
namespace {

constexpr std::size_t kMaxModNameBytes = 32;
constexpr std::size_t kMaxModVersionBytes = 32;
constexpr std::int64_t kMaxVersionComponent = 2147483647;

bool IsLuaKeyword(std::string_view name) {
	static const std::unordered_set<std::string> keywords = {
		"and",	  "break", "do",	  "else",	"elseif", "end",	"false", "for",
		"function", "goto",  "if",	  "in",		"local",  "nil",	"not",	 "or",
		"repeat",  "return", "then",  "true",	"until",  "while",
	};
	return keywords.find(std::string(name)) != keywords.end();
}

bool ParseSemverComponent(std::string_view text, std::int64_t *value) {
	if (text.empty() || value == nullptr) {
		return false;
	}
	if (text.size() > 1 && text.front() == '0') {
		return false;
	}
	std::int64_t parsed = 0;
	for (const char character : text) {
		if (character < '0' || character > '9') {
			return false;
		}
		parsed = parsed * 10 + (character - '0');
		if (parsed > kMaxVersionComponent) {
			return false;
		}
	}
	*value = parsed;
	return true;
}

bool ParseSemverParts(std::string_view text, std::int64_t parts[3]) {
	if (text.empty() || text.size() > kMaxModVersionBytes) {
		return false;
	}
	std::size_t first_dot = text.find('.');
	if (first_dot == std::string_view::npos) {
		return false;
	}
	std::size_t second_dot = text.find('.', first_dot + 1);
	if (second_dot == std::string_view::npos ||
		text.find('.', second_dot + 1) != std::string_view::npos) {
		return false;
	}
	return ParseSemverComponent(text.substr(0, first_dot), &parts[0]) &&
		   ParseSemverComponent(text.substr(first_dot + 1, second_dot - first_dot - 1), &parts[1]) &&
		   ParseSemverComponent(text.substr(second_dot + 1), &parts[2]);
}

bool ParseSemver(std::string_view text) {
	std::int64_t parts[3] = {};
	return ParseSemverParts(text, parts);
}

int CompareSemverParts(const std::int64_t left[3], const std::int64_t right[3]) {
	for (int index = 0; index < 3; ++index) {
		if (left[index] < right[index]) {
			return -1;
		}
		if (left[index] > right[index]) {
			return 1;
		}
	}
	return 0;
}

int LineOf(const toml::value &value) {
	const auto line = value.location().first_line_number();
	return line > 0 ? static_cast<int>(line) : 0;
}

bool Fail(
	std::string_view path,
	std::string code,
	std::string message,
	int line,
	ModManifestDiagnostic *diagnostic
) {
	if (diagnostic != nullptr) {
		diagnostic->code = std::move(code);
		diagnostic->message = std::move(message);
		diagnostic->path = std::string(path);
		diagnostic->line = line;
	}
	return false;
}

const toml::value *FindValue(const toml::table &table, std::string_view key) {
	const auto entry = table.find(std::string(key));
	return entry == table.end() ? nullptr : &entry->second;
}

bool ParseDependency(
	std::string_view text,
	std::string_view path,
	int line,
	ModDependency *dependency,
	ModManifestDiagnostic *diagnostic
) {
	std::vector<std::string> tokens;
	std::string current;
	for (const char character : text) {
		if (character == ' ' || character == '\t') {
			if (!current.empty()) {
				tokens.push_back(std::move(current));
				current.clear();
			}
		} else {
			current.push_back(character);
		}
	}
	if (!current.empty()) {
		tokens.push_back(std::move(current));
	}

	if (tokens.size() != 1 && tokens.size() != 3) {
		return Fail(
			path,
			"manifest_bad_dependency",
			"dependency must be 'name' or 'name op version'",
			line,
			diagnostic
		);
	}
	if (!IsValidModName(tokens[0]) || IsLuaKeyword(tokens[0])) {
		return Fail(
			path,
			"manifest_bad_dependency",
			"invalid dependency name '" + tokens[0] + "'",
			line,
			diagnostic
		);
	}

	dependency->name = tokens[0];
	dependency->op.clear();
	dependency->version.clear();
	if (tokens.size() == 3) {
		static const std::unordered_set<std::string> operators = {
			">=",
			">",
			"=",
			"<=",
			"<",
		};
		if (operators.find(tokens[1]) == operators.end()) {
			return Fail(
				path,
				"manifest_bad_dependency",
				"unknown dependency operator '" + tokens[1] + "'",
				line,
				diagnostic
			);
		}
		if (!ParseSemver(tokens[2])) {
			return Fail(
				path,
				"manifest_bad_dependency",
				"invalid dependency version '" + tokens[2] + "'",
				line,
				diagnostic
			);
		}
		dependency->op = tokens[1];
		dependency->version = tokens[2];
	}
	return true;
}

} // namespace

bool IsValidModName(std::string_view name) {
	if (name.empty() || name.size() > kMaxModNameBytes) {
		return false;
	}
	if (name.front() < 'a' || name.front() > 'z') {
		return false;
	}
	for (const char character : name) {
		if ((character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') ||
			character == '_') {
			continue;
		}
		return false;
	}
	return true;
}

bool IsValidModVersion(std::string_view version) {
	return ParseSemver(version);
}

bool ModVersionSatisfies(
	std::string_view version,
	std::string_view op,
	std::string_view required
) {
	if (op.empty()) {
		return true;
	}
	std::int64_t actual[3] = {};
	std::int64_t wanted[3] = {};
	if (!ParseSemverParts(version, actual) || !ParseSemverParts(required, wanted)) {
		return false;
	}
	const int comparison = CompareSemverParts(actual, wanted);
	if (op == ">=") {
		return comparison >= 0;
	}
	if (op == ">") {
		return comparison > 0;
	}
	if (op == "=") {
		return comparison == 0;
	}
	if (op == "<=") {
		return comparison <= 0;
	}
	if (op == "<") {
		return comparison < 0;
	}
	return false;
}

bool IsKnownModCapability(std::string_view capability) {
	static const std::unordered_set<std::string> capabilities = {
		"content",
		"multiplayer_mode",
		"net.status",
		"net.objects",
		"net.actions",
		"world.read",
		"world.command",
		"inventory",
		"trade",
		"combat",
		"spawn",
		"travel",
		"input",
		"ui",
		"audio",
		"fx",
	};
	return capabilities.find(std::string(capability)) != capabilities.end();
}

bool IsCoreModCapability(std::string_view capability) {
	static const std::unordered_set<std::string> capabilities = {
		"log",
		"diagnostics",
		"events",
		"timer",
		"rng",
		"save",
	};
	return capabilities.find(std::string(capability)) != capabilities.end();
}

bool ParseModManifest(
	const toml::table &table,
	std::string_view path,
	ModManifest *manifest,
	ModManifestDiagnostic *diagnostic
) {
	if (manifest == nullptr) {
		return false;
	}
	*manifest = ModManifest{};
	if (diagnostic != nullptr) {
		*diagnostic = ModManifestDiagnostic{};
	}

	const toml::value *schema_value = FindValue(table, "schema");
	if (schema_value == nullptr) {
		return Fail(
			path,
			"manifest_missing_key",
			"missing required key 'schema'",
			0,
			diagnostic
		);
	}
	if (!schema_value->is_integer()) {
		return Fail(
			path,
			"manifest_bad_schema",
			"'schema' must be an integer",
			LineOf(*schema_value),
			diagnostic
		);
	}
	const std::int64_t schema = schema_value->as_integer();
	if (schema != 2) {
		return Fail(
			path,
			"manifest_bad_schema",
			"schema must be 2 for the target mod format",
			LineOf(*schema_value),
			diagnostic
		);
	}
	manifest->schema = 2;

	static const std::unordered_set<std::string> allowed_keys = {
		"schema",
		"name",
		"version",
		"api",
		"requires",
		"dependencies",
	};
	for (const auto &entry : table) {
		if (allowed_keys.find(entry.first) != allowed_keys.end()) {
			continue;
		}
		return Fail(
			path,
			"manifest_unknown_key",
			"unknown key '" + entry.first + "'",
			LineOf(entry.second),
			diagnostic
		);
	}

	const toml::value *name_value = FindValue(table, "name");
	if (name_value == nullptr) {
		return Fail(path, "manifest_missing_key", "missing required key 'name'", 0, diagnostic);
	}
	if (!name_value->is_string()) {
		return Fail(
			path,
			"manifest_bad_name",
			"'name' must be a string",
			LineOf(*name_value),
			diagnostic
		);
	}
	manifest->name = name_value->as_string();
	if (!IsValidModName(manifest->name)) {
		return Fail(
			path,
			"manifest_bad_name",
			"name must match [a-z][a-z0-9_]* and be 1..32 bytes",
			LineOf(*name_value),
			diagnostic
		);
	}
	if (IsLuaKeyword(manifest->name)) {
		return Fail(
			path,
			"manifest_reserved_name",
			"name '" + manifest->name + "' is a Lua keyword",
			LineOf(*name_value),
			diagnostic
		);
	}

	const toml::value *version_value = FindValue(table, "version");
	if (version_value == nullptr) {
		return Fail(
			path,
			"manifest_missing_key",
			"missing required key 'version'",
			0,
			diagnostic
		);
	}
	if (!version_value->is_string()) {
		return Fail(
			path,
			"manifest_bad_version",
			"'version' must be a string",
			LineOf(*version_value),
			diagnostic
		);
	}
	manifest->version = version_value->as_string();
	if (!IsValidModVersion(manifest->version)) {
		return Fail(
			path,
			"manifest_bad_version",
			"version must be MAJOR.MINOR.PATCH without leading zeroes",
			LineOf(*version_value),
			diagnostic
		);
	}

	const toml::value *api_value = FindValue(table, "api");
	if (api_value == nullptr) {
		return Fail(path, "manifest_missing_key", "missing required key 'api'", 0, diagnostic);
	}
	if (!api_value->is_integer()) {
		return Fail(
			path,
			"manifest_bad_api",
			"'api' must be an integer",
			LineOf(*api_value),
			diagnostic
		);
	}
	const std::int64_t api = api_value->as_integer();
	if (api == 1) {
		return Fail(
			path,
			"manifest_schema_api_mismatch",
			"schema 2 requires api 2",
			LineOf(*api_value),
			diagnostic
		);
	}
	if (api != 2) {
		return Fail(
			path,
			"manifest_bad_api",
			"api must be 2, host has 2",
			LineOf(*api_value),
			diagnostic
		);
	}
	manifest->api = 2;

	if (const toml::value *requires_value = FindValue(table, "requires")) {
		if (!requires_value->is_array()) {
			return Fail(
				path,
				"manifest_unknown_capability",
				"'requires' must be an array of strings",
				LineOf(*requires_value),
				diagnostic
			);
		}
		for (const toml::value &capability_value : requires_value->as_array()) {
			if (!capability_value.is_string() || capability_value.as_string().empty()) {
				return Fail(
					path,
					"manifest_unknown_capability",
					"capability names must be non-empty strings",
					LineOf(capability_value),
					diagnostic
				);
			}
			const std::string capability = capability_value.as_string();
			if (IsCoreModCapability(capability)) {
				return Fail(
					path,
					"manifest_core_capability",
					"'" + capability + "' is core and must not be listed; remove it",
					LineOf(capability_value),
					diagnostic
				);
			}
			if (!IsKnownModCapability(capability)) {
				return Fail(
					path,
					"manifest_unknown_capability",
					"unknown capability '" + capability + "'",
					LineOf(capability_value),
					diagnostic
				);
			}
			if (std::find(manifest->requires.begin(), manifest->requires.end(), capability) !=
				manifest->requires.end()) {
				return Fail(
					path,
					"manifest_duplicate_capability",
					"duplicate capability '" + capability + "'",
					LineOf(capability_value),
					diagnostic
				);
			}
			manifest->requires.push_back(capability);
		}
		std::sort(manifest->requires.begin(), manifest->requires.end());
	}

	if (const toml::value *dependencies_value = FindValue(table, "dependencies")) {
		if (!dependencies_value->is_array()) {
			return Fail(
				path,
				"manifest_bad_dependency",
				"'dependencies' must be an array of strings",
				LineOf(*dependencies_value),
				diagnostic
			);
		}
		for (const toml::value &dependency_value : dependencies_value->as_array()) {
			if (!dependency_value.is_string() || dependency_value.as_string().empty()) {
				return Fail(
					path,
					"manifest_bad_dependency",
					"dependencies must be non-empty strings",
					LineOf(dependency_value),
					diagnostic
				);
			}
			ModDependency dependency;
			if (!ParseDependency(
					dependency_value.as_string(),
					path,
					LineOf(dependency_value),
					&dependency,
					diagnostic
				)) {
				return false;
			}
			if (dependency.name == manifest->name) {
				return Fail(
					path,
					"manifest_self_dependency",
					"mod cannot depend on itself",
					LineOf(dependency_value),
					diagnostic
				);
			}
			const auto duplicate = std::find_if(
				manifest->dependencies.begin(),
				manifest->dependencies.end(),
				[&](const ModDependency &existing) {
					return existing.name == dependency.name;
				}
			);
			if (duplicate != manifest->dependencies.end()) {
				return Fail(
					path,
					"manifest_duplicate_dependency",
					"duplicate dependency '" + dependency.name + "'",
					LineOf(dependency_value),
					diagnostic
				);
			}
			manifest->dependencies.push_back(std::move(dependency));
		}
		std::sort(
			manifest->dependencies.begin(),
			manifest->dependencies.end(),
			[](const ModDependency &left, const ModDependency &right) {
				return left.name < right.name;
			}
		);
	}

	return true;
}

bool ParseModManifestFile(
	const std::filesystem::path &path,
	ModManifest *manifest,
	ModManifestDiagnostic *diagnostic
) {
	if (diagnostic != nullptr) {
		*diagnostic = ModManifestDiagnostic{};
	}
	std::error_code ec;
	if (!std::filesystem::is_regular_file(path, ec)) {
		return Fail(
			path.generic_string(),
			"manifest_missing",
			"missing mod.toml",
			0,
			diagnostic
		);
	}
	toml::value document;
	try {
		document = toml::parse(path.string());
	} catch (const toml::syntax_error &error) {
		int line = 0;
		const auto &errors = error.errors();
		if (!errors.empty() && !errors.front().locations().empty()) {
			line = static_cast<int>(
				errors.front().locations().front().first.first_line_number()
			);
		}
		return Fail(path.generic_string(), "manifest_parse", error.what(), line, diagnostic);
	} catch (const std::exception &error) {
		return Fail(
			path.generic_string(),
			"manifest_parse",
			error.what(),
			0,
			diagnostic
		);
	}
	if (!document.is_table()) {
		return Fail(
			path.generic_string(),
			"manifest_parse",
			"manifest must be a TOML table",
			0,
			diagnostic
		);
	}
	return ParseModManifest(document.as_table(), path.generic_string(), manifest, diagnostic);
}

} // namespace vangers::script
