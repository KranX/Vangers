#ifndef VANGERS_NETWORK_ENTITY_H
#define VANGERS_NETWORK_ENTITY_H

#include "network_game_config.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::network {

inline constexpr const char *kEntityCapability = "VANGERS-ENTITIES/3";
inline constexpr std::size_t kMaxEntityTypes = 256;
inline constexpr std::size_t kMaxEntityFields = 64;
inline constexpr std::size_t kMaxEntityTypeNameBytes = 96;
inline constexpr std::size_t kMaxEntityFieldNameBytes = 96;
inline constexpr std::size_t kMaxEntityFieldTextBytes = 256;
inline constexpr std::size_t kMaxEntitySchemaFields = 64;
inline constexpr std::size_t kMaxEntitySchemaTextBytes = 256;
// The protocol frame length is a signed 16-bit value on both sides.
inline constexpr std::size_t kMaxEntityTypeRegistryBytes = 32767;

enum class NetworkEntityFieldType : std::uint8_t {
	Int = 1,
	Bool = 2,
	Text = 3,
};

const char *NetworkEntityFieldTypeName(NetworkEntityFieldType type);
bool ParseNetworkEntityFieldType(std::string_view text, NetworkEntityFieldType *type);

// Declarative state field of a sealed entity type. The server validates
// create/update state against this schema; it does not interpret the values.
struct NetworkEntityFieldSchema {
	std::string name;
	NetworkEntityFieldType type = NetworkEntityFieldType::Int;
	// Inclusive range for Int fields.
	std::int64_t min_value = 0;
	std::int64_t max_value = 0;
	// Maximum UTF-8 byte length for Text fields.
	std::uint16_t max_text_bytes = static_cast<std::uint16_t>(kMaxEntitySchemaTextBytes);
	bool required = false;
	// Opaque fields keep their wire type but their value is not range or
	// length checked by the relay.
	bool opaque = false;
};

struct NetworkEntityId {
	std::uint32_t index = 0;
	std::uint16_t generation = 0;

	std::uint64_t ToU64() const {
		return (static_cast<std::uint64_t>(generation) << 32) | index;
	}
	static NetworkEntityId FromU64(std::uint64_t value) {
		return NetworkEntityId{
			static_cast<std::uint32_t>(value & 0xffffffffu),
			static_cast<std::uint16_t>(value >> 32)
		};
	}
};

struct NetworkEntityType {
	std::string name;
	std::uint16_t version = 1;
	std::uint8_t flags = 0;
	// Hash of the gameplay/rendering definition of the type (model, behaviour,
	// sensors, engine parameters, ...). Name/version alone cannot prove that
	// two clients loaded the same content.
	std::uint64_t content_hash = 0;
	// Sealed state schema. Empty means the type keeps the legacy untyped state
	// limits; a non-empty schema makes relay validation strict.
	std::vector<NetworkEntityFieldSchema> state_schema;
};

struct NetworkEntityTypeRegistry {
	std::vector<NetworkEntityType> types;
};

void SealNetworkEntityTypes(NetworkEntityTypeRegistry *registry);
std::uint64_t ComputeNetworkEntityTypesHash(const NetworkEntityTypeRegistry &registry);
bool SameNetworkEntityTypes(
	const NetworkEntityTypeRegistry &a,
	const NetworkEntityTypeRegistry &b
);
std::uint16_t NetworkEntityTypeSymbol(
	const NetworkEntityTypeRegistry &registry,
	const std::string &name
);

// Validates entity state against a sealed type schema. Mirrors the relay rules
// so the owning client can catch malformed state before creating or updating a
// record. Types without a schema accept any generically valid state.
bool ValidateNetworkEntityState(
	const NetworkEntityType &type,
	const std::vector<NetworkGameConfigField> &state,
	std::string *error = nullptr
);

struct NetworkEntityTypeAck {
	std::uint8_t status = 0;
	std::uint16_t count = 0;
	std::uint64_t hash = 0;
};

struct NetworkEntityCreateRequest {
	std::uint32_t client_seq = 0;
	std::uint16_t type_symbol = 0;
	std::uint16_t type_version = 1;
	std::uint16_t world = 0;
	std::int32_t x = 0;
	std::int32_t y = 0;
	std::int16_t radius = 0;
	std::vector<NetworkGameConfigField> state;
};

struct NetworkEntityUpdateRequest {
	NetworkEntityId id;
	std::uint32_t revision = 0;
	std::int32_t x = 0;
	std::int32_t y = 0;
	std::int16_t radius = 0;
	std::vector<NetworkGameConfigField> state;
};

struct NetworkEntityDeleteRequest {
	NetworkEntityId id;
};

struct NetworkEntityRecord {
	NetworkEntityId id;
	std::uint16_t type_symbol = 0;
	std::uint16_t type_version = 1;
	std::uint8_t owner = 0;
	std::uint16_t world = 0;
	std::int32_t x = 0;
	std::int32_t y = 0;
	std::int16_t radius = 0;
	std::uint32_t revision = 0;
	std::vector<NetworkGameConfigField> state;
};

std::vector<std::uint8_t> SerializeNetworkEntityTypes(
	const NetworkEntityTypeRegistry &registry
);
bool ParseNetworkEntityTypes(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityTypeRegistry *registry,
	std::string *error = nullptr
);

std::vector<std::uint8_t> SerializeNetworkEntityTypeAck(const NetworkEntityTypeAck &ack);
bool ParseNetworkEntityTypeAck(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityTypeAck *ack,
	std::string *error = nullptr
);

std::vector<std::uint8_t> SerializeNetworkEntityCreate(
	const NetworkEntityCreateRequest &request
);
bool ParseNetworkEntityCreate(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityCreateRequest *request,
	std::string *error = nullptr
);

std::vector<std::uint8_t> SerializeNetworkEntityUpdate(
	const NetworkEntityUpdateRequest &request
);
bool ParseNetworkEntityUpdate(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityUpdateRequest *request,
	std::string *error = nullptr
);

std::vector<std::uint8_t> SerializeNetworkEntityDelete(
	const NetworkEntityDeleteRequest &request
);
bool ParseNetworkEntityDelete(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityDeleteRequest *request,
	std::string *error = nullptr
);

std::vector<std::uint8_t> SerializeNetworkEntityRecord(const NetworkEntityRecord &record);
bool ParseNetworkEntityRecord(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityRecord *record,
	std::string *error = nullptr
);

} // namespace vangers::network

#endif // VANGERS_NETWORK_ENTITY_H
