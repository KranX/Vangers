#ifndef VANGERS_NETWORK_ENTITY_H
#define VANGERS_NETWORK_ENTITY_H

#include "network_game_config.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::network {

// VANGERS-OBJECTS/4. The logical record is documented in
// docs/spec/mod-api/06-objects.md and 08-multiplayer.md, 8.4.
inline constexpr const char *kObjectCapability = "VANGERS-OBJECTS/4";
inline constexpr const char *kEntityCapability = kObjectCapability;
inline constexpr std::size_t kMaxEntityTypes = 256;
inline constexpr std::size_t kMaxEntityFields = 64;
inline constexpr std::size_t kMaxEntityTypeNameBytes = 96;
inline constexpr std::size_t kMaxEntityFieldNameBytes = 96;
inline constexpr std::size_t kMaxEntityFieldTextBytes = 256;
inline constexpr std::size_t kMaxEntitySchemaFields = 64;
inline constexpr std::size_t kMaxEntitySchemaTextBytes = 256;
// The protocol frame length is a signed 16-bit value on both sides.
inline constexpr std::size_t kMaxEntityTypeRegistryBytes = 32767;

enum class NetworkObjectPropertyType : std::uint8_t {
	Int = 1,
	Bool = 2,
	Text = 3,
};

using NetworkEntityFieldType = NetworkObjectPropertyType;

const char *NetworkObjectPropertyTypeName(NetworkObjectPropertyType type);
bool ParseNetworkObjectPropertyType(std::string_view text, NetworkObjectPropertyType *type);

inline const char *NetworkEntityFieldTypeName(NetworkEntityFieldType type) {
	return NetworkObjectPropertyTypeName(type);
}
inline bool ParseNetworkEntityFieldType(
	std::string_view text,
	NetworkEntityFieldType *type
) {
	return ParseNetworkObjectPropertyType(text, type);
}

enum class NetworkObjectVisibility : std::uint8_t {
	SameWorld = 1,
	Owner = 2,
	Team = 3,
	Everyone = 4,
};

const char *NetworkObjectVisibilityName(NetworkObjectVisibility visibility);
bool ParseNetworkObjectVisibility(
	std::string_view text,
	NetworkObjectVisibility *visibility
);

// Declarative property of a sealed object type. The server validates
// create/update properties against this schema; it does not interpret values.
struct NetworkObjectPropertySchema {
	std::string name;
	NetworkObjectPropertyType type = NetworkObjectPropertyType::Int;
	// Inclusive range for Int properties; absent on the wire for other types.
	std::int64_t min_value = 0;
	std::int64_t max_value = 0;
	// Maximum UTF-8 byte length for Text properties.
	std::uint16_t max_text_bytes = static_cast<std::uint16_t>(kMaxEntitySchemaTextBytes);
	bool required = false;
	// Opaque properties keep their wire type but their value is not range or
	// length checked by the relay.
	bool opaque = false;
};

using NetworkEntityFieldSchema = NetworkObjectPropertySchema;

// One typed property value carried by a replicated object. The type is the
// shared game-config field type until P3 renames the remaining value structs.
using NetworkObjectProperty = NetworkGameConfigField;

struct NetworkObjectId {
	std::uint32_t index = 0;
	std::uint16_t generation = 0;

	std::uint64_t ToU64() const {
		return (static_cast<std::uint64_t>(generation) << 32) | index;
	}
	static NetworkObjectId FromU64(std::uint64_t value) {
		return NetworkObjectId{
			static_cast<std::uint32_t>(value & 0xffffffffu),
			static_cast<std::uint16_t>(value >> 32)
		};
	}
};

using NetworkEntityId = NetworkObjectId;

struct NetworkObjectType {
	std::string name;
	std::uint16_t version = 1;
	NetworkObjectVisibility visible_to = NetworkObjectVisibility::SameWorld;
	// Team id 0..255, or -1 for nil.
	int team = -1;
	// FNV-1a over the normalized ObjectTypeRecord without this field.
	std::uint64_t content_hash = 0;
	std::vector<NetworkObjectPropertySchema> properties;
};

using NetworkEntityType = NetworkObjectType;

struct NetworkObjectTypeRegistry {
	std::vector<NetworkObjectType> types;
};

using NetworkEntityTypeRegistry = NetworkObjectTypeRegistry;

void SealNetworkObjectTypes(NetworkObjectTypeRegistry *registry);
inline void SealNetworkEntityTypes(NetworkEntityTypeRegistry *registry) {
	SealNetworkObjectTypes(registry);
}

