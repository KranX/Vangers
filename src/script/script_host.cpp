#include "script_host.h"

#include "mod_manifest.h"
#include "mod_hash.h"
#include "mod_schema_lua.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include <toml.hpp>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

namespace vangers::script {
namespace {

int HostRequire(lua_State *L) {
	auto *host = static_cast<ScriptHost *>(lua_touserdata(L, lua_upvalueindex(1)));
	if (host == nullptr) {
		return luaL_error(L, "script host is unavailable");
	}

	std::size_t length = 0;
	const char *name = luaL_checklstring(L, 1, &length);
	std::string error;
	if (!host->RequireModule(std::string_view(name, length), &error)) {
		lua_pushlstring(L, error.data(), error.size());
		return lua_error(L);
	}
	if (host->PushModuleValue(std::string_view(name, length))) {
		return 1;
	}
	lua_pushboolean(L, 1);
	return 1;
}

std::string Trim(std::string line) {
	while (!line.empty() && (line.back() == ' ' || line.back() == '\t' || line.back() == '\r')) {
		line.pop_back();
	}
	const std::size_t begin = line.find_first_not_of(" \t");
	if (begin == std::string::npos) {
		return {};
	}
	if (begin > 0) {
		line.erase(0, begin);
	}
	return line;
}

} // namespace

ScriptHost::ScriptHost(ScriptEngine &engine, std::string scripts_root)
	: engine_(engine), root_(std::move(scripts_root)) {
	std::replace(root_.begin(), root_.end(), '\\', '/');
	while (root_.size() > 1 && root_.back() == '/') {
		root_.pop_back();
	}
}

ScriptHost::~ScriptHost() {
	if (!require_installed_) {
		return;
	}
	lua_State *L = engine_.LuaState();
	if (L == nullptr) {
		return;
	}

	lua_getglobal(L, "vangers");
	if (!lua_istable(L, -1)) {
		lua_pop(L, 1);
		return;
	}
	lua_getfield(L, -1, "api");
	if (lua_istable(L, -1)) {
		lua_getfield(L, -1, "require");
		if (lua_iscfunction(L, -1) && lua_touserdata(L, lua_upvalueindex(1)) == this) {
			lua_pushnil(L);
			lua_setfield(L, -3, "require");
		}
		lua_pop(L, 1);
	}
	lua_pop(L, 2);
}

bool ScriptHost::Load(std::string_view relative_path, std::string *error) {
	if (!require_installed_ && !InstallRequire(error)) {
		return false;
	}

	std::string resolved;
	if (!Resolve(relative_path, &resolved, error)) {
		return false;
	}

	if (!engine_.LoadFile(resolved, error)) {
		return false;
	}

	if (std::find(loaded_.begin(), loaded_.end(), resolved) == loaded_.end()) {
		loaded_.push_back(resolved);
	}
	return true;
}

bool ScriptHost::InstallRequire(std::string *error) {
	if (require_installed_) {
		return true;
	}

	lua_State *L = engine_.LuaState();
	if (L == nullptr) {
		if (error != nullptr) {
			*error = "script engine is not initialized";
		}
		return false;
	}

	lua_getglobal(L, "vangers");
	if (!lua_istable(L, -1)) {
		lua_pop(L, 1);
		if (error != nullptr) {
			*error = "vangers host table is missing";
		}
		return false;
	}

	lua_getfield(L, -1, "api");
	if (!lua_istable(L, -1)) {
		lua_pop(L, 2);
		if (error != nullptr) {
			*error = "vangers.api table is missing";
		}
		return false;
	}
	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, HostRequire, 1);
	lua_setfield(L, -2, "require");
	lua_pop(L, 2);

	require_installed_ = true;
	return true;
}

