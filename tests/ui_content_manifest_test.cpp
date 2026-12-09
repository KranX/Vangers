#include <toml.hpp>

#include <filesystem>
#include <iostream>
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

std::string ReadString(
	const toml::ordered_table &table,
	const char *key,
	const std::string &resource_id
) {
	const auto found = table.find(key);
	if (found == table.end() || !found->second.is_string()) {
		Check(false, "resource " + resource_id + "." + key + " must be a string");
		return {};
	}
	return found->second.as_string(std::nothrow);
}

} // namespace

int main() {
	namespace fs = std::filesystem;

	const fs::path scripts_dir = TEST_SCRIPTS_DIR;
	const fs::path data_root = TEST_DATA_ROOT;
	const fs::path manifest_path = scripts_dir / "ui" / "content.toml";

	Check(fs::is_regular_file(manifest_path), "manifest exists", manifest_path.string());
	if (!fs::is_regular_file(manifest_path)) {
		return 1;
	}

	auto parsed = toml::try_parse<toml::ordered_type_config>(manifest_path);
	if (parsed.is_err()) {
		Check(false, "parse manifest", FormatErrors(parsed.unwrap_err()));
		return 1;
	}
	const auto &root = parsed.unwrap();
	Check(root.is_table(), "manifest root must be a table");
	if (!root.is_table()) {
		return 1;
	}

	const auto &root_table = root.as_table(std::nothrow);
	const auto version = root_table.find("version");
	Check(
		version != root_table.end() && version->second.is_integer() &&
			version->second.as_integer(std::nothrow) == 1,
		"manifest version must be 1"
	);

	const auto resources_it = root_table.find("resources");
	Check(
		resources_it != root_table.end() && resources_it->second.is_array(),
		"manifest resources must be an array"
	);
	if (resources_it == root_table.end() || !resources_it->second.is_array()) {
		return 1;
	}

	std::set<std::string> listed_paths;
	for (const auto &entry : resources_it->second.as_array(std::nothrow)) {
		Check(entry.is_table(), "resource entry must be a table");
		if (!entry.is_table()) {
			continue;
		}
		const auto &record = entry.as_table(std::nothrow);
		const std::string id = ReadString(record, "id", "<unknown>");
		const std::string path = ReadString(record, "path", id);
		const std::string kind = ReadString(record, "kind", id);
		const std::string locale = ReadString(record, "locale", id);
		const std::string resolution = ReadString(record, "resolution", id);

		Check(!id.empty(), "resource id must not be empty");
		Check(!path.empty(), "resource path must not be empty", id);
		Check(
			kind == "iscreen" || kind == "actint" || kind == "acs",
			"resource kind must be iscreen, actint or acs",
			id + ": " + kind
		);
		Check(locale == "en" || locale == "ru", "resource locale must be en or ru", id + ": " + locale);
		Check(!resolution.empty(), "resource resolution must not be empty", id);

		if (path.empty()) {
			continue;
		}
		Check(listed_paths.insert(path).second, "resource path must be unique", path);
		Check(
			fs::is_regular_file(data_root / path),
			"listed resource must exist",
			(data_root / path).string()
		);
	}

	const fs::path resource_root = data_root / "resource";
	Check(fs::is_directory(resource_root), "resource root exists", resource_root.string());
	if (fs::is_directory(resource_root)) {
		for (const auto &entry : fs::recursive_directory_iterator(resource_root)) {
			if (!entry.is_regular_file() || entry.path().extension() != ".uib") {
				continue;
			}
			const std::string relative =
				fs::relative(entry.path(), data_root).generic_string();
			Check(
				listed_paths.count(relative) != 0,
				"every compiled UI resource must be listed",
				relative
			);
		}
	}

	Check(!listed_paths.empty(), "manifest must list at least one compiled UI resource");

	std::cout << "ui content manifest: " << listed_paths.size()
			  << " compiled resources listed\n";
	return failures == 0 ? 0 : 1;
}
