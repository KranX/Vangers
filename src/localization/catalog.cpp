#include "catalog.h"

#include "settings/text_encoding.h"

#include <SDL3/SDL_filesystem.h>

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <toml.hpp>

namespace vangers::localization {
namespace {
using Table = std::map<std::string, std::string>;
std::string signature(std::string_view pattern) {
	std::string result;
	for (std::size_t i = 0; i < pattern.size(); ++i) {
		if (pattern[i] != '%')
			continue;
		if (++i == pattern.size() || (pattern[i] != '%' && pattern[i] != 'd' && pattern[i] != 's'))
			throw std::invalid_argument("Item template supports only %d, %s and %%");
		if (pattern[i] != '%')
			result += pattern[i];
	}
	return result;
}
std::string format(std::string_view pattern, char kind, std::string_view value) {
	const auto args = signature(pattern);
	if (!args.empty() && args != std::string(1, kind))
		throw std::invalid_argument("Item template has an incompatible argument");
	std::string result;
	for (std::size_t i = 0; i < pattern.size(); ++i) {
		if (pattern[i] != '%')
			result += pattern[i];
		else if (pattern[++i] == '%')
			result += '%';
		else
			result += value;
	}
	return result;
}
toml::ordered_value read(const std::filesystem::path &path) {
	const auto label = path.u8string();
	std::ifstream in(path, std::ios::binary);
	if (!in)
		throw std::runtime_error("Invalid locale file: " + label + ": could not open");
	// toml11's path overload narrows the path to name its input. Open the
	// native path ourselves and give the stream parser a UTF-8 diagnostic label.
	auto result = toml::try_parse<toml::ordered_type_config>(in, label);
	if (result.is_err())
		throw std::runtime_error(
			"Invalid locale file: " + label + ": " + toml::format_error(result.unwrap_err().front())
		);
	return std::move(result.unwrap());
}
Table table(const toml::ordered_value &document, const std::string &name) {
	Table out;
	if (!document.contains(name) || !document.at(name).is_table())
		throw std::runtime_error("Locale is missing table: " + name);
	for (const auto &[key, value] : document.at(name).as_table(std::nothrow)) {
		if (key.empty() || key.size() > 128)
			throw std::runtime_error("Invalid locale key: " + key);
		for (unsigned char c : key)
			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
					c == '.' || c == '_' || c == '-'))
				throw std::runtime_error("Invalid locale key: " + key);
		if (!value.is_string())
			throw std::runtime_error("Locale value is not a string: " + key);
		const auto &s = value.as_string(std::nothrow);
		if (s.find('\0') != std::string::npos || !settings::is_valid_utf8(s))
			throw std::runtime_error("Invalid UTF-8 locale string: " + key);
		if ((name == "prompts" || (name == "strings" && key.rfind("compass.", 0) == 0)) &&
			(s.find_first_of("\r\n\f") != std::string::npos ||
				s.find("\u2028") != std::string::npos || s.find("\u2029") != std::string::npos))
			throw std::runtime_error("Locale caption must be a single line: " + key);
		if (name == "strings" && key == "uvs.task_complete") {
			try {
				(void)format_task_complete(s, {}, 0);
			} catch (const std::invalid_argument &error) {
				throw std::runtime_error("Invalid locale template " + key + ": " + error.what());
			}
		}
		if (name == "strings" && key.rfind("notification.", 0) == 0) {
			try {
				if (signature(s) != "s" || s.find('\f') != s.npos)
					throw std::invalid_argument("Expected one %s and no page breaks");
			} catch (const std::invalid_argument &error) {
				throw std::runtime_error("Invalid locale template " + key + ": " + error.what());
			}
		}
		out.emplace(key, s);
	}
	return out;
}
auto resolve_paths(const Table &values, const std::filesystem::path &package) {
	constexpr std::string_view prefix = "@package:";
	std::map<std::string, std::filesystem::path> resolved;
	for (const auto &[key, value] : values) {
		std::string_view relative = value;
		const bool bundled = relative.substr(0, prefix.size()) == prefix;
		if (bundled)
			relative.remove_prefix(prefix.size());
		const auto path = std::filesystem::u8path(relative);
		// Windows /file is rooted on the current drive, but is_absolute() is
		// false because it has no drive name. Resources must have no root at all.
		if (relative.empty() || path.has_root_path() || relative.find('\\') != relative.npos ||
			relative.find(':') != relative.npos)
			throw std::runtime_error("Invalid locale resource path: " + key);
		for (const auto &part : path)
			if (part == "..")
				throw std::runtime_error("Locale resource escapes its root: " + key);
		resolved.emplace(key, bundled ? package / path : path);
	}
	return resolved;
}
std::string requested;
std::unique_ptr<Catalog> active;

