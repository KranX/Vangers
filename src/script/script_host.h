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
	// cycles are reported instead of recursing.
	bool RequireModule(std::string_view name, std::string *error = nullptr);

	// Deterministic text manifest:
	//   name path [dependency...]
	// Entries load in file order after their dependencies. Blank lines and
	// `#` comments are ignored.
	bool LoadManifest(std::string_view relative_path, std::string *error = nullptr);

	const std::string &Root() const noexcept;
	const std::vector<std::string> &Loaded() const noexcept;
	const std::vector<std::string> &LoadedModules() const noexcept;

  private:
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
	bool require_installed_ = false;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_SCRIPT_HOST_H