bool ScriptHost::RequireModule(std::string_view raw_name, std::string *error) {
	if (!require_installed_ && !InstallRequire(error)) {
		return false;
	}

	const std::string name = NormalizeModuleName(raw_name);
	if (name.empty()) {
		if (error != nullptr) {
			*error = "module name is empty";
		}
		return false;
	}

	if (disabled_modules_.find(name) != disabled_modules_.end()) {
		if (error != nullptr) {
			*error = "module is disabled: " + name;
		}
		return false;
	}
	const auto failed = failed_modules_.find(name);
	if (failed != failed_modules_.end()) {
		if (error != nullptr) {
			*error = failed->second;
		}
		return false;
	}

	if (std::find(loaded_modules_.begin(), loaded_modules_.end(), name) != loaded_modules_.end()) {
		return true;
	}

	const auto cycle = std::find(loading_modules_.begin(), loading_modules_.end(), name);
	if (cycle != loading_modules_.end()) {
		std::string message = "module cycle: ";
		for (auto it = cycle; it != loading_modules_.end(); ++it) {
			message += *it;
			message += " -> ";
		}
		message += name;
		if (error != nullptr) {
			*error = message;
		}
		return false;
	}

	std::string relative_path;
	if (!ResolveModulePath(name, &relative_path, error)) {
		return false;
	}

	std::string resolved;
	if (!Resolve(relative_path, &resolved, error)) {
		return false;
	}

	loading_modules_.push_back(name);
	std::string load_error;
	const bool hide_vangers = std::any_of(
		mods_.begin(),
		mods_.end(),
		[&](const ScriptModInfo &mod) { return mod.name == name && mod.schema == 2; }
	);
	const bool loaded =
		engine_.ExecuteFileIsolated(resolved, name, &load_error, hide_vangers);
	loading_modules_.pop_back();

	if (!loaded) {
		std::string message = "module " + name + ": " + load_error;
		failed_modules_[name] = message;
		if (error != nullptr) {
			*error = message;
		}
		return false;
	}

	failed_modules_.erase(name);
	loaded_modules_.push_back(name);
	module_files_[name] = resolved;
	if (std::find(loaded_.begin(), loaded_.end(), resolved) == loaded_.end()) {
		loaded_.push_back(resolved);
	}
	return true;
}

std::string ScriptHost::NormalizeModuleName(std::string_view raw_name) {
	std::string name = Trim(std::string(raw_name));
	if (name.size() > 4 && name.compare(name.size() - 4, 4, ".lua") == 0) {
		name.resize(name.size() - 4);
	}
	return name;
}

bool ScriptHost::DisableModule(std::string_view raw_name, std::string *error) {
	const std::string name = NormalizeModuleName(raw_name);
	if (name.empty()) {
		if (error != nullptr) {
			*error = "module name is empty";
		}
		return false;
	}

	const auto loaded = std::find(loaded_modules_.begin(), loaded_modules_.end(), name);
	if (loaded != loaded_modules_.end()) {
		engine_.ClearModuleRuntime(name);
		loaded_modules_.erase(loaded);
		const auto file = module_files_.find(name);
		if (file != module_files_.end()) {
			const auto path = std::find(loaded_.begin(), loaded_.end(), file->second);
			if (path != loaded_.end()) {
				loaded_.erase(path);
			}
			module_files_.erase(file);
		}
	}

	failed_modules_.erase(name);
	disabled_modules_[name] = true;
	return true;
}

bool ScriptHost::EnableModule(std::string_view raw_name, std::string *error) {
	const std::string name = NormalizeModuleName(raw_name);
	if (name.empty()) {
		if (error != nullptr) {
			*error = "module name is empty";
		}
		return false;
	}
	disabled_modules_.erase(name);
	failed_modules_.erase(name);
	return true;
}

bool ScriptHost::PushModuleValue(std::string_view raw_name) {
	const std::string name = NormalizeModuleName(raw_name);
	if (name.empty()) {
		return false;
	}
	return engine_.PushModuleValue(name);
}

