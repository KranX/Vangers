#include "script_host.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <utility>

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
	lua_getfield(L, -1, "require");
	if (lua_iscfunction(L, -1) && lua_touserdata(L, lua_upvalueindex(1)) == this) {
		lua_pushnil(L);
		lua_setfield(L, -3, "require");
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

	lua_pushlightuserdata(L, this);
	lua_pushcclosure(L, HostRequire, 1);
	lua_setfield(L, -2, "require");
	lua_pop(L, 1);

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
	const bool loaded = engine_.ExecuteFileNested(resolved, &load_error);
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
	if (std::find(loaded_modules_.begin(), loaded_modules_.end(), name) != loaded_modules_.end()) {
		if (error != nullptr) {
			*error = "module is already loaded and cannot be disabled: " + name;
		}
		return false;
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
				*error = "manifest line " + std::to_string(line_number) +
						 ": expected name and path";
			}
			return false;
		}
		if (!names.insert(entry.name).second) {
			if (error != nullptr) {
				*error = "manifest line " + std::to_string(line_number) +
						 ": duplicate module " + entry.name;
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
					*error = "manifest module " + entry.name + ": unknown dependency " +
							 dependency;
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

bool ScriptHost::ReloadAll(std::string *error) {
	// Reloading re-executes module chunks. Old callbacks/timers must not
	// survive, otherwise a hot reload would duplicate event handlers.
	engine_.ClearEventSubscriptions();
	engine_.ClearTimers();

	for (const std::string &path : loaded_) {
		if (!engine_.LoadFile(path, error)) {
			return false;
		}
	}
	return true;
}

bool ScriptHost::Tick(std::uint64_t tick, std::string *error) {
	if (!engine_.UpdateTimers(tick, error) ||
		!engine_.Emit("pre_tick", tick, error) ||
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