std::filesystem::path locale_root() {
#ifdef _WIN32
	if (const wchar_t *root = _wgetenv(L"VANGERS_LOCALES"); root && *root)
		return std::filesystem::path(root);
#else
	if (const auto *root = std::getenv("VANGERS_LOCALES"); root && *root)
		return std::filesystem::u8path(root);
#endif
	// A local package wins; do not hide malformed data with the installed copy.
	if (!std::filesystem::exists("locales"))
		if (const char *base = SDL_GetBasePath())
			return std::filesystem::u8path(base) / "locales";
	return "locales";
}

DescriptionStyle parse_description_style(const std::string &value) {
	if (value == "regular-top")
		return DescriptionStyle::RegularTop;
	if (value == "regular-centered")
		return DescriptionStyle::RegularCentered;
	if (value == "compact-centered")
		return DescriptionStyle::CompactCentered;
	throw std::runtime_error("Invalid description_style in locale manifest: " + value);
}
DescriptionStyle
read_description_style(const toml::ordered_value &manifest, DescriptionStyle fallback) {
	return manifest.contains("description_style")
			   ? parse_description_style(manifest.at("description_style").as_string())
			   : fallback;
}
void description_styles(
	const toml::ordered_value &manifest,
	const Table &strings,
	std::map<std::string, DescriptionStyle> &styles
) {
	if (!manifest.contains("description_styles"))
		return;
	for (const auto &[key, value] : table(manifest, "description_styles")) {
		if (key.rfind("descriptions.", 0) != 0 || !strings.count(key))
			throw std::runtime_error("Unknown description style key: " + key);
		styles[key] = parse_description_style(value);
	}
}
void load_prompts(const toml::ordered_value &document, Table &strings) {
	// Optional game.lst overrides. Missing rows keep their original script text.
	if (!document.contains("prompts"))
		return;
	const auto number = [](std::string_view part) {
		return !part.empty() && (part.size() == 1 || part.front() != '0') &&
			   part.find_first_not_of("0123456789") == part.npos;
	};
	for (const auto &[key, value] : table(document, "prompts")) {
		const std::string_view id = key;
		const auto dot = id.find('.');
		if (dot == id.npos || !number(id.substr(0, dot)) || !number(id.substr(dot + 1)) ||
			value.empty())
			throw std::runtime_error("Invalid game.lst prompt: " + key);
		strings["prompt." + key] = value;
	}
}
} // namespace

Table read_dialogue(const std::filesystem::path &path) {
	const auto document = read(path);
	if (document.as_table().size() != 1)
		throw std::runtime_error("Expected only [dialogue] in " + path.u8string());
	return table(document, "dialogue");
}

bool valid_locale_id(std::string_view id) {
	if (id.empty() || id.size() > 48 || id.front() == '-' || id.back() == '-')
		return false;
	for (unsigned char c : id)
		if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'))
			return false;
	return true;
}

Catalog::Catalog(const std::filesystem::path &root, const std::string &id): id_(id) {
	if (!valid_locale_id(id))
		throw std::invalid_argument("Invalid locale ID: " + id);
	const auto english = read(root / "en" / "manifest.toml");
	description_style_ = read_description_style(english, description_style_);
	resources_ = resolve_paths(table(english, "resources"), root / "en");
	const auto english_strings = read(root / "en" / "strings.toml");
	strings_ = table(english_strings, "strings");
	description_styles(english, strings_, description_styles_);
	encodings_ = table(english, "encodings");
	for (const auto &[key, value] : encodings_)
		if (!resources_.count(key) || (value != "utf8" && value != "cp866"))
			throw std::runtime_error("Invalid locale resource encoding: " + key);
	if (id == "en") {
		load_prompts(english_strings, strings_);
		return;
	}
	const auto manifest = root / id / "manifest.toml";
	if (!std::filesystem::exists(manifest)) {
		report("missing package; using en");
		load_prompts(english_strings, strings_);
		return;
	}
	const auto local = read(manifest);
	description_style_ = read_description_style(local, description_style_);
	description_styles(local, strings_, description_styles_);
	if (local.contains("legacy_language")) {
		const auto &language = local.at("legacy_language").as_string();
		if (language != "en" && language != "ru")
			throw std::runtime_error("Invalid legacy_language in " + manifest.u8string());
		russian_ = language == "ru";
	}
	const auto document = read(root / id / "strings.toml");
	const auto translated = table(document, "strings");
	for (const auto &[key, value] : strings_) {
		(void)value;
		if (!translated.count(key))
			report("missing string " + key + "; using en");
	}
	for (const auto &[key, value] : translated) {
		if (!strings_.count(key))
			throw std::runtime_error("Unknown locale string key: " + key);
		const auto &english_text = strings_.at(key);
		if ((english_text.find("%d") != std::string::npos ||
				english_text.find("%s") != std::string::npos) &&
			signature(english_text) != signature(value))
			throw std::runtime_error("Locale template argument changed: " + key);
		if (key.rfind("notification.", 0) == 0 && english_text != value)
			english_notifications_.emplace(key, english_text);
		strings_[key] = value;
	}
	if (!russian_)
		load_prompts(english_strings, strings_);
	load_prompts(document, strings_);
	const auto assets = resolve_paths(table(local, "resources"), manifest.parent_path());
	const auto encodings = local.contains("encodings") ? table(local, "encodings") : Table{};
	for (const auto &[key, value] : encodings)
		if (!assets.count(key) || (value != "utf8" && value != "cp866"))
			throw std::runtime_error("Invalid locale resource encoding: " + key);
	for (const auto &[key, value] : assets) {
		if (!resources_.count(key))
			throw std::runtime_error("Unknown locale resource key: " + key);
		resources_[key] = value;
		encodings_[key] = encodings.count(key) ? encodings.at(key) : "utf8";
	}
	for (const auto &[key, value] : table(english, "resources")) {
		(void)value;
		if (!assets.count(key))
			report("missing resource " + key + "; using en");
	}
}