std::uint64_t ComputeNetworkObjectTypeContentHash(const NetworkObjectType &type);
std::uint64_t ComputeNetworkObjectTypesHash(const NetworkObjectTypeRegistry &registry);
inline std::uint64_t ComputeNetworkEntityTypesHash(
	const NetworkEntityTypeRegistry &registry
) {
	return ComputeNetworkObjectTypesHash(registry);
}
bool SameNetworkObjectTypes(
	const NetworkObjectTypeRegistry &a,
	const NetworkObjectTypeRegistry &b
);
inline bool SameNetworkEntityTypes(
	const NetworkEntityTypeRegistry &a,
	const NetworkEntityTypeRegistry &b
) {
	return SameNetworkObjectTypes(a, b);
}
std::uint16_t NetworkObjectTypeSymbol(
	const NetworkObjectTypeRegistry &registry,
	const std::string &name
);
inline std::uint16_t NetworkEntityTypeSymbol(
	const NetworkEntityTypeRegistry &registry,
	const std::string &name
) {
	return NetworkObjectTypeSymbol(registry, name);
}

// Validates object properties against a sealed type schema. Mirrors the relay
// rules so the owning client can catch malformed values before creating or
// updating a record. Types without a schema accept any generically valid
// property list.
bool ValidateNetworkObjectProperties(
	const NetworkObjectType &type,
	const std::vector<NetworkObjectProperty> &properties,
	std::string *error = nullptr
);
inline bool ValidateNetworkEntityState(
	const NetworkEntityType &type,
	const std::vector<NetworkObjectProperty> &properties,
	std::string *error = nullptr
) {
	return ValidateNetworkObjectProperties(type, properties, error);
}

struct NetworkObjectTypeAck {
	std::uint8_t status = 0;
	std::uint16_t count = 0;
	std::uint64_t hash = 0;
};

using NetworkEntityTypeAck = NetworkObjectTypeAck;

struct NetworkObjectCreateRequest {
	std::uint32_t client_seq = 0;
	std::uint16_t type_symbol = 0;
	std::uint16_t type_version = 1;
	std::uint16_t world = 0;
	std::int32_t x = 0;
	std::int32_t y = 0;
	std::int16_t radius = 0;
	NetworkObjectVisibility visible_to = NetworkObjectVisibility::SameWorld;
	// Team id 0..255, or -1 for nil.
	int team = -1;
	std::vector<NetworkObjectProperty> properties;
};

using NetworkEntityCreateRequest = NetworkObjectCreateRequest;

struct NetworkObjectUpdateRequest {
	NetworkObjectId id;
	std::uint32_t revision = 0;
	std::int32_t x = 0;
	std::int32_t y = 0;
	std::int16_t radius = 0;
	NetworkObjectVisibility visible_to = NetworkObjectVisibility::SameWorld;
	int team = -1;
	std::vector<NetworkObjectProperty> properties;
};

using NetworkEntityUpdateRequest = NetworkObjectUpdateRequest;

struct NetworkObjectDeleteRequest {
	NetworkObjectId id;
};

using NetworkEntityDeleteRequest = NetworkObjectDeleteRequest;

struct NetworkObjectRecord {
	NetworkObjectId id;
	std::uint16_t type_symbol = 0;
	std::uint16_t type_version = 1;
	std::uint8_t owner = 0;
	std::uint16_t world = 0;
	std::int32_t x = 0;
	std::int32_t y = 0;
	std::int16_t radius = 0;
	std::uint32_t revision = 0;
	NetworkObjectVisibility visible_to = NetworkObjectVisibility::SameWorld;
	int team = -1;
	std::vector<NetworkObjectProperty> properties;
	// Transport metadata for ENTITY_CREATED. Not serialized inside ObjectRecord;
	// zero for snapshots and updates.
	std::uint32_t client_seq = 0;
};

using NetworkEntityRecord = NetworkObjectRecord;

// Server rejection of a create/update/delete intent. `client_seq` identifies
// the create; updates and deletes use `object_id`.
struct NetworkObjectRejected {
	std::uint8_t operation = 1; // 1 create, 2 update, 3 delete
	std::uint32_t client_seq = 0;
	std::uint64_t object_id = 0;
	std::string code;
	std::string message;
};

using NetworkEntityRejected = NetworkObjectRejected;