bool ScriptHost::LoadManifest(std::string_view relative_path, std::string *error) {
	if (!require_installed_ && !InstallRequire(error)) {
		return false;
	}

	std::string resolved;
	if (!Resolve(relative_path, &resolved, error)) {
		return false;
	}

	std::ifstream input(resolved, std::ios::binary);
	if (!input) {
		if (error != nullptr) {
			*error = "cannot open manifest: " + resolved;
		}
		return false;
	}

	struct ManifestEntry {
		std::string name;
		std::string path;
		std::vector<std::string> dependencies;
		int api_version = 0;
	};

	std::vector<ManifestEntry> entries;
	std::unordered_set<std::string> names;
	std::string line;
	int line_number = 0;
	while (std::getline(input, line)) {
		++line_number;
		line = Trim(std::move(line));
		if (line.empty() || line.front() == '#') {
			continue;
		}
		const std::size_t comment = line.find('#');
		if (comment != std::string::npos) {
			line = Trim(line.substr(0, comment));
			if (line.empty()) {
				continue;
			}
		}

		std::istringstream parser(line);
		ManifestEntry entry;
		if (!(parser >> entry.name >> entry.path)) {
			if (error != nullptr) {
				*error =
					"manifest line " + std::to_string(line_number) + ": expected name and path";
			}
			return false;
		}
		if (!names.insert(entry.name).second) {
			if (error != nullptr) {
				*error = "manifest line " + std::to_string(line_number) + ": duplicate module " +
						 entry.name;
			}
			return false;
		}
		std::string dependency;
		while (parser >> dependency) {
			if (dependency.compare(0, 4, "api=") == 0) {
				try {
					entry.api_version = std::stoi(dependency.substr(4));
				} catch (...) {
					entry.api_version = -1;
				}
				if (entry.api_version < 0) {
					if (error != nullptr) {
						*error = "manifest line " + std::to_string(line_number) +
								 ": invalid API version";
					}
					return false;
				}
				continue;
			}
			entry.dependencies.push_back(dependency);
		}
		if (entry.api_version > ScriptEngine::kApiVersion) {
			if (error != nullptr) {
				*error = "manifest module " + entry.name + " requires API " +
						 std::to_string(entry.api_version) + ", host has " +
						 std::to_string(ScriptEngine::kApiVersion);
			}
			return false;
		}
		entries.push_back(std::move(entry));
	}
	if (input.bad()) {
		if (error != nullptr) {
			*error = "cannot read manifest: " + resolved;
		}
		return false;
	}

	std::unordered_map<std::string, const ManifestEntry *> by_name;
	by_name.reserve(entries.size());
	for (const ManifestEntry &entry : entries) {
		by_name[entry.name] = &entry;
	}
	for (const ManifestEntry &entry : entries) {
		for (const std::string &dependency : entry.dependencies) {
			if (names.find(dependency) == names.end()) {
				if (error != nullptr) {
					*error = "manifest module " + entry.name + ": unknown dependency " + dependency;
				}
				return false;
			}
		}
	}

	for (const ManifestEntry &entry : entries) {
		module_paths_[entry.name] = entry.path;
	}

	std::unordered_map<std::string, int> state;
	std::vector<std::string> stack;
	auto visit = [&](auto &&self, const std::string &name) -> bool {
		int &current = state[name];
		if (current == 2) {
			return true;
		}
		if (current == 1) {
			std::string message = "module cycle: ";
			const auto start = std::find(stack.begin(), stack.end(), name);
			for (auto it = start; it != stack.end(); ++it) {
				message += *it;
				message += " -> ";
			}
			message += name;
			if (error != nullptr) {
				*error = message;
			}
			return false;
		}

		current = 1;
		stack.push_back(name);
		const auto entry = by_name.find(name);
		if (entry != by_name.end()) {
			for (const std::string &dependency : entry->second->dependencies) {
				if (!self(self, dependency)) {
					return false;
				}
			}
		}
		stack.pop_back();
		current = 2;
		return RequireModule(name, error);
	};

	for (const ManifestEntry &entry : entries) {
		if (!visit(visit, entry.name)) {
			return false;
		}
	}
	return true;
}

