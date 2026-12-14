#ifndef VANGERS_SCRIPT_MOD_HASH_H
#define VANGERS_SCRIPT_MOD_HASH_H

#include "mod_manifest.h"
#include "mod_schema.h"

#include <cstdint>
#include <filesystem>
#include <string>

namespace vangers::script {

struct CompiledModBehavior;

struct ModHashes {
	std::string name;
	std::string version;
	std::vector<std::string> requires;
	std::vector<std::string> dependencies;
	std::uint64_t package_hash = 0;
	std::uint64_t manifest_hash = 0;
	std::uint64_t mod_schema_hash = 0;
	std::uint64_t behavior_hash = 0;
	std::uint64_t view_hash = 0;
};

struct ModHashSet {
	std::uint64_t manifest_hash = 0;
	std::uint64_t mod_schema_hash = 0;
	std::uint64_t behavior_hash = 0;
	std::uint64_t view_hash = 0;
};

// Aggregate hashes over all enabled mods. Entries are sorted by mod name, so
// load order does not matter.
ModHashSet AggregateModHashes(const std::vector<ModHashes> &entries);

// FNV-1a 64 over all regular files below `mod_root`, sorted by relative path.
std::uint64_t ComputeModPackageHash(
	const std::filesystem::path &mod_root,
	std::string *error = nullptr
);

// Per-mod hashes from 08-multiplayer.md, 8.6. The manifest hash of one mod is
// also its aggregate entry until multi-mod aggregation lands.
bool ComputeModHashes(
	const std::filesystem::path &mod_root,
	const ModManifest &manifest,
	const CompiledModSchema &schema,
	ModHashes *hashes,
	std::string *error = nullptr,
	const CompiledModBehavior *behavior = nullptr
);

// 16 lowercase hex characters, the wire and CLI form.
std::string FormatHash(std::uint64_t hash);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_MOD_HASH_H