std::vector<std::uint8_t> SerializeNetworkObjectTypes(
	const NetworkObjectTypeRegistry &registry
);
bool ParseNetworkObjectTypes(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectTypeRegistry *registry,
	std::string *error = nullptr
);
inline std::vector<std::uint8_t> SerializeNetworkEntityTypes(
	const NetworkEntityTypeRegistry &registry
) {
	return SerializeNetworkObjectTypes(registry);
}
inline bool ParseNetworkEntityTypes(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityTypeRegistry *registry,
	std::string *error = nullptr
) {
	return ParseNetworkObjectTypes(data, size, registry, error);
}

std::vector<std::uint8_t> SerializeNetworkObjectTypeAck(const NetworkObjectTypeAck &ack);
bool ParseNetworkObjectTypeAck(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectTypeAck *ack,
	std::string *error = nullptr
);
inline std::vector<std::uint8_t> SerializeNetworkEntityTypeAck(
	const NetworkEntityTypeAck &ack
) {
	return SerializeNetworkObjectTypeAck(ack);
}
inline bool ParseNetworkEntityTypeAck(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityTypeAck *ack,
	std::string *error = nullptr
) {
	return ParseNetworkObjectTypeAck(data, size, ack, error);
}

std::vector<std::uint8_t> SerializeNetworkObjectCreate(
	const NetworkObjectCreateRequest &request
);
bool ParseNetworkObjectCreate(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectCreateRequest *request,
	std::string *error = nullptr
);
inline std::vector<std::uint8_t> SerializeNetworkEntityCreate(
	const NetworkEntityCreateRequest &request
) {
	return SerializeNetworkObjectCreate(request);
}
inline bool ParseNetworkEntityCreate(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityCreateRequest *request,
	std::string *error = nullptr
) {
	return ParseNetworkObjectCreate(data, size, request, error);
}

std::vector<std::uint8_t> SerializeNetworkObjectUpdate(
	const NetworkObjectUpdateRequest &request
);
bool ParseNetworkObjectUpdate(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectUpdateRequest *request,
	std::string *error = nullptr
);
inline std::vector<std::uint8_t> SerializeNetworkEntityUpdate(
	const NetworkEntityUpdateRequest &request
) {
	return SerializeNetworkObjectUpdate(request);
}
inline bool ParseNetworkEntityUpdate(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityUpdateRequest *request,
	std::string *error = nullptr
) {
	return ParseNetworkObjectUpdate(data, size, request, error);
}

std::vector<std::uint8_t> SerializeNetworkObjectDelete(
	const NetworkObjectDeleteRequest &request
);
bool ParseNetworkObjectDelete(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectDeleteRequest *request,
	std::string *error = nullptr
);
inline std::vector<std::uint8_t> SerializeNetworkEntityDelete(
	const NetworkEntityDeleteRequest &request
) {
	return SerializeNetworkObjectDelete(request);
}
inline bool ParseNetworkEntityDelete(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityDeleteRequest *request,
	std::string *error = nullptr
) {
	return ParseNetworkObjectDelete(data, size, request, error);
}

std::vector<std::uint8_t> SerializeNetworkObjectRecord(const NetworkObjectRecord &record);
bool ParseNetworkObjectRecord(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectRecord *record,
	std::string *error = nullptr
);

// ENTITY_CREATED payload in VANGERS-OBJECTS/4: u32 client_seq followed by the
// full ObjectRecord. The client correlates the server-assigned object id with
// the pending ObjectCreation.
std::vector<std::uint8_t> SerializeNetworkObjectCreated(
	std::uint32_t client_seq,
	const NetworkObjectRecord &record
);
bool ParseNetworkObjectCreated(
	const std::uint8_t *data,
	std::size_t size,
	std::uint32_t *client_seq,
	NetworkObjectRecord *record,
	std::string *error = nullptr
);
inline std::vector<std::uint8_t> SerializeNetworkEntityRecord(
	const NetworkEntityRecord &record
) {
	return SerializeNetworkObjectRecord(record);
}
inline bool ParseNetworkEntityRecord(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityRecord *record,
	std::string *error = nullptr
) {
	return ParseNetworkObjectRecord(data, size, record, error);
}

std::vector<std::uint8_t> SerializeNetworkObjectRejected(
	const NetworkObjectRejected &rejection
);
bool ParseNetworkObjectRejected(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectRejected *rejection,
	std::string *error = nullptr
);

} // namespace vangers::network

#endif // VANGERS_NETWORK_ENTITY_H
