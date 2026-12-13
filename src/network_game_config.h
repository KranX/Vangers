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

inline constexpr std::uint16_t kGameConfigVersion = 1;
inline constexpr std::size_t kMaxGameConfigFields = 64;
inline constexpr std::size_t kMaxGameConfigNameBytes = 64;
inline constexpr std::size_t kMaxGameConfigTextBytes = 256;

struct NetworkGameConfigField {
	std::string name;
	std::uint8_t type = 1; // 1 int, 2 bool, 3 text
	std::int64_t int_value = 0;
	std::string text_value;
};

struct NetworkGameConfig {
	std::string mode_name;
	std::uint16_t mode_version = 1;
	std::uint64_t rng_seed = 0;
	std::uint64_t rules_hash = 0;
	std::vector<NetworkGameConfigField> fields;
};

void FinalizeNetworkGameConfig(NetworkGameConfig *config);
std::uint64_t ComputeNetworkGameConfigHash(const NetworkGameConfig &config);

std::vector<std::uint8_t> SerializeNetworkGameConfig(const NetworkGameConfig &config);
bool ParseNetworkGameConfig(
	const std::uint8_t *data,
	std::size_t size,
	NetworkGameConfig *config,
	std::string *error = nullptr
);

bool SameNetworkGameConfig(const NetworkGameConfig &a, const NetworkGameConfig &b);

// Legacy protocol-6 adapter. This is the only producer until a mod can declare
// its own mode schema on the wire. `mode_values` is interpreted by game_type:
// VanWar [nascency, team_mode, world_access, max_kills, max_time],
// Mechosoma [world, product1, product2, one_at_a_time, team_mode],
// Passembloss [checkpoints_number, random_escave], Mustodont [name, team_mode].
struct NetworkGameConfigSource {
	std::uint32_t initial_rnd = 0;
	int game_type = -1;
	int initial_cash = 0;
	int artefacts_using = 0;
	int in_escave_time = 0;
	int color = 0;
	std::int64_t mode_values[5] = {};
};

NetworkGameConfig BuildNetworkGameConfig(const NetworkGameConfigSource &source);

// Reserved field that carries the mod mode schema hash. Clients rebuild the
// configuration from their local schema and the server values; a missing,
// extra or differently typed field changes the hash and rejects the join.
inline constexpr const char kGameModeSchemaHashField[] = "mode_schema_hash";
// Reserved fields that carry the declarative authority policy. Each role gets
// create/update/delete values, so the relay can enforce the policy without
// interpreting the mode. Role names cannot collide with mod fields because mod
// field names are identifiers without dots.
inline constexpr const char kAuthorityField[] = "authority";
inline constexpr const char kAuthorityRoleField[] = "authority.role_field";
inline constexpr const char kAuthorityRolePrefix[] = "authority.";
inline constexpr const char kAuthorityCreateSuffix[] = ".create";
inline constexpr const char kAuthorityUpdateSuffix[] = ".update";
inline constexpr const char kAuthorityDeleteSuffix[] = ".delete";

bool IsReservedNetworkGameConfigField(std::string_view name);

// Builds a typed configuration for a mod-defined mode from its schema defaults
// and optional caller overrides. Overrides must match a declared field name and
// type. Returns a config with an empty mode_name on error.
NetworkGameConfig BuildNetworkGameConfig(
	const script::GameModeDefinition &mode,
	std::uint64_t rng_seed,
	const std::vector<NetworkGameConfigField> &overrides,
	std::string *error = nullptr
);

} // namespace vangers::network

#endif // VANGERS_NETWORK_GAME_CONFIG_H