bool ScriptHost::LoadMods(std::string_view relative_directory, std::string *error) {
	if (!require_installed_ && !InstallRequire(error)) {
		return false;
	}

	std::string resolved;
	if (!Resolve(relative_directory, &resolved, error)) {
		return false;
	}

	std::error_code ec;
	const std::filesystem::path mods_root(resolved);
	if (!std::filesystem::is_directory(mods_root, ec)) {
		if (error != nullptr) {
			*error = "mod directory does not exist: " + resolved;
		}
		return false;
	}

	std::vector<std::filesystem::path> directories;
	for (const auto &entry : std::filesystem::directory_iterator(mods_root, ec)) {
		if (entry.is_directory()) {
			directories.push_back(entry.path());
		}
	}
	if (ec) {
		if (error != nullptr) {
			*error = "cannot read mod directory: " + ec.message();
		}
		return false;
	}
	std::sort(
		directories.begin(),
		directories.end(),
		[](const std::filesystem::path &left, const std::filesystem::path &right) {
			return left.filename().generic_string() < right.filename().generic_string();
		}
	);

	using ParsedMod = ModPackage;
	std::vector<ParsedMod> parsed;
	std::unordered_set<std::string> names;
	std::unordered_map<std::string, ModManifest> schema2_manifests;
	packages_.clear();
	manifest_parse_count_ = 0;
	for (const auto &directory : directories) {
		const std::filesystem::path manifest = directory / "mod.toml";
		if (!std::filesystem::is_regular_file(manifest, ec)) {
			if (strict_manifests_) {
				const bool has_main = std::filesystem::is_regular_file(directory / "main.lua", ec);
				const bool has_content = std::filesystem::is_directory(directory / "content", ec);
				if (has_main || has_content) {
					if (error != nullptr) {
						*error = "mod directory " + directory.generic_string() +
								 ": manifest_missing: mod.toml is required";
					}
					return false;
				}
			}
			continue;
		}

		toml::value document;
		try {
			++manifest_parse_count_;
			document = toml::parse(manifest.string());
		} catch (const std::exception &exception) {
			if (error != nullptr) {
				*error = "mod manifest " + manifest.generic_string() + ": " + exception.what();
			}
			return false;
		}
		if (!document.is_table()) {
			if (error != nullptr) {
				*error = "mod manifest " + manifest.generic_string() + ": expected a table";
			}
			return false;
		}
		const toml::table &table = document.as_table();

		const auto schema_entry = table.find("schema");
		if (schema_entry != table.end()) {
			if (!schema_entry->second.is_integer()) {
				if (error != nullptr) {
					*error = "mod manifest " + manifest.generic_string() +
							 ": manifest_bad_schema: schema must be an integer";
				}
				return false;
			}
			const std::int64_t schema = schema_entry->second.as_integer();
			if (schema != 1 && schema != 2) {
				if (error != nullptr) {
					*error = "mod manifest " + manifest.generic_string() +
							 ": manifest_bad_schema: schema must be 1 or 2";
				}
				return false;
			}
			if (schema == 2) {
				ModManifest parsed_manifest;
				ModManifestDiagnostic diagnostic;
				if (!ParseModManifest(
						table,
						manifest.generic_string(),
						&parsed_manifest,
						&diagnostic
					)) {
					if (error != nullptr) {
						*error = diagnostic.path;
						if (diagnostic.line > 0) {
							*error += ":" + std::to_string(diagnostic.line);
						}
						*error += ": " + diagnostic.code + ": " + diagnostic.message;
					}
					return false;
				}
				if (!names.insert(parsed_manifest.name).second ||
					std::any_of(mods_.begin(), mods_.end(), [&](const ScriptModInfo &mod) {
						return mod.name == parsed_manifest.name;
					})) {
					if (error != nullptr) {
						*error = "duplicate mod: " + parsed_manifest.name;
					}
					return false;
				}

				const std::filesystem::path main_lua = directory / "main.lua";
				const std::filesystem::path content_dir = directory / "content";
				const bool has_main = std::filesystem::is_regular_file(main_lua, ec);
				const bool has_content = std::filesystem::is_directory(content_dir, ec);
				if (!has_main && !has_content) {
					if (error != nullptr) {
						*error = "mod " + parsed_manifest.name +
								 ": manifest_empty_mod: missing main.lua and content/";
					}
					return false;
				}
				if (has_content &&
					std::find(
						parsed_manifest.requires.begin(),
						parsed_manifest.requires.end(),
						"content"
					) == parsed_manifest.requires.end()) {
					if (error != nullptr) {
						*error = "mod " + parsed_manifest.name +
								 ": manifest_content_capability: content/ requires the " +
								 "'content' capability";
					}
					return false;
				}
				if (std::filesystem::is_regular_file(content_dir / "types.toml", ec) ||
					std::filesystem::is_regular_file(content_dir / "modes.toml", ec)) {
					if (error != nullptr) {
						*error = "mod " + parsed_manifest.name +
								 ": manifest_legacy_mod_schema_file: " +
								 "content/types.toml and content/modes.toml are legacy";
					}
					return false;
				}

				ScriptModInfo info;
				info.schema = 2;
				info.name = parsed_manifest.name;
				info.version = parsed_manifest.version;
				info.api_version = parsed_manifest.api;
				info.requires = parsed_manifest.requires;
				info.directory = directory.generic_string();
				info.has_content = has_content;
				info.enabled = true;
				if (has_main) {
					std::string relative_entry(relative_directory);
					std::replace(relative_entry.begin(), relative_entry.end(), '\\', '/');
					while (!relative_entry.empty() && relative_entry.back() == '/') {
						relative_entry.pop_back();
					}
					if (!relative_entry.empty()) {
						relative_entry += "/";
					}
					relative_entry += directory.filename().generic_string() + "/main.lua";
					info.entry = std::move(relative_entry);
					std::string resolved_entry;
					if (!Resolve(info.entry, &resolved_entry, error)) {
						return false;
					}
				}
				for (const ModDependency &dependency : parsed_manifest.dependencies) {
					info.dependencies.push_back(dependency.name);
					info.dependency_specs.push_back(dependency);
				}

				CompiledModSchema compiled;
				compiled.schema = 2;
				compiled.name = info.name;
				compiled.version = info.version;
				compiled.api = info.api_version;
				compiled.requires = info.requires;
				for (const ModDependency &dependency : parsed_manifest.dependencies) {
					std::string text = dependency.name;
					if (!dependency.op.empty()) {
						text += " " + dependency.op + " " + dependency.version;
					}
					compiled.dependencies.push_back(std::move(text));
				}
				if (has_main) {
					std::string schema_error;
					if (!RunModSchemaSandbox(
							main_lua,
							info.name,
							info.version,
							info.api_version,
							info.requires,
							&compiled,
							&schema_error,
							ext_types_enabled_
						)) {
						if (error != nullptr) {
							*error = "mod " + info.name + ": " + schema_error;
						}
						return false;
					}
				} else {
					NormalizeModSchema(&compiled);
					ModSchemaDiagnostic diagnostic;
					ModSchemaValidationPolicy policy;
					policy.ext_types_enabled = ext_types_enabled_;
					if (!ValidateModSchema(compiled, &diagnostic, policy)) {
						if (error != nullptr) {
							*error = "mod " + info.name + ": " + diagnostic.code + ": " +
									 diagnostic.message;
						}
						return false;
					}
				}
				// The schema sandbox owns the declaration body and resets the
				// compiled value, so re-attach manifest metadata afterwards.
				compiled.dependencies.clear();
				for (const ModDependency &dependency : parsed_manifest.dependencies) {
					std::string text = dependency.name;
					if (!dependency.op.empty()) {
						text += " " + dependency.op + " " + dependency.version;
					}
					compiled.dependencies.push_back(std::move(text));
				}

				CompiledModBehavior behavior;
				if (has_main) {
					std::string behavior_error;
					if (!RunModBehaviorSandbox(
							main_lua,
							compiled,
							&behavior,
							&behavior_error
						)) {
						if (error != nullptr) {
							*error = "mod " + info.name + ": " + behavior_error;
						}
						return false;
					}
				}

				ModHashes hashes;
				std::string hash_error;
				if (!ComputeModHashes(
						directory,
						parsed_manifest,
						compiled,
						&hashes,
						&hash_error,
						has_main ? &behavior : nullptr
					)) {
					if (error != nullptr) {
						*error = "mod " + info.name + ": " + hash_error;
					}
					return false;
				}

				schema2_manifests[parsed_manifest.name] = parsed_manifest;
				ModPackage package;
				package.info = std::move(info);
				package.manifest = manifest;
				package.chunk = main_lua;
				package.module = package.info.name;
				package.package_hash = hashes.package_hash;
				package.manifest_hash = hashes.manifest_hash;
				package.mod_schema_hash = hashes.mod_schema_hash;
				package.behavior_hash = hashes.behavior_hash;
				package.view_hash = hashes.view_hash;
				package.mod_schema = std::move(compiled);
				package.behavior = std::move(behavior);
				parsed.push_back(std::move(package));
				continue;
			}
		}

		const auto name_entry = table.find("name");
		if (name_entry == table.end() || !name_entry->second.is_string() ||
			name_entry->second.as_string().empty()) {
			if (error != nullptr) {
				*error = "mod manifest " + manifest.generic_string() + ": missing name";
			}
			return false;
		}
		const std::string name = name_entry->second.as_string();
		const std::string directory_name = directory.filename().generic_string();
		if (name != directory_name) {
			if (error != nullptr) {
				*error = "mod " + name + ": name must match directory " + directory_name;
			}
			return false;
		}
		if (!names.insert(name).second ||
			std::any_of(mods_.begin(), mods_.end(), [&](const ScriptModInfo &mod) {
				return mod.name == name;
			})) {
			if (error != nullptr) {
				*error = "duplicate mod: " + name;
			}
			return false;
		}

		const auto entry_entry = table.find("entry");
		if (entry_entry == table.end() || !entry_entry->second.is_string() ||
			entry_entry->second.as_string().empty()) {
			if (error != nullptr) {
				*error = "mod " + name + ": missing entry";
			}
			return false;
		}
		std::string entry_resolved;
		if (!Resolve(entry_entry->second.as_string(), &entry_resolved, error)) {
			return false;
		}

		ScriptModInfo info;
		info.name = name;
		info.entry = entry_entry->second.as_string();
		info.directory = directory.generic_string();
		const auto api_entry = table.find("api");
		if (api_entry != table.end()) {
			if (!api_entry->second.is_integer()) {
				if (error != nullptr) {
					*error = "mod " + info.name + ": api must be an integer";
				}
				return false;
			}
			const std::int64_t api_value = api_entry->second.as_integer();
			if (api_value < 1 || api_value > ScriptEngine::kApiVersion) {
				if (error != nullptr) {
					*error = "mod " + info.name + " requires API " + std::to_string(api_value) +
							 ", host has " + std::to_string(ScriptEngine::kApiVersion);
				}
				return false;
			}
			info.api_version = static_cast<int>(api_value);
		}
		const auto enabled_entry = table.find("enabled");
		if (enabled_entry != table.end()) {
			if (!enabled_entry->second.is_boolean()) {
				if (error != nullptr) {
					*error = "mod " + info.name + ": enabled must be a boolean";
				}
				return false;
			}
			info.enabled = enabled_entry->second.as_boolean();
		}
		const auto trusted_entry = table.find("trusted");
		if (trusted_entry != table.end()) {
			if (!trusted_entry->second.is_boolean()) {
				if (error != nullptr) {
					*error = "mod " + info.name + ": trusted must be a boolean";
				}
				return false;
			}
			info.trusted = trusted_entry->second.as_boolean();
		}
		const auto depends_entry = table.find("depends");
		if (depends_entry != table.end()) {
			if (!depends_entry->second.is_array()) {
				if (error != nullptr) {
					*error = "mod " + info.name + ": depends must be an array";
				}
				return false;
			}
			for (const toml::value &dependency : depends_entry->second.as_array()) {
				if (!dependency.is_string() || dependency.as_string().empty()) {
					if (error != nullptr) {
						*error =
							"mod " + info.name + ": dependency names must be non-empty strings";
					}
					return false;
				}
				const std::string dependency_name = dependency.as_string();
				if (std::find(
						info.dependencies.begin(), info.dependencies.end(), dependency_name
					) != info.dependencies.end()) {
					if (error != nullptr) {
						*error = "mod " + info.name + ": duplicate dependency " + dependency_name;
					}
					return false;
				}
				info.dependencies.push_back(dependency_name);
			}
		}
		parsed.push_back(ParsedMod{std::move(info), manifest});
		parsed.back().chunk = entry_resolved;
		parsed.back().module = name;
	}

	packages_ = parsed;
	for (ModPackage &package : packages_) {
		package.status = ModPackageStatus::ManifestOk;
	}
	const auto mark_packages_failed = [&](const std::string &message) {
		for (ModPackage &package : packages_) {
			package.status = ModPackageStatus::Failed;
			if (!message.empty()) {
				package.errors.push_back(message);
			}
		}
	};

	std::unordered_map<std::string, const ScriptModInfo *> by_name;
	for (const ParsedMod &mod : parsed) {
		by_name[mod.info.name] = &mod.info;
	}
	for (const ParsedMod &mod : parsed) {
		for (const std::string &dependency : mod.info.dependencies) {
			if (by_name.find(dependency) == by_name.end()) {
				const std::string message =
					mod.info.schema == 2
						? "mod " + mod.info.name + ": manifest_dependency_missing: " +
							  dependency
						: "mod " + mod.info.name + ": unknown dependency " + dependency;
				if (error != nullptr) {
					*error = message;
				}
				mark_packages_failed(message);
				return false;
			}
		}
		if (mod.info.schema == 2) {
			const auto manifest = schema2_manifests.find(mod.info.name);
			if (manifest != schema2_manifests.end()) {
				for (const ModDependency &dependency : manifest->second.dependencies) {
					if (dependency.op.empty()) {
						continue;
					}
					const auto target = schema2_manifests.find(dependency.name);
					if (target == schema2_manifests.end() ||
						!ModVersionSatisfies(
							target->second.version,
							dependency.op,
							dependency.version
						)) {
						const std::string message =
							"mod " + mod.info.name + ": manifest_version_conflict: " +
							dependency.name + " " + dependency.op + " " + dependency.version;
						if (error != nullptr) {
							*error = message;
						}
						mark_packages_failed(message);
						return false;
					}
				}
			}
		}
	}

	if (require_trusted_mods_) {
		for (const ParsedMod &mod : parsed) {
			if (mod.info.enabled && !mod.info.trusted) {
				const std::string message = "mod is not trusted: " + mod.info.name;
				if (error != nullptr) {
					*error = message;
				}
				mark_packages_failed(message);
				return false;
			}
		}
	}

	for (const ParsedMod &mod : parsed) {
		if (mod.info.enabled && !mod.info.entry.empty()) {
			module_paths_[mod.info.name] = mod.info.entry;
		}
		mods_.push_back(mod.info);
	}

	std::unordered_map<std::string, int> state;
	std::vector<std::string> stack;
	std::unordered_set<std::string> failed_names;
	std::string first_error;
	bool failed = false;
	auto visit = [&](auto &&self, const std::string &name) -> void {
		const auto info = by_name.find(name);
		if (info == by_name.end() || !info->second->enabled) {
			return;
		}
		if (failed_names.find(name) != failed_names.end()) {
			return;
		}
		int &current = state[name];
		if (current == 2) {
			return;
		}
		if (current == 1) {
			std::string message =
				info->second->schema == 2
					? "mod " + name + ": manifest_dependency_cycle: "
					: "mod dependency cycle: ";
			const auto start = std::find(stack.begin(), stack.end(), name);
			for (auto it = start; it != stack.end(); ++it) {
				message += *it;
				message += " -> ";
			}
			message += name;
			first_error = message;
			failed = true;
			failed_names.insert(name);
			return;
		}
		current = 1;
		stack.push_back(name);
		for (const std::string &dependency : info->second->dependencies) {
			self(self, dependency);
			if (failed_names.find(dependency) != failed_names.end()) {
				std::string message = "mod " + name +
									  ": manifest_dependency_failed: " + dependency;
				if (!first_error.empty()) {
					message += " (" + first_error + ")";
				}
				if (first_error.find("manifest_dependency_cycle") == std::string::npos) {
					first_error = std::move(message);
				}
				failed = true;
				failed_names.insert(name);
				stack.pop_back();
				return;
			}
		}
		stack.pop_back();
		current = 2;
		if (info->second->entry.empty()) {
			return;
		}
		std::string module_error;
		if (!RequireModule(name, &module_error)) {
			if (first_error.empty()) {
				first_error = module_error;
				failed = true;
			}
			failed_names.insert(name);
			return;
		}
		if (info->second->schema == 2) {
			lua_State *L = engine_.LuaState();
			const bool has_value = L != nullptr && PushModuleValue(name);
			if (!has_value || !lua_istable(L, -1)) {
				if (has_value) {
					lua_pop(L, 1);
				}
				if (first_error.empty()) {
					first_error = "mod " + name +
								  ": manifest_bad_module: main.lua must return a table";
					failed = true;
				}
				failed_names.insert(name);
				return;
			}
			lua_pop(L, 1);
		}
	};
	for (const ParsedMod &mod : parsed) {
		if (mod.info.enabled) {
			visit(visit, mod.info.name);
		}
	}
	if (failed) {
		if (error != nullptr) {
			*error = first_error;
		}
		mark_packages_failed(first_error);
		return false;
	}
	for (ModPackage &package : packages_) {
		package.status = ModPackageStatus::Loaded;
	}
	std::vector<std::string> published;
	published.reserve(packages_.size());
	for (const ModPackage &package : packages_) {
		if (package.status == ModPackageStatus::Loaded) {
			published.push_back(package.info.name);
		}
	}
	if (!engine_.PublishMods(published, error)) {
		return false;
	}
	return true;
}

