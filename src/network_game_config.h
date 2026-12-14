#ifndef VANGERS_NETWORK_GAME_CONFIG_H
#define VANGERS_NETWORK_GAME_CONFIG_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::script {
struct GameModeDefinition;
}

namespace vangers::network {

// VANGERS-GAMECONFIG/4. The wire layout is documented in
// docs/spec/mod-api/08-multiplayer.md, 8.5.
inline constexpr std::uint16_t kGameConfigVersion = 4;
inline constexpr std::size_t kMaxGameConfigSlots = 64;
inline constexpr std::size_t kMaxGameConfigSettings = 64;
inline constexpr std::size_t kMaxGameConfigNameBytes = 64;
inline constexpr std::size_t kMaxGameConfigObjectNameBytes = 96;
inline constexpr std::size_t kMaxGameConfigTextBytes = 256;

// Shared typed field of a replicated object record. It stays in this header
// until the object wire migration (`VANGERS-OBJECTS/4`) renames it.
struct NetworkGameConfigField {
	std::string name;
	std::uint8_t type = 1; // 1 int, 2 bool, 3 text
	std::int64_t int_value = 0;
	std::string text_value;
};

enum class NetworkGameAccess : std::uint8_t {
	Owner = 1,
	Host = 2,
	Everyone = 3,
};

const char *NetworkGameAccessName(NetworkGameAccess access);
bool ParseNetworkGameAccess(std::string_view text, NetworkGameAccess *access);

struct NetworkGameConfigSlot {
	std::string slot;
	std::string object_name;
};

struct NetworkGameConfigAccess {
	std::string slot;
	NetworkGameAccess create = NetworkGameAccess::Owner;
	NetworkGameAccess update = NetworkGameAccess::Owner;
	NetworkGameAccess remove = NetworkGameAccess::Owner;
};

// Declarative settings schema. Legacy content modes leave min=max=0; schema 2
// settings always declare a real range. Text settings use max_text_bytes.
struct NetworkGameConfigSettingSchema {
	std::string name;
	std::uint8_t type = 1; // 1 int, 2 bool, 3 text
	std::int64_t min_value = 0;
	std::int64_t max_value = 0;
	std::uint16_t max_text_bytes = 256;
};

struct NetworkGameConfigSettingValue {
	std::string name;
	std::uint8_t type = 1;
	std::int64_t int_value = 0;
	std::string text_value;
};

// Aggregate hashes of the enabled mod set, from 08-multiplayer.md, 8.6. They
// are gates for join; zero means "no mod set" and is only used by local tests.
struct NetworkGameConfigHashes {
	std::uint64_t mod_schema_hash = 0;
	std::uint64_t behavior_hash = 0;
};

struct NetworkGameConfig {
	std::string mode_name;
	std::uint16_t mode_version = 1;
	std::vector<NetworkGameConfigSlot> slots;
	std::vector<NetworkGameConfigAccess> access;
	NetworkGameAccess default_access = NetworkGameAccess::Owner;
	std::vector<NetworkGameConfigSettingSchema> settings_schema;
	std::vector<NetworkGameConfigSettingValue> settings_values;
	std::uint64_t mod_schema_hash = 0;
	std::uint64_t behavior_hash = 0;
	// Derived from the normalized payload. It is not serialized; both peers
	// recompute it, and it remains useful in logs and tests.
	std::uint64_t rules_hash = 0;
};

void FinalizeNetworkGameConfig(NetworkGameConfig *config);
std::uint64_t ComputeNetworkGameConfigHash(const NetworkGameConfig &config);

// Checks limits, ordering-independent duplicates, access references and
// setting values against the declared schema. The input does not have to be
// sorted or finalized.
bool ValidateNetworkGameConfig(const NetworkGameConfig &config, std::string *error = nullptr);

std::vector<std::uint8_t> SerializeNetworkGameConfig(const NetworkGameConfig &config);
bool ParseNetworkGameConfig(
	const std::uint8_t *data,
	std::size_t size,
	NetworkGameConfig *config,
	std::string *error = nullptr
);

bool SameNetworkGameConfig(const NetworkGameConfig &a, const NetworkGameConfig &b);

// Human-readable first difference between two normalized configs, naming the
// mode, slot, object type or setting that differs. Empty when both are equal.
std::string DescribeNetworkGameConfigDifference(
	const NetworkGameConfig &expected,
	const NetworkGameConfig &actual
);

enum class NetworkGameOperation : std::uint8_t {
	Create = 1,
	Update = 2,
	Delete = 3,
};

// Resolves the active mode's `slots`/`access`/`default_access` policy for an
// object type and caller. A type not declared in any slot uses default_access
// (side mods). `is_owner` is only consulted for owner access on update/delete.
bool NetworkGameConfigAllows(
	const NetworkGameConfig &config,
	std::string_view object_name,
	NetworkGameOperation operation,
	bool is_host,
	bool is_owner
);

// Legacy protocol-6 adapter for base game types. It turns the fixed ServerData
// values into the same typed settings payload as a mod mode. `mode_values` is
// interpreted by game_type: VanWar [nascency, team_mode, world_access,
// max_kills, max_time], Mechosoma [world, product1, product2, one_at_a_time,
// team_mode], Passembloss [checkpoints_number, random_escave], Mustodont
// [name, team_mode]. The RNG seed stays in ServerData and is not part of the
// mod game config.
struct NetworkGameConfigSource {
	int game_type = -1;
	int initial_cash = 0;
	int artefacts_using = 0;
	int in_escave_time = 0;
	int color = 0;
	std::int64_t mode_values[5] = {};
};

NetworkGameConfig BuildNetworkGameConfig(
	const NetworkGameConfigSource &source,
	const NetworkGameConfigHashes &hashes = {}
);

// Builds a typed configuration for a game mode from its schema defaults and
// optional caller overrides. Overrides must match a declared setting name and
// type. Returns a config with an empty mode_name on error.
NetworkGameConfig BuildNetworkGameConfig(
	const script::GameModeDefinition &mode,
	const std::vector<NetworkGameConfigSettingValue> &overrides,
	const NetworkGameConfigHashes &hashes = {},
	std::string *error = nullptr
);

} // namespace vangers::network

#endif // VANGERS_NETWORK_GAME_CONFIG_H
