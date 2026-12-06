#ifndef VANGERS_SCRIPT_SCRIPT_HOST_H
#define VANGERS_SCRIPT_SCRIPT_HOST_H

#include "script_engine.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace vangers::script {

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

	// Safe module control. DisableModule rejects future loads but refuses to
	// disable a module that is already loaded, because its callbacks and timers
	// cannot be removed safely. EnableModule clears a failure/disabled mark and
	// allows the next require to retry.
	bool DisableModule(std::string_view name, std::string *error = nullptr);
	bool EnableModule(std::string_view name, std::string *error = nullptr);
	const std::unordered_map<std::string, std::string> &FailedModules() const noexcept {
		return failed_modules_;
	}

	// Deterministic text manifest:
	//   name path [dependency...]
	// Entries load in file order after their dependencies. Blank lines and
	// `#` comments are ignored.
	bool LoadManifest(std::string_view relative_path, std::string *error = nullptr);

	const std::string &Root() const noexcept;
	const std::vector<std::string> &Loaded() const noexcept;
	const std::vector<std::string> &LoadedModules() const noexcept;

  private:
	static std::string NormalizeModuleName(std::string_view raw_name);
	bool Resolve(std::string_view relative_path, std::string *resolved, std::string *error) const;
	bool ResolveModulePath(
		std::string_view name,
		std::string *relative_path,
		std::string *error
	) const;

	ScriptEngine &engine_;
	std::string root_;
	std::vector<std::string> loaded_;
	std::vector<std::string> loaded_modules_;
	std::vector<std::string> loading_modules_;
	std::unordered_map<std::string, std::string> module_paths_;
	std::unordered_map<std::string, std::string> failed_modules_;
	std::unordered_map<std::string, bool> disabled_modules_;
	bool require_installed_ = false;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_SCRIPT_HOST_H
