#include <toml.hpp>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <regex>
#include <set>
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

std::string FormatErrors(const std::vector<toml::error_info> &errors) {
	std::string message;
	for (const toml::error_info &error : errors) {
		message += toml::format_error(error);
	}
	return message;
}

std::optional<std::string> FindString(const toml::ordered_table &table, const char *key) {
	const auto found = table.find(key);
	if (found == table.end() || !found->second.is_string()) {
		return std::nullopt;
	}
	return found->second.as_string(std::nothrow);
}

std::optional<long long> FindInteger(const toml::ordered_table &table, const char *key) {
	const auto found = table.find(key);
	if (found == table.end() || !found->second.is_integer()) {
		return std::nullopt;
	}
	return found->second.as_integer(std::nothrow);
}

std::vector<std::string> FindStringArray(
	const toml::ordered_table &table,
	const char *key,
	const std::string &record_id,
	bool *present
) {
	const auto found = table.find(key);
	if (found == table.end()) {
		if (present != nullptr) {
			*present = false;
		}
		return {};
	}
	if (present != nullptr) {
		*present = true;
	}
	if (!found->second.is_array()) {
		Check(false, "record " + record_id + "." + key + " must be an array");
		return {};
	}
	std::vector<std::string> values;
	for (const auto &entry : found->second.as_array(std::nothrow)) {
		if (!entry.is_string()) {
			Check(false, "record " + record_id + "." + key + " entries must be strings");
			continue;
		}
		values.push_back(entry.as_string(std::nothrow));
	}
	return values;
}

struct ResourceRecord {
	std::string id;
	std::string path;
};

struct ScreenRecord {
	std::string id;
	std::string owner;
	std::string layout;
	std::vector<std::string> legacy_resources;
	std::size_t legacy_bindings = 0;
	std::string layout_source;
};

struct Ownership {
	std::vector<ScreenRecord> screens;
};

std::optional<toml::ordered_value> LoadToml(const std::filesystem::path &path, const char *name) {
	if (!std::filesystem::is_regular_file(path)) {
		Check(false, std::string(name) + " exists", path.string());
		return std::nullopt;
	}
	auto parsed = toml::try_parse<toml::ordered_type_config>(path);
	if (parsed.is_err()) {
		Check(false, std::string("parse ") + name, FormatErrors(parsed.unwrap_err()));
		return std::nullopt;
	}
	return parsed.unwrap();
}

std::size_t CountLegacyBindings(const std::string &source) {
	static const std::regex legacy_re(R"(legacy_[a-z_]+)");
	std::size_t count = 0;
	for (std::sregex_iterator it(source.begin(), source.end(), legacy_re), end; it != end; ++it) {
		++count;
	}
	return count;
}

