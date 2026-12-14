#include "mod_hash.h"

#include "mod_behavior.h"
#include "mod_limits.h"
#include "mod_manifest.h"
#include "mod_schema_compile.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace vangers::script {
namespace {

constexpr std::uint64_t kFnvOffset = 14695981039346656037ull;
constexpr std::uint64_t kFnvPrime = 1099511628211ull;

void HashU8(std::uint64_t *hash, std::uint8_t value) {
	*hash ^= value;
	*hash *= kFnvPrime;
}

void HashU16(std::uint64_t *hash, std::uint16_t value) {
	HashU8(hash, static_cast<std::uint8_t>(value & 0xffu));
	HashU8(hash, static_cast<std::uint8_t>((value >> 8) & 0xffu));
}

void HashU64(std::uint64_t *hash, std::uint64_t value) {
	for (int shift = 0; shift < 64; shift += 8) {
		HashU8(hash, static_cast<std::uint8_t>((value >> shift) & 0xffu));
	}
}

void HashString(std::uint64_t *hash, const std::string &value) {
	HashU16(hash, static_cast<std::uint16_t>(value.size()));
	for (const char character : value) {
		HashU8(hash, static_cast<std::uint8_t>(character));
	}
}

void HashDouble(std::uint64_t *hash, double value) {
	std::uint64_t bits = 0;
	static_assert(sizeof(bits) == sizeof(value));
	std::memcpy(&bits, &value, sizeof(bits));
	HashU64(hash, bits);
}

void HashFile(
	std::uint64_t *hash,
	const std::filesystem::path &path,
	const std::string &relative_path,
	std::string *error
) {
	std::ifstream input(path, std::ios::binary);
	if (!input) {
		if (error != nullptr) {
			*error = "cannot read " + path.generic_string();
		}
		return;
	}
	input.seekg(0, std::ios::end);
	const std::streamoff size = input.tellg();
	input.seekg(0, std::ios::beg);
	HashString(hash, relative_path);
	HashU64(hash, static_cast<std::uint64_t>(size));
	char buffer[8192];
	while (input) {
		input.read(buffer, sizeof(buffer));
		const std::streamsize count = input.gcount();
		for (std::streamsize index = 0; index < count; ++index) {
			HashU8(hash, static_cast<std::uint8_t>(buffer[index]));
		}
	}
}

std::uint64_t NormalizeHash(std::uint64_t hash) {
	return hash == 0 ? 1 : hash;
}

} // namespace

std::uint64_t ComputeModPackageHash(
	const std::filesystem::path &mod_root,
	std::string *error
) {
	if (!ValidateModPackageTree(mod_root, error)) {
		return 0;
	}
	std::error_code ec;
	if (!std::filesystem::is_directory(mod_root, ec)) {
		if (error != nullptr) {
			*error = "mod directory does not exist: " + mod_root.generic_string();
		}
		return 0;
	}
	std::vector<std::pair<std::string, std::filesystem::path>> files;
	for (std::filesystem::recursive_directory_iterator iterator(
			 mod_root,
			 std::filesystem::directory_options::skip_permission_denied,
			 ec
		 );
		 iterator != std::filesystem::recursive_directory_iterator();
		 iterator.increment(ec)) {
		if (ec) {
			if (error != nullptr) {
				*error = "cannot scan " + mod_root.generic_string() + ": " + ec.message();
			}
			return 0;
		}
		if (!iterator->is_regular_file(ec)) {
			continue;
		}
		const std::string relative =
			std::filesystem::relative(iterator->path(), mod_root, ec).generic_string();
		if (ec) {
			if (error != nullptr) {
				*error = "cannot resolve " + iterator->path().generic_string() + ": " +
						 ec.message();
			}
			return 0;
		}
		files.emplace_back(relative, iterator->path());
	}
	std::sort(files.begin(), files.end(), [](const auto &left, const auto &right) {
		return left.first < right.first;
	});

	std::uint64_t hash = kFnvOffset;
	for (const auto &[relative, file] : files) {
		HashFile(&hash, file, relative, error);
		if (error != nullptr && !error->empty()) {
			return 0;
		}
	}
	return NormalizeHash(hash);
}