bool ScriptHost::CompileModSchemas(
	TypeRegistry *types,
	GameModeRegistry *modes,
	std::string *error
) const {
	for (const ModPackage &package : packages_) {
		if (package.status != ModPackageStatus::Loaded || !package.mod_schema.has_value()) {
			continue;
		}
		std::string compile_error;
		if (!CompileModSchema(
				*package.mod_schema,
				types,
				modes,
				nullptr,
				&compile_error,
				package.behavior.has_value() ? &*package.behavior : nullptr
			)) {
			if (error != nullptr) {
				*error = "mod " + package.info.name + ": " + compile_error;
			}
			return false;
		}
	}
	return true;
}

ModHashSet ScriptHost::AggregateHashes() const {
	std::vector<ModHashes> entries;
	for (const ModPackage &package : packages_) {
		if (package.status != ModPackageStatus::Loaded || package.package_hash == 0) {
			continue;
		}
		ModHashes entry;
		entry.name = package.info.name;
		entry.version = package.info.version;
		entry.requires = package.info.requires;
		for (const ModDependency &dependency : package.info.dependency_specs) {
			entry.dependencies.push_back(
				dependency.op.empty()
					? dependency.name
					: dependency.name + " " + dependency.op + " " + dependency.version
			);
		}
		if (entry.dependencies.empty()) {
			entry.dependencies = package.info.dependencies;
		}
		entry.package_hash = package.package_hash;
		entry.manifest_hash = package.manifest_hash;
		entry.mod_schema_hash = package.mod_schema_hash;
		entry.behavior_hash = package.behavior_hash;
		entry.view_hash = package.view_hash;
		entries.push_back(std::move(entry));
	}
	return AggregateModHashes(entries);
}