void Catalog::report(const std::string &message) const {
	if (reported_.insert(message).second) {
		diagnostics_.push_back("locale " + id_ + ": " + message);
		std::cerr << "Localization: " << diagnostics_.back() << '\n';
	}
}
const std::string &Catalog::text(const std::string &key) const {
	const auto it = strings_.find(key);
	if (it == strings_.end())
		throw std::runtime_error("Unknown locale string key: " + key);
	return it->second;
}
const std::string &Catalog::english_notification(const std::string &key) const {
	const auto it = english_notifications_.find(key);
	return it == english_notifications_.end() ? text(key) : it->second;
}
const std::string *Catalog::find_text(const std::string &key) const {
	const auto it = strings_.find(key);
	return it == strings_.end() ? nullptr : &it->second;
}
const std::filesystem::path &Catalog::resource(const std::string &key) const {
	const auto it = resources_.find(key);
	if (it == resources_.end())
		throw std::runtime_error("Unknown locale resource key: " + key);
	return it->second;
}
const std::string &Catalog::legacy_resource(const std::string &key) const {
	if (const auto it = legacy_resource_names_.find(key); it != legacy_resource_names_.end())
		return it->second;
	return legacy_resource_names_.emplace(key, resource(key).string()).first->second;
}
bool Catalog::resource_is_utf8(const std::string &key) const {
	(void)resource(key);
	const auto it = encodings_.find(key);
	return it == encodings_.end() || it->second == "utf8";
}
void request_locale(const std::string &id) {
	if (!valid_locale_id(id))
		throw std::invalid_argument("Invalid locale ID: " + id);
	if (requested != id) {
		active.reset();
		requested = id;
	}
}
const std::string &requested_locale() {
	return requested;
}
std::string startup_locale(const std::string &configured) {
	if (!requested.empty())
		return requested;
	if (!valid_locale_id(configured))
		throw std::invalid_argument("Invalid locale ID: " + configured);
	if (configured != "en") {
		const auto manifest = locale_root() / configured / "manifest.toml";
		if (std::filesystem::exists(manifest)) {
			const auto package = read(manifest);
			if (package.contains("cli_only") && package.at("cli_only").as_boolean())
				return "en";
		}
	}
	return configured;
}
const Catalog &catalog() {
	if (!active)
		active = std::make_unique<Catalog>(locale_root(), requested.empty() ? "en" : requested);
	return *active;
}
const char *text(const std::string &key) {
	return catalog().text(key).c_str();
}
const char *resource(const std::string &key) {
	return catalog().legacy_resource(key).c_str();
}
const std::filesystem::path &resource_path(const std::string &key) {
	return catalog().resource(key);
}
std::string resolve(std::string_view display_text) {
	constexpr std::string_view prefix = "@l10n:";
	return display_text.substr(0, prefix.size()) == prefix
			   ? text(std::string(display_text.substr(prefix.size())))
			   : std::string(display_text);
}
std::string format_integer(std::string_view pattern, int value) {
	return format(pattern, 'd', std::to_string(value));
}
std::string format_text(std::string_view pattern, std::string_view value) {
	return format(pattern, 's', value);
}

std::string format_task_complete(std::string_view pattern, std::string_view location, int reward) {
	std::string out;
	bool have_location = false, have_reward = false;
	for (std::size_t pos = 0; pos < pattern.size();) {
		if (pattern[pos] != '{' && pattern[pos] != '}') {
			out += pattern[pos++];
			continue;
		}
		if (pattern.substr(pos, 10) == "{location}" && !have_location) {
			out += location; // Values are data, never recursively interpreted.
			have_location = true;
			pos += 10;
		} else if (pattern.substr(pos, 8) == "{reward}" && !have_reward) {
			out += std::to_string(reward);
			have_reward = true;
			pos += 8;
		} else
			throw std::invalid_argument("Expected each of {location} and {reward} exactly once");
	}
	if (!have_location || !have_reward)
		throw std::invalid_argument("Expected each of {location} and {reward} exactly once");
	return out;
}
} // namespace vangers::localization