bool ComputeModHashes(
	const std::filesystem::path &mod_root,
	const ModManifest &manifest,
	const CompiledModSchema &schema,
	ModHashes *hashes,
	std::string *error,
	const CompiledModBehavior *behavior
) {
	if (hashes == nullptr) {
		if (error != nullptr) {
			*error = "mod hashes output is null";
		}
		return false;
	}
	*hashes = ModHashes{};
	hashes->name = manifest.name;
	hashes->version = manifest.version;
	hashes->requires = manifest.requires;
	std::sort(hashes->requires.begin(), hashes->requires.end());
	for (const ModDependency &dependency : manifest.dependencies) {
		hashes->dependencies.push_back(
			dependency.op.empty()
				? dependency.name
				: dependency.name + " " + dependency.op + " " + dependency.version
		);
	}
	std::sort(hashes->dependencies.begin(), hashes->dependencies.end());
	if (error != nullptr) {
		error->clear();
	}

	hashes->package_hash = ComputeModPackageHash(mod_root, error);
	if (hashes->package_hash == 0) {
		return false;
	}

	std::uint64_t manifest_hash = kFnvOffset;
	HashString(&manifest_hash, manifest.name);
	HashString(&manifest_hash, manifest.version);
	HashU64(&manifest_hash, hashes->package_hash);
	HashU8(&manifest_hash, 0); // flags: no server/user policy bits in mod.toml
	HashU16(&manifest_hash, static_cast<std::uint16_t>(hashes->requires.size()));
	for (const std::string &capability : hashes->requires) {
		HashString(&manifest_hash, capability);
	}
	HashU16(&manifest_hash, static_cast<std::uint16_t>(hashes->dependencies.size()));
	for (const std::string &dependency : hashes->dependencies) {
		HashString(&manifest_hash, dependency);
	}
	hashes->manifest_hash = NormalizeHash(manifest_hash);
	hashes->mod_schema_hash = NormalizeHash(ComputeModSchemaHash(schema));

	std::uint64_t behavior_hash = kFnvOffset;
	HashString(&behavior_hash, manifest.name);
	HashString(&behavior_hash, manifest.version);
	HashU16(&behavior_hash, static_cast<std::uint16_t>(manifest.api));
	const std::filesystem::path main_lua = mod_root / "main.lua";
	std::error_code ec;
	const bool has_main = std::filesystem::is_regular_file(main_lua, ec);
	HashU8(&behavior_hash, has_main ? 1 : 0);
	if (has_main) {
		HashFile(&behavior_hash, main_lua, "main.lua", error);
		if (error != nullptr && !error->empty()) {
			return false;
		}
	}
	hashes->behavior_hash = NormalizeHash(behavior_hash);

	// View data is behavior-owned. When behavior is available, hash sorted
	// object type defaults and mode cosmetics; otherwise keep a stable
	// diagnostic placeholder for schema-only tooling.
	std::uint64_t view_hash = kFnvOffset;
	if (behavior != nullptr) {
		std::vector<const BehaviorObjectType *> objects;
		objects.reserve(behavior->object_types.size());
		for (const BehaviorObjectType &object : behavior->object_types) {
			objects.push_back(&object);
		}
		std::sort(objects.begin(), objects.end(), [](const auto *left, const auto *right) {
			return left->name < right->name;
		});
		HashU16(&view_hash, static_cast<std::uint16_t>(objects.size()));
		for (const BehaviorObjectType *object : objects) {
			HashString(&view_hash, object->name);
			HashString(&view_hash, object->model);
			HashU64(
				&view_hash,
				static_cast<std::uint64_t>(static_cast<std::int64_t>(object->height))
			);
			HashDouble(&view_hash, object->scale);
			HashString(&view_hash, object->label);
		}

		std::vector<const BehaviorMultiplayerMode *> modes;
		modes.reserve(behavior->modes.size());
		for (const BehaviorMultiplayerMode &mode : behavior->modes) {
			modes.push_back(&mode);
		}
		std::sort(modes.begin(), modes.end(), [](const auto *left, const auto *right) {
			return left->name < right->name;
		});
		HashU16(&view_hash, static_cast<std::uint16_t>(modes.size()));
		for (const BehaviorMultiplayerMode *mode : modes) {
			HashString(&view_hash, mode->name);
			HashString(&view_hash, mode->title);
			HashString(&view_hash, mode->driver);
			HashU64(
				&view_hash,
				static_cast<std::uint64_t>(static_cast<std::int64_t>(mode->pass_radius))
			);
			HashU64(
				&view_hash,
				static_cast<std::uint64_t>(static_cast<std::int64_t>(mode->spawn_radius))
			);
			HashU64(
				&view_hash,
				static_cast<std::uint64_t>(static_cast<std::int64_t>(mode->spawn_ring_slots))
			);
			HashDouble(&view_hash, mode->checkpoint_scale);
			HashString(&view_hash, mode->checkpoint_model);
			HashString(&view_hash, mode->start_message);
		}
	} else {
		HashString(&view_hash, "no-view");
		HashString(&view_hash, manifest.name);
		HashString(&view_hash, manifest.version);
	}
	hashes->view_hash = NormalizeHash(view_hash);
	return true;
}

std::string FormatHash(std::uint64_t hash) {
	std::ostringstream output;
	output << std::hex << std::setw(16) << std::setfill('0') << hash;
	return output.str();
}

ModHashSet AggregateModHashes(const std::vector<ModHashes> &entries) {
	std::vector<const ModHashes *> sorted;
	sorted.reserve(entries.size());
	for (const ModHashes &entry : entries) {
		sorted.push_back(&entry);
	}
	std::sort(sorted.begin(), sorted.end(), [](const ModHashes *left, const ModHashes *right) {
		return left->name < right->name;
	});

	ModHashSet result;
	std::uint64_t manifest = kFnvOffset;
	std::uint64_t schema = kFnvOffset;
	std::uint64_t behavior = kFnvOffset;
	std::uint64_t view = kFnvOffset;
	for (const ModHashes *entry : sorted) {
		std::vector<std::string> requires = entry->requires;
		std::vector<std::string> dependencies = entry->dependencies;
		std::sort(requires.begin(), requires.end());
		std::sort(dependencies.begin(), dependencies.end());
		HashString(&manifest, entry->name);
		HashString(&manifest, entry->version);
		HashU64(&manifest, entry->package_hash);
		HashU8(&manifest, 0); // flags: no server/user policy bits in mod.toml
		HashU16(&manifest, static_cast<std::uint16_t>(requires.size()));
		for (const std::string &capability : requires) {
			HashString(&manifest, capability);
		}
		HashU16(&manifest, static_cast<std::uint16_t>(dependencies.size()));
		for (const std::string &dependency : dependencies) {
			HashString(&manifest, dependency);
		}

		HashString(&schema, entry->name);
		HashU64(&schema, entry->mod_schema_hash);
		HashString(&behavior, entry->name);
		HashU64(&behavior, entry->behavior_hash);
		HashString(&view, entry->name);
		HashU64(&view, entry->view_hash);
	}
	result.manifest_hash = NormalizeHash(manifest);
	result.mod_schema_hash = NormalizeHash(schema);
	result.behavior_hash = NormalizeHash(behavior);
	result.view_hash = NormalizeHash(view);
	return result;
}

} // namespace vangers::script