bool ScriptHost::ReloadAll(std::string *error) {
	// Reloading re-executes module chunks. Old callbacks/timers must not
	// survive, otherwise a hot reload would duplicate event handlers.
	engine_.ClearEventSubscriptions();
	engine_.ClearTimers();

	for (const std::string &path : loaded_) {
		const auto module =
			std::find_if(module_files_.begin(), module_files_.end(), [&](const auto &entry) {
				return entry.second == path;
			});
		const bool hide_vangers =
			module != module_files_.end() &&
			std::any_of(mods_.begin(), mods_.end(), [&](const ScriptModInfo &mod) {
				return mod.name == module->first && mod.schema == 2;
			});
		const bool loaded = module != module_files_.end()
								? engine_.ExecuteFileIsolated(
										path,
										module->first,
										error,
										hide_vangers
									)
								: engine_.LoadFile(path, error);
		if (!loaded) {
			return false;
		}
	}
	return true;
}

bool ScriptHost::Tick(std::uint64_t tick, std::string *error) {
	if (!engine_.UpdateTimers(tick, error) || !engine_.Emit("pre_tick", tick, error) ||
		!engine_.Emit("world.tick", tick, error)) {
		return false;
	}
	return engine_.Emit("post_tick", tick, error);
}

bool ScriptHost::Emit(std::string_view event, std::uint64_t tick, std::string *error) {
	return engine_.Emit(event, tick, error);
}

