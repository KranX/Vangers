#ifndef VANGERS_SCRIPT_SCRIPT_HOST_H
#define VANGERS_SCRIPT_SCRIPT_HOST_H

#include "mod_behavior.h"
#include "mod_hash.h"
#include "mod_manifest.h"
#include "mod_schema.h"
#include "mod_schema_compile.h"
#include "script_engine.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace vangers::script {

struct ScriptModInfo {
	std::string name;
	// Manifest format: 1 is the legacy TOML shape, 2 is the target shape.
	int schema = 1;
	// Mod version from schema 2 manifests. Empty for legacy manifests.
	std::string version;
	std::string entry;
	// Mod root used for content hashing and diagnostics. Empty for modules
	// loaded through the explicit text manifest.
	std::string directory;
	int api_version = 1;
	bool enabled = true;
	bool trusted = false;
	// Sorted capability list from schema 2 manifests.
	std::vector<std::string> requires;
	// Dependency names. Version constraints are validated by the loader.
	std::vector<std::string> dependencies;
	// Structured schema 2 dependency declarations, including version
	// constraints. Empty for legacy manifests.
	std::vector<ModDependency> dependency_specs;
	// True when the package has a `content/` directory.
	bool has_content = false;
};

enum class ModPackageStatus {
	Discovered,
	ManifestOk,
	ModSchemaOk,
	Loaded,
	Failed,
};

// One discovered mod package. The loader reads `mod.toml` once and keeps the
// package state together with its manifest diagnostics. Schema, behavior and
// Lua values are attached to this object as the later loader phases land.
struct ModPackage {
	ScriptModInfo info;
	std::filesystem::path manifest;
	// Resolved main.lua/entry path and module name, kept for diagnostics and
	// phase reporting. Empty for content-only packages.
	std::filesystem::path chunk;
	std::string module;
	std::optional<CompiledModSchema> mod_schema;
	std::optional<CompiledModBehavior> behavior;
	// Per-mod hashes from 08-multiplayer.md, 8.6. Zero for legacy schema 1.
	std::uint64_t package_hash = 0;
	std::uint64_t manifest_hash = 0;
	std::uint64_t mod_schema_hash = 0;
	std::uint64_t behavior_hash = 0;
	std::uint64_t view_hash = 0;
	ModPackageStatus status = ModPackageStatus::Discovered;
	std::vector<std::string> errors;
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

	// Installs `vangers.api.require(name)` into the current VM. Load() does this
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
	const std::vector<ModPackage> &Packages() const noexcept {
		return packages_;
	}
	// Number of `mod.toml` documents parsed by the last LoadMods call. The
	// loader parses each manifest exactly once; tests use this to guard against
	// accidental re-parsing.
	std::size_t ManifestParseCount() const noexcept {
		return manifest_parse_count_;
	}

	// Compiles the schemas of all loaded packages into open runtime registries.
	// Callers use fresh registries and discard them when this returns false.
	bool CompileModSchemas(
		TypeRegistry *types,
		GameModeRegistry *modes,
		std::string *error = nullptr
	) const;

	// Aggregate schema 2 hashes over loaded packages, sorted by mod name.
	ModHashSet AggregateHashes() const;
	// When enabled, only manifests with `trusted = true` are loaded. This is a
	// transition policy; cryptographic signatures are a separate feature.
	void SetRequireTrustedMods(bool require_trusted) noexcept {
		require_trusted_mods_ = require_trusted;
	}
	// Strict manifest mode rejects a mod directory that contains main.lua or
	// content/ but no mod.toml, instead of silently skipping it.
	void SetStrictManifests(bool strict) noexcept {
		strict_manifests_ = strict;
	}
	bool StrictManifests() const noexcept {
		return strict_manifests_;
	}
	bool RequireTrustedMods() const noexcept {
		return require_trusted_mods_;
	}

	// `--ext-types=off` rejects schema 2 mods that declare object types or
	// multiplayer modes. Content-only mods without a schema still load.
	void SetExtTypesEnabled(bool enabled) noexcept {
		ext_types_enabled_ = enabled;
	}
	bool ExtTypesEnabled() const noexcept {
		return ext_types_enabled_;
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
	std::vector<ModPackage> packages_;
	std::size_t manifest_parse_count_ = 0;
	bool require_trusted_mods_ = false;
	bool strict_manifests_ = false;
	bool ext_types_enabled_ = true;
	bool require_installed_ = false;
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_SCRIPT_HOST_H
