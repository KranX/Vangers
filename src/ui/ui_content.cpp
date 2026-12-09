#include "ui_content.h"

#include <toml.hpp>

#include <map>

namespace vangers::ui {
namespace {

using TomlValue = toml::ordered_value;
using TomlTable = toml::ordered_table;

std::map<std::string, std::string> &resource_paths() {
	static std::map<std::string, std::string> paths;
	return paths;
}

bool &manifest_loaded() {
	static bool loaded = false;
	return loaded;
}

void load_manifest() {
	if (manifest_loaded()) {
		return;
	}
	manifest_loaded() = true;

	auto parsed = toml::try_parse<toml::ordered_type_config>("scripts/ui/content.toml");
	if (parsed.is_err()) {
		return;
	}
	const TomlValue &root = parsed.unwrap();
	if (!root.is_table()) {
		return;
	}
	const TomlTable &table = root.as_table(std::nothrow);
	const auto resources = table.find("resources");
	if (resources == table.end() || !resources->second.is_array()) {
		return;
	}
	for (const TomlValue &entry : resources->second.as_array(std::nothrow)) {
		if (!entry.is_table()) {
			continue;
		}
		const TomlTable &record = entry.as_table(std::nothrow);
		const auto id = record.find("id");
		const auto path = record.find("path");
		if (id == record.end() || path == record.end()) {
			continue;
		}
		if (!id->second.is_string() || !path->second.is_string()) {
			continue;
		}
		resource_paths()[id->second.as_string(std::nothrow)] =
			path->second.as_string(std::nothrow);
	}
}

} // namespace

std::string UiContentPath(const std::string &id, const std::string &fallback) {
	load_manifest();
	const auto found = resource_paths().find(id);
	if (found == resource_paths().end()) {
		return fallback;
	}
	return found->second;
}

} // namespace vangers::ui
