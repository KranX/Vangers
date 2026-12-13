#ifndef VANGERS_SCRIPT_SCRIPT_HOST_H
#define VANGERS_SCRIPT_SCRIPT_HOST_H

#include "script_engine.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace vangers::script {

struct ScriptModInfo {
	std::string name;
	std::string entry;
	// Mod root used for content hashing and diagnostics. Empty for modules
	// loaded through the explicit text manifest.
	std::string directory;
	int api_version = 1;
	bool enabled = true;
	bool trusted = false;
	std::vector<std::string> dependencies;
};

// Thin orchestration layer above ScriptEngine: resolves scripts inside a
// trusted root, keeps track of loaded files and drives the per-tick scheduler.
class ScriptHost {
  public:
	ScriptHost(ScriptEngine &engine, std::string scripts_root);
	~ScriptHost();

	bool Load(std::string_view relative_path, std::string *error = nullptr);
	bool ReloadAll(std::string *error = nullptr);
	bool Tick(std::uint64_t tick, std::string *error = nullptr);
	bool Emit(std::string_view event, std::uint64_t tick, std::string *error = nullptr);

	// Installs `vangers.require(name)` into the current VM. Load() does this
	// lazily, so explicit calls are only needed when a script is executed
	// directly through ScriptEngine.
	bool InstallRequire(std::string *error = nullptr);

	// Loads one module by name. Dotted names map to rooted .lua paths unless a
	// manifest registered an explicit path. Already loaded modules are cached;
	// cycles are reported instead of recursing. A module that failed to load is
	// reported from cache until EnableModule retries it.
	bool RequireModule(std::string_view name, std::string *error = nullptr);

	// Safe module control. DisableModule removes a loaded module's event
	// subscriptions and timers, releases its environment and rejects future
	// loads; other modules keep running. It also clears failure/disabled marks
	// for the module. EnableModule clears the marks and allows the next
	// require to load the module again from scratch.
	bool DisableModule(std::string_view name, std::string *error = nullptr);
	bool EnableModule(std::string_view name, std::string *error = nullptr);
	const std::unordered_map<std::string, std::string> &FailedModules() const noexcept {
		return failed_modules_;
	}

	// Pushes the value returned by a loaded module onto the Lua stack. Returns
	// false and pushes nothing when the module has no cached value.
	bool PushModuleValue(std::string_view name);

	// Deterministic text manifest:
	//   name path [dependency...]
	// Entries load in file order after their dependencies. Blank lines and
	// `#` comments are ignored.
	bool LoadManifest(std::string_view relative_path, std::string *error = nullptr);

	// Discovers `<directory>/<mod>/mod.toml` manifests, validates name, entry,
	// API version and optional dependencies/enabled flag, then loads enabled
	// mods in deterministic dependency order through RequireModule. Structural
	// errors reject the whole directory before anything executes; a module that
	// fails at runtime is cached and does not stop the remaining mods.
	bool LoadMods(std::string_view relative_directory, std::string *error = nullptr);
	const std::vector<ScriptModInfo> &Mods() const noexcept {
		return mods_;
	}
	// When enabled, only manifests with `trusted = true` are loaded. This is a
	// transition policy; cryptographic signatures are a separate feature.
	void SetRequireTrustedMods(bool require_trusted) noexcept {
		require_trusted_mods_ = require_trusted;
	}
	bool RequireTrustedMods() const noexcept {
		return require_trusted_mods_;
	}

	const std::string &Root() const noexcept;
	const std::vector<std::string> &Loaded() const noexcept;
	const std::vector<std::string> &LoadedModules() const noexcept;

	// Resolves a path relative to the trusted script root. Exposed for callers
	// that read data files next to scripts (live module plans, content packs).
	bool ResolvePath(
		std::string_view relative_path,
		std::string *resolved,
		std::string *error = nullptr
	) const {
		return Resolve(relative_path, resolved, error);
	}

  private:
	static std::string NormalizeModuleName(std::string_view raw_name);
	bool Resolve(std::string_view relative_path, std::string *resolved, std::string *error) const;
	bool
	ResolveModulePath(std::string_view name, std::string *relative_path, std::string *error) const;

	ScriptEngine &engine_;
	std::string root_;
	std::vector<std::string> loaded_;
	std::vector<std::string> loaded_modules_;
	std::vector<std::string> loading_modules_;
	std::unordered_map<std::string, std::string> module_paths_;
	std::unordered_map<std::string, std::string> module_files_;
	std::unordered_map<std::string, std::string> failed_modules_;
	std::unordered_map<std::string, bool> disabled_modules_;
	std::vector<ScriptModInfo> mods_;
	bool require_trusted_mods_ = false;
	bool require_installed_ = false;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_SCRIPT_HOST_H
