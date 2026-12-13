#ifndef VANGERS_SCRIPT_MOD_MANIFEST_H
#define VANGERS_SCRIPT_MOD_MANIFEST_H

#include <toml.hpp>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::script {

// One dependency declaration from `mod.toml`:
//
//   name
//   name op version
//
// `op` is empty when the dependency accepts any version.
struct ModDependency {
	std::string name;
	std::string op;
	std::string version;
};

// Schema 2 manifest. Schema 1 manifests are still handled by the legacy
// loader in ScriptHost; this structure only describes the target format.
struct ModManifest {
	int schema = 2;
	std::string name;
	std::string version;
	int api = 2;
	// Sorted by name after parsing.
	std::vector<std::string> requires;
	// Sorted by name after parsing.
	std::vector<ModDependency> dependencies;
};

struct ModManifestDiagnostic {
	std::string code;
	std::string message;
	std::string path;
	int line = 0;
};

// Parses an already loaded TOML table. `path` is used for diagnostics only.
bool ParseModManifest(
	const toml::table &table,
	std::string_view path,
	ModManifest *manifest,
	ModManifestDiagnostic *diagnostic = nullptr
);

// Reads and parses one `mod.toml`.
bool ParseModManifestFile(
	const std::filesystem::path &path,
	ModManifest *manifest,
	ModManifestDiagnostic *diagnostic = nullptr
);

bool IsValidModName(std::string_view name);
bool IsValidModVersion(std::string_view version);
bool ModVersionSatisfies(
	std::string_view version,
	std::string_view op,
	std::string_view required
);
bool IsKnownModCapability(std::string_view capability);
bool IsCoreModCapability(std::string_view capability);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_MOD_MANIFEST_H
