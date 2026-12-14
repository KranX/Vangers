#ifndef VANGERS_NETWORK_OBJECT_H
#define VANGERS_NETWORK_OBJECT_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vangers::network {

// VANGERS-OBJECTS/4. The logical record is documented in
// docs/spec/mod-api/06-objects.md and 08-multiplayer.md, 8.4.
inline constexpr const char *kObjectCapability = "VANGERS-OBJECTS/4";
inline constexpr std::size_t kMaxObjectTypes = 256;
inline constexpr std::size_t kMaxObjectFields = 64;
inline constexpr std::size_t kMaxObjectTypeNameBytes = 96;
inline constexpr std::size_t kMaxObjectFieldNameBytes = 96;
inline constexpr std::size_t kMaxObjectFieldTextBytes = 256;
inline constexpr std::size_t kMaxObjectSchemaFields = 64;
inline constexpr std::size_t kMaxObjectSchemaTextBytes = 256;
// The protocol frame length is a signed 16-bit value on both sides.
inline constexpr std::size_t kMaxObjectTypeRegistryBytes = 32767;

enum class NetworkObjectPropertyType : std::uint8_t {
	Int = 1,
	Bool = 2,
	Text = 3,
};

const char *NetworkObjectPropertyTypeName(NetworkObjectPropertyType type);
bool ParseNetworkObjectPropertyType(std::string_view text, NetworkObjectPropertyType *type);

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
	std::uint16_t max_text_bytes = static_cast<std::uint16_t>(kMaxObjectSchemaTextBytes);
	bool required = false;
	// Opaque properties keep their wire type but their value is not range or
	// length checked by the relay.
	bool opaque = false;
};

// One typed property value carried by a replicated object.
struct NetworkObjectProperty {
	std::string name;
	std::uint8_t type = 1; // 1 int, 2 bool, 3 text
	std::int64_t int_value = 0;
	std::string text_value;
};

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

struct NetworkObjectTypeRegistry {
	std::vector<NetworkObjectType> types;
};

void SealNetworkObjectTypes(NetworkObjectTypeRegistry *registry);

std::uint64_t ComputeNetworkObjectTypeContentHash(const NetworkObjectType &type);
std::uint64_t ComputeNetworkObjectTypesHash(const NetworkObjectTypeRegistry &registry);
bool SameNetworkObjectTypes(
	const NetworkObjectTypeRegistry &a,
	const NetworkObjectTypeRegistry &b
);
std::uint16_t NetworkObjectTypeSymbol(
	const NetworkObjectTypeRegistry &registry,
	const std::string &name
);

// Validates object properties against a sealed type schema. Mirrors the relay
// rules so the owning client can catch malformed values before creating or
// updating a record. Types without a schema accept any generically valid
// property list.
bool ValidateNetworkObjectProperties(
	const NetworkObjectType &type,
	const std::vector<NetworkObjectProperty> &properties,
	std::string *error = nullptr
);

struct NetworkObjectTypeAck {
	std::uint8_t status = 0;
	std::uint16_t count = 0;
	std::uint64_t hash = 0;
};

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

struct NetworkObjectDeleteRequest {
	NetworkObjectId id;
};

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
	// Transport metadata for OBJECT_CREATED. Not serialized inside ObjectRecord;
	// zero for snapshots and updates.
	std::uint32_t client_seq = 0;
};

// Server rejection of a create/update/delete intent. `client_seq` identifies
// the create; updates and deletes use `object_id`.
struct NetworkObjectRejected {
	std::uint8_t operation = 1; // 1 create, 2 update, 3 delete
	std::uint32_t client_seq = 0;
	std::uint64_t object_id = 0;
	std::string code;
	std::string message;
};

std::vector<std::uint8_t> SerializeNetworkObjectTypes(
	const NetworkObjectTypeRegistry &registry
);
bool ParseNetworkObjectTypes(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectTypeRegistry *registry,
	std::string *error = nullptr
);

std::vector<std::uint8_t> SerializeNetworkObjectTypeAck(const NetworkObjectTypeAck &ack);
bool ParseNetworkObjectTypeAck(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectTypeAck *ack,
	std::string *error = nullptr
);

std::vector<std::uint8_t> SerializeNetworkObjectCreate(
	const NetworkObjectCreateRequest &request
);
bool ParseNetworkObjectCreate(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectCreateRequest *request,
	std::string *error = nullptr
);

std::vector<std::uint8_t> SerializeNetworkObjectUpdate(
	const NetworkObjectUpdateRequest &request
);
bool ParseNetworkObjectUpdate(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectUpdateRequest *request,
	std::string *error = nullptr
);

std::vector<std::uint8_t> SerializeNetworkObjectDelete(
	const NetworkObjectDeleteRequest &request
);
bool ParseNetworkObjectDelete(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectDeleteRequest *request,
	std::string *error = nullptr
);

std::vector<std::uint8_t> SerializeNetworkObjectRecord(const NetworkObjectRecord &record);
bool ParseNetworkObjectRecord(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectRecord *record,
	std::string *error = nullptr
);

// OBJECT_CREATED payload in VANGERS-OBJECTS/4: u32 client_seq followed by the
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

#endif // VANGERS_NETWORK_OBJECT_H