const std::string &ScriptHost::Root() const noexcept {
	return root_;
}

const std::vector<std::string> &ScriptHost::Loaded() const noexcept {
	return loaded_;
}

const std::vector<std::string> &ScriptHost::LoadedModules() const noexcept {
	return loaded_modules_;
}

bool ScriptHost::Resolve(
	std::string_view relative_path,
	std::string *resolved,
	std::string *error
) const {
	std::string relative(relative_path);
	std::replace(relative.begin(), relative.end(), '\\', '/');

	if (relative.empty()) {
		if (error != nullptr) {
			*error = "script path is empty";
		}
		return false;
	}
	if (relative.front() == '/' || (relative.size() >= 2 && relative[1] == ':')) {
		if (error != nullptr) {
			*error = "script path must be relative to the script root";
		}
		return false;
	}

	std::size_t start = 0;
	while (start <= relative.size()) {
		const std::size_t end = relative.find('/', start);
		const std::size_t length = end == std::string::npos ? relative.size() - start : end - start;
		const std::string_view part(relative.data() + start, length);
		if (part == "..") {
			if (error != nullptr) {
				*error = "script path must not escape the script root";
			}
			return false;
		}
		if (end == std::string::npos) {
			break;
		}
		start = end + 1;
	}

	if (root_.empty()) {
		*resolved = relative;
	} else {
		*resolved = root_ + "/" + relative;
	}
	return true;
}

bool ScriptHost::ResolveModulePath(
	std::string_view name,
	std::string *relative_path,
	std::string *error
) const {
	const auto registered = module_paths_.find(std::string(name));
	if (registered != module_paths_.end()) {
		*relative_path = registered->second;
		return true;
	}

	std::string path(name);
	std::replace(path.begin(), path.end(), '.', '/');
	path += ".lua";

	// Resolve validates traversal; this check keeps the error module-specific.
	if (path.front() == '/' || (path.size() >= 2 && path[1] == ':')) {
		if (error != nullptr) {
			*error = "module name must be relative to the script root";
		}
		return false;
	}
	std::size_t start = 0;
	while (start <= path.size()) {
		const std::size_t end = path.find('/', start);
		const std::size_t length = end == std::string::npos ? path.size() - start : end - start;
		if (std::string_view(path.data() + start, length) == "..") {
			if (error != nullptr) {
				*error = "module name must not escape the script root";
			}
			return false;
		}
		if (end == std::string::npos) {
			break;
		}
		start = end + 1;
	}

	*relative_path = path;
	return true;
}

} // namespace vangers::script
