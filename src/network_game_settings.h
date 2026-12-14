#ifndef VANGERS_NETWORK_GAME_SETTINGS_H
#define VANGERS_NETWORK_GAME_SETTINGS_H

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
inline constexpr std::uint16_t kGameSettingsVersion = 4;
inline constexpr std::size_t kMaxGameSettingsSlots = 64;
inline constexpr std::size_t kMaxGameSettingsCount = 64;
inline constexpr std::size_t kMaxGameSettingsNameBytes = 64;
inline constexpr std::size_t kMaxGameSettingsObjectNameBytes = 96;
inline constexpr std::size_t kMaxGameSettingsTextBytes = 256;

enum class NetworkGameAccess : std::uint8_t {
	Owner = 1,
	Host = 2,
	Everyone = 3,
};

const char *NetworkGameAccessName(NetworkGameAccess access);
bool ParseNetworkGameAccess(std::string_view text, NetworkGameAccess *access);

struct NetworkGameSlot {
	std::string slot;
	std::string object_name;
};

struct NetworkGameAccessRule {
	std::string slot;
	NetworkGameAccess create = NetworkGameAccess::Owner;
	NetworkGameAccess update = NetworkGameAccess::Owner;
	NetworkGameAccess remove = NetworkGameAccess::Owner;
};

// Declarative settings schema. Legacy content modes leave min=max=0; schema 2
// settings always declare a real range. Text settings use max_text_bytes.
struct NetworkGameSettingSchema {
	std::string name;
	std::uint8_t type = 1; // 1 int, 2 bool, 3 text
	std::int64_t min_value = 0;
	std::int64_t max_value = 0;
	std::uint16_t max_text_bytes = 256;
};

struct NetworkGameSettingValue {
	std::string name;
	std::uint8_t type = 1;
	std::int64_t int_value = 0;
	std::string text_value;
};

// Aggregate hashes of the enabled mod set, from 08-multiplayer.md, 8.6. They
// are gates for join; zero means "no mod set" and is only used by local tests.
struct NetworkGameSettingsHashes {
	std::uint64_t mod_schema_hash = 0;
	std::uint64_t behavior_hash = 0;
};

struct NetworkGameSettings {
	std::string mode_name;
	std::uint16_t mode_version = 1;
	std::vector<NetworkGameSlot> slots;
	std::vector<NetworkGameAccessRule> access;
	NetworkGameAccess default_access = NetworkGameAccess::Owner;
	std::vector<NetworkGameSettingSchema> settings_schema;
	std::vector<NetworkGameSettingValue> settings_values;
	std::uint64_t mod_schema_hash = 0;
	std::uint64_t behavior_hash = 0;
	// Derived from the normalized payload. It is not serialized; both peers
	// recompute it, and it remains useful in logs and tests.
	std::uint64_t rules_hash = 0;
};

void FinalizeNetworkGameSettings(NetworkGameSettings *settings);
std::uint64_t ComputeNetworkGameSettingsHash(const NetworkGameSettings &settings);

// Checks limits, ordering-independent duplicates, access references and
// setting values against the declared schema. The input does not have to be
// sorted or finalized.
bool ValidateNetworkGameSettings(const NetworkGameSettings &settings, std::string *error = nullptr);

std::vector<std::uint8_t> SerializeNetworkGameSettings(const NetworkGameSettings &settings);
bool ParseNetworkGameSettings(
	const std::uint8_t *data,
	std::size_t size,
	NetworkGameSettings *settings,
	std::string *error = nullptr
);

bool SameNetworkGameSettings(const NetworkGameSettings &a, const NetworkGameSettings &b);

// Human-readable first difference between two normalized settings, naming the
// mode, slot, object type or setting that differs. Empty when both are equal.
std::string DescribeNetworkGameSettingsDifference(
	const NetworkGameSettings &expected,
	const NetworkGameSettings &actual
);

enum class NetworkGameOperation : std::uint8_t {
	Create = 1,
	Update = 2,
	Delete = 3,
};

// Resolves the active mode's `slots`/`access`/`default_access` policy for an
// object type and caller. A type not declared in any slot uses default_access
// (side mods). `is_owner` is only consulted for owner access on update/delete.
bool NetworkGameSettingsAllows(
	const NetworkGameSettings &settings,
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
// mod game settings.
struct NetworkGameSettingsSource {
	int game_type = -1;
	int initial_cash = 0;
	int artefacts_using = 0;
	int in_escave_time = 0;
	int color = 0;
	std::int64_t mode_values[5] = {};
};

NetworkGameSettings BuildNetworkGameSettings(
	const NetworkGameSettingsSource &source,
	const NetworkGameSettingsHashes &hashes = {}
);

// Builds a typed settings for a game mode from its schema defaults and
// optional caller overrides. Overrides must match a declared setting name and
// type. Returns a settings object with an empty mode_name on error.
NetworkGameSettings BuildNetworkGameSettings(
	const script::GameModeDefinition &mode,
	const std::vector<NetworkGameSettingValue> &overrides,
	const NetworkGameSettingsHashes &hashes = {},
	std::string *error = nullptr
);

} // namespace vangers::network

#endif // VANGERS_NETWORK_GAME_SETTINGS_H