std::optional<std::string> ReadFile(const std::filesystem::path &path) {
	std::ifstream stream(path, std::ios::binary);
	if (!stream) {
		return std::nullopt;
	}
	return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

std::map<std::string, std::filesystem::path> ListLuaFiles(const std::filesystem::path &directory) {
	std::map<std::string, std::filesystem::path> files;
	if (!std::filesystem::is_directory(directory)) {
		return files;
	}
	for (const auto &entry : std::filesystem::directory_iterator(directory)) {
		if (!entry.is_regular_file() || entry.path().extension() != ".lua") {
			continue;
		}
		files.emplace(entry.path().stem().string(), entry.path());
	}
	return files;
}

std::vector<ResourceRecord> LoadResources(const std::filesystem::path &path) {
	std::vector<ResourceRecord> resources;
	const auto parsed = LoadToml(path, "content.toml");
	if (!parsed.has_value() || !parsed->is_table()) {
		return resources;
	}
	const auto &root = parsed->as_table(std::nothrow);
	const auto found = root.find("resources");
	if (found == root.end() || !found->second.is_array()) {
		Check(false, "content.toml resources must be an array");
		return resources;
	}
	std::set<std::string> ids;
	for (const auto &entry : found->second.as_array(std::nothrow)) {
		if (!entry.is_table()) {
			Check(false, "content.toml resource must be a table");
			continue;
		}
		const auto &record = entry.as_table(std::nothrow);
		const auto id = FindString(record, "id");
		if (!id.has_value() || id->empty()) {
			Check(false, "content.toml resource id must be a non-empty string");
			continue;
		}
		if (!ids.insert(*id).second) {
			Check(false, "content.toml resource id must be unique", *id);
		}
		const auto resource_path = FindString(record, "path");
		resources.push_back({*id, resource_path.value_or("")});
	}
	return resources;
}

std::optional<Ownership> LoadOwnership(const std::filesystem::path &scripts_dir) {
	const auto ownership_path = scripts_dir / "ui" / "ownership.toml";
	const auto parsed = LoadToml(ownership_path, "ownership.toml");
	if (!parsed.has_value() || !parsed->is_table()) {
		return std::nullopt;
	}
	const auto &root = parsed->as_table(std::nothrow);
	const auto version = FindInteger(root, "version");
	Check(version.has_value() && *version == 1, "ownership.toml version must be 1");

	const auto found = root.find("screens");
	if (found == root.end() || !found->second.is_array()) {
		Check(false, "ownership.toml screens must be an array");
		return std::nullopt;
	}

	Ownership ownership;
	for (const auto &entry : found->second.as_array(std::nothrow)) {
		if (!entry.is_table()) {
			Check(false, "ownership screen must be a table");
			continue;
		}
		const auto &record = entry.as_table(std::nothrow);
		ScreenRecord screen;
		const auto id = FindString(record, "id");
		if (!id.has_value() || id->empty()) {
			Check(false, "screen id must be a non-empty string");
			continue;
		}
		screen.id = *id;
		screen.owner = FindString(record, "owner").value_or("");
		screen.layout = FindString(record, "layout").value_or("");
		screen.legacy_resources = FindStringArray(record, "legacy_resources", screen.id, nullptr);
		ownership.screens.push_back(std::move(screen));
	}
	return ownership;
}

void LoadLayoutSources(Ownership *ownership, const std::filesystem::path &scripts_dir) {
	for (ScreenRecord &screen : ownership->screens) {
		if (screen.layout.empty()) {
			continue;
		}
		const auto layout_path = scripts_dir / (screen.layout + ".lua");
		const auto source = ReadFile(layout_path);
		if (!source.has_value()) {
			Check(false, "screen layout exists", layout_path.string());
			continue;
		}
		screen.layout_source = *source;
		screen.legacy_bindings = CountLegacyBindings(*source);
	}
}

void RunOwnership(const std::filesystem::path &scripts_dir) {
	const auto resources = LoadResources(scripts_dir / "ui" / "content.toml");
	std::set<std::string> resource_ids;
	for (const ResourceRecord &resource : resources) {
		resource_ids.insert(resource.id);
	}

	auto ownership = LoadOwnership(scripts_dir);
	if (!ownership.has_value()) {
		return;
	}
	LoadLayoutSources(&*ownership, scripts_dir);

	const auto layouts = ListLuaFiles(scripts_dir / "ui" / "layouts");
	const auto screen_modules = ListLuaFiles(scripts_dir / "ui" / "screens");

	std::set<std::string> ids;
	std::set<std::string> layout_modules;
	std::set<std::string> covered_layouts;
	std::set<std::string> covered_screen_modules;
	std::set<std::string> referenced_resources;

	for (const ScreenRecord &screen : ownership->screens) {
		Check(!screen.id.empty(), "screen id must not be empty");
		Check(ids.insert(screen.id).second, "screen id must be unique", screen.id);

		const bool is_layout = screen.owner == "layout";
		const bool is_transitional = screen.owner == "transitional";
		const bool is_legacy = screen.owner == "legacy";
		const bool is_runtime = screen.owner == "runtime";
		const bool is_panel = screen.owner == "panel";
		const bool is_flow = screen.owner == "flow";
		Check(
			is_layout || is_transitional || is_legacy || is_runtime || is_panel || is_flow,
			"screen owner must be layout, transitional, legacy, runtime, panel or flow",
			screen.id + ": " + screen.owner
		);

		if (is_layout || is_transitional || is_panel) {
			Check(!screen.layout.empty(), "screen layout must not be empty", screen.id);
			if (!screen.layout.empty()) {
				Check(
					layout_modules.insert(screen.layout).second,
					"screen layout must be unique",
					screen.id + ": " + screen.layout
				);
				const auto layout_path = scripts_dir / (screen.layout + ".lua");
				const std::string layout_stem = layout_path.stem().string();
				covered_layouts.insert(layout_stem);
				Check(
					layouts.count(layout_stem) != 0,
					"screen layout file must exist",
					layout_path.string()
				);
			}
		} else {
			Check(screen.layout.empty(), "screen layout must be empty", screen.id);
		}

		if (is_layout || is_transitional) {
			const auto module_path = scripts_dir / "ui" / "screens" / (screen.id + ".lua");
			Check(
				screen_modules.count(screen.id) != 0,
				"screen action module must exist",
				module_path.string()
			);
			covered_screen_modules.insert(screen.id);
		}
		if (is_panel && screen_modules.count(screen.id) != 0) {
			// Panels may be loaded through the same layout model API as screens
			// (for example the shared menu decorations); their empty action
			// module is owned by the panel record.
			covered_screen_modules.insert(screen.id);
		}

		if (is_panel) {
			Check(screen.legacy_bindings == 0, "panel must not use legacy bindings", screen.id);
		}
		if (is_layout) {
			Check(
				screen.legacy_bindings == 0, "layout screen must not use legacy bindings", screen.id
			);
		}
		if (is_transitional) {
			Check(
				screen.legacy_bindings > 0,
				"transitional screen must use legacy bindings",
				screen.id
			);
		}
		if (is_legacy || is_runtime || is_flow) {
			Check(
				screen.legacy_bindings == 0,
				"screen without layout must not load a layout",
				screen.id
			);
		}

		if (is_layout || is_panel || is_flow || (is_runtime && screen.legacy_resources.empty())) {
			Check(
				screen.legacy_resources.empty(),
				"screen must not reference a legacy resource",
				screen.id
			);
		} else {
			Check(
				!screen.legacy_resources.empty(),
				"screen must reference at least one legacy resource",
				screen.id
			);
		}
		for (const std::string &resource : screen.legacy_resources) {
			Check(
				resource_ids.count(resource) != 0,
				"screen legacy resource must exist in content.toml",
				screen.id + ": " + resource
			);
			referenced_resources.insert(resource);
		}
	}

	for (const auto &entry : layouts) {
		Check(
			covered_layouts.count(entry.first) != 0,
			"every layout file must be owned by a screen",
			entry.second.string()
		);
	}
	for (const auto &entry : screen_modules) {
		Check(
			covered_screen_modules.count(entry.first) != 0,
			"every screen action module must be owned by a screen",
			entry.second.string()
		);
	}
	for (const ResourceRecord &resource : resources) {
		Check(
			referenced_resources.count(resource.id) != 0,
			"every legacy resource must be referenced by a screen",
			resource.id
		);
	}

	std::cout << "ui screen ownership: " << ownership->screens.size() << " screens, "
			  << layouts.size() << " layouts, " << resources.size() << " legacy resources\n";
}

void RunBudget(const std::filesystem::path &scripts_dir) {
	const auto budget = LoadToml(scripts_dir / "ui" / "legacy_budget.toml", "legacy_budget.toml");
	if (!budget.has_value() || !budget->is_table()) {
		return;
	}
	const auto &root = budget->as_table(std::nothrow);
	Check(FindInteger(root, "version").value_or(0) == 1, "legacy_budget.toml version must be 1");
	const auto max_bindings = FindInteger(root, "max_legacy_bindings");
	const auto max_transitional = FindInteger(root, "max_transitional_screens");
	const auto max_legacy = FindInteger(root, "max_legacy_screens");
	Check(max_bindings.has_value(), "legacy_budget.toml max_legacy_bindings must be an integer");
	Check(
		max_transitional.has_value(),
		"legacy_budget.toml max_transitional_screens must be an integer"
	);
	Check(max_legacy.has_value(), "legacy_budget.toml max_legacy_screens must be an integer");
	if (!max_bindings.has_value() || !max_transitional.has_value() || !max_legacy.has_value()) {
		return;
	}

	std::size_t actual_bindings = 0;
	for (const auto &entry : ListLuaFiles(scripts_dir / "ui" / "layouts")) {
		const auto source = ReadFile(entry.second);
		if (source.has_value()) {
			actual_bindings += CountLegacyBindings(*source);
		}
	}

	auto ownership = LoadOwnership(scripts_dir);
	if (!ownership.has_value()) {
		return;
	}
	LoadLayoutSources(&*ownership, scripts_dir);
	std::size_t transitional = 0;
	std::size_t legacy = 0;
	for (const ScreenRecord &screen : ownership->screens) {
		if (screen.owner == "transitional") {
			++transitional;
		}
		if (screen.owner == "legacy") {
			++legacy;
		}
	}

	std::cout << "ui legacy budget: bindings " << actual_bindings << "/" << *max_bindings
			  << ", transitional " << transitional << "/" << *max_transitional << ", legacy "
			  << legacy << "/" << *max_legacy << '\n';

	Check(
		actual_bindings <= static_cast<std::size_t>(*max_bindings),
		"legacy bindings must not exceed the budget",
		std::to_string(actual_bindings) + " > " + std::to_string(*max_bindings)
	);
	Check(
		transitional <= static_cast<std::size_t>(*max_transitional),
		"transitional screens must not exceed the budget",
		std::to_string(transitional) + " > " + std::to_string(*max_transitional)
	);
	Check(
		legacy <= static_cast<std::size_t>(*max_legacy),
		"legacy screens must not exceed the budget",
		std::to_string(legacy) + " > " + std::to_string(*max_legacy)
	);
	if (actual_bindings < static_cast<std::size_t>(*max_bindings)) {
		std::cout << "note: legacy binding budget can be lowered to " << actual_bindings << '\n';
	}
	if (transitional < static_cast<std::size_t>(*max_transitional)) {
		std::cout << "note: transitional screen budget can be lowered to " << transitional << '\n';
	}
	if (legacy < static_cast<std::size_t>(*max_legacy)) {
		std::cout << "note: legacy screen budget can be lowered to " << legacy << '\n';
	}
}

void RunDuplicates(const std::filesystem::path &scripts_dir) {
	if (std::filesystem::is_directory(scripts_dir / "ui" / "content")) {
		Check(
			false,
			"parallel screen content directory must not exist",
			(scripts_dir / "ui" / "content").string()
		);
	}

	auto ownership = LoadOwnership(scripts_dir);
	if (!ownership.has_value()) {
		return;
	}
	LoadLayoutSources(&*ownership, scripts_dir);

	std::set<std::string> ids;
	std::set<std::string> layouts;
	for (const ScreenRecord &screen : ownership->screens) {
		Check(ids.insert(screen.id).second, "duplicate screen id", screen.id);
		if (!screen.layout.empty()) {
			Check(
				layouts.insert(screen.layout).second,
				"duplicate screen layout",
				screen.id + ": " + screen.layout
			);
		}
	}

	std::cout << "ui duplicate definitions: " << ownership->screens.size() << " screens, "
			  << layouts.size() << " layouts\n";
}

} // namespace

int main(int argc, char **argv) {
	namespace fs = std::filesystem;
	const fs::path scripts_dir = TEST_SCRIPTS_DIR;
	const std::string mode = argc > 1 ? argv[1] : "ownership";

	if (mode == "ownership") {
		RunOwnership(scripts_dir);
	} else if (mode == "budget") {
		RunBudget(scripts_dir);
	} else if (mode == "duplicates") {
		RunDuplicates(scripts_dir);
	} else {
		std::cerr << "unknown mode: " << mode << '\n';
		return 2;
	}

	return failures == 0 ? 0 : 1;
}
