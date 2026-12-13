#include "network_entity.h"

#include <algorithm>
#include <set>
#include <string_view>

namespace vangers::network {

namespace {

constexpr std::uint64_t kFnvOffset = 0xcbf29ce484222325ull;
constexpr std::uint64_t kFnvPrime = 0x100000001b3ull;

void HashBytes(std::uint64_t *hash, const std::uint8_t *data, std::size_t size) {
	for (std::size_t i = 0; i < size; ++i) {
		*hash ^= static_cast<std::uint64_t>(data[i]);
		*hash *= kFnvPrime;
	}
}

void HashU8(std::uint64_t *hash, std::uint8_t value) {
	HashBytes(hash, &value, 1);
}

void HashU16(std::uint64_t *hash, std::uint16_t value) {
	const std::uint8_t bytes[2] = {
		static_cast<std::uint8_t>(value & 0xff),
		static_cast<std::uint8_t>((value >> 8) & 0xff),
	};
	HashBytes(hash, bytes, sizeof(bytes));
}

void HashU64(std::uint64_t *hash, std::uint64_t value) {
	std::uint8_t bytes[8];
	for (int i = 0; i < 8; ++i) {
		bytes[i] = static_cast<std::uint8_t>((value >> (i * 8)) & 0xff);
	}
	HashBytes(hash, bytes, sizeof(bytes));
}

void HashString(std::uint64_t *hash, const std::string &value) {
	HashU16(hash, static_cast<std::uint16_t>(value.size()));
	HashBytes(
		hash,
		reinterpret_cast<const std::uint8_t *>(value.data()),
		value.size()
	);
}

std::uint8_t SchemaFlags(const NetworkEntityFieldSchema &field) {
	return static_cast<std::uint8_t>(
		(field.required ? 0x01 : 0x00) | (field.opaque ? 0x02 : 0x00)
	);
}

void HashSchema(
	std::uint64_t *hash,
	const std::vector<NetworkEntityFieldSchema> &schema
) {
	HashU16(hash, static_cast<std::uint16_t>(schema.size()));
	for (const NetworkEntityFieldSchema &field : schema) {
		HashString(hash, field.name);
		HashU8(hash, static_cast<std::uint8_t>(field.type));
		HashU64(hash, static_cast<std::uint64_t>(field.min_value));
		HashU64(hash, static_cast<std::uint64_t>(field.max_value));
		HashU16(hash, field.max_text_bytes);
		HashU8(hash, SchemaFlags(field));
	}
}

bool ValidSchemaField(const NetworkEntityFieldSchema &field) {
	if (field.name.empty() || field.name.size() > kMaxEntityFieldNameBytes ||
		field.name.find('\0') != std::string::npos) {
		return false;
	}
	if (field.type != NetworkEntityFieldType::Int &&
		field.type != NetworkEntityFieldType::Bool &&
		field.type != NetworkEntityFieldType::Text) {
		return false;
	}
	if (field.max_text_bytes < 1 ||
		field.max_text_bytes > static_cast<std::uint16_t>(kMaxEntitySchemaTextBytes)) {
		return false;
	}
	return field.min_value <= field.max_value;
}

bool ValidSchema(const std::vector<NetworkEntityFieldSchema> &schema) {
	if (schema.size() > kMaxEntitySchemaFields) {
		return false;
	}
	std::set<std::string> names;
	for (const NetworkEntityFieldSchema &field : schema) {
		if (!ValidSchemaField(field) || !names.insert(field.name).second) {
			return false;
		}
	}
	return true;
}

bool SameSchema(
	const std::vector<NetworkEntityFieldSchema> &a,
	const std::vector<NetworkEntityFieldSchema> &b
) {
	if (a.size() != b.size()) {
		return false;
	}
	for (std::size_t i = 0; i < a.size(); ++i) {
		const NetworkEntityFieldSchema &left = a[i];
		const NetworkEntityFieldSchema &right = b[i];
		if (left.name != right.name || left.type != right.type ||
			left.min_value != right.min_value || left.max_value != right.max_value ||
			left.max_text_bytes != right.max_text_bytes ||
			left.required != right.required || left.opaque != right.opaque) {
			return false;
		}
	}
	return true;
}

void AppendU8(std::vector<std::uint8_t> *out, std::uint8_t value) {
	out->push_back(value);
}

void AppendU16(std::vector<std::uint8_t> *out, std::uint16_t value) {
	out->push_back(static_cast<std::uint8_t>(value & 0xff));
	out->push_back(static_cast<std::uint8_t>((value >> 8) & 0xff));
}

void AppendU32(std::vector<std::uint8_t> *out, std::uint32_t value) {
	for (int i = 0; i < 4; ++i) {
		out->push_back(static_cast<std::uint8_t>((value >> (i * 8)) & 0xff));
	}
}

void AppendU64(std::vector<std::uint8_t> *out, std::uint64_t value) {
	for (int i = 0; i < 8; ++i) {
		out->push_back(static_cast<std::uint8_t>((value >> (i * 8)) & 0xff));
	}
}

void AppendString(std::vector<std::uint8_t> *out, const std::string &value) {
	AppendU16(out, static_cast<std::uint16_t>(value.size()));
	out->insert(out->end(), value.begin(), value.end());
}

void AppendFields(
	std::vector<std::uint8_t> *out,
	const std::vector<NetworkGameConfigField> &fields
) {
	AppendU16(out, static_cast<std::uint16_t>(fields.size()));
	for (const NetworkGameConfigField &field : fields) {
		AppendString(out, field.name);
		AppendU8(out, field.type);
		AppendU64(out, static_cast<std::uint64_t>(field.int_value));
		AppendString(out, field.text_value);
	}
}

void AppendSchema(
	std::vector<std::uint8_t> *out,
	const std::vector<NetworkEntityFieldSchema> &schema
) {
	AppendU16(out, static_cast<std::uint16_t>(schema.size()));
	for (const NetworkEntityFieldSchema &field : schema) {
		AppendString(out, field.name);
		AppendU8(out, static_cast<std::uint8_t>(field.type));
		AppendU64(out, static_cast<std::uint64_t>(field.min_value));
		AppendU64(out, static_cast<std::uint64_t>(field.max_value));
		AppendU16(out, field.max_text_bytes);
		AppendU8(out, SchemaFlags(field));
	}
}

struct Cursor {
	const std::uint8_t *data = nullptr;
	std::size_t size = 0;
	std::size_t offset = 0;

	bool ReadU8(std::uint8_t *value) {
		if (offset + 1 > size) {
			return false;
		}
		*value = data[offset++];
		return true;
	}

	bool ReadU16(std::uint16_t *value) {
		if (offset + 2 > size) {
			return false;
		}
		*value = static_cast<std::uint16_t>(data[offset]) |
				 (static_cast<std::uint16_t>(data[offset + 1]) << 8);
		offset += 2;
		return true;
	}

	bool ReadU32(std::uint32_t *value) {
		if (offset + 4 > size) {
			return false;
		}
		*value = 0;
		for (int i = 0; i < 4; ++i) {
			*value |= static_cast<std::uint32_t>(data[offset + i]) << (i * 8);
		}
		offset += 4;
		return true;
	}

	bool ReadU64(std::uint64_t *value) {
		if (offset + 8 > size) {
			return false;
		}
		*value = 0;
		for (int i = 0; i < 8; ++i) {
			*value |= static_cast<std::uint64_t>(data[offset + i]) << (i * 8);
		}
		offset += 8;
		return true;
	}

	bool ReadString(std::size_t max, std::string *value) {
		std::uint16_t length = 0;
		if (!ReadU16(&length) || length > max || offset + length > size) {
			return false;
		}
		value->assign(
			reinterpret_cast<const char *>(data + offset),
			length
		);
		offset += length;
		return true;
	}

	bool ReadFields(std::vector<NetworkGameConfigField> *fields) {
		std::uint16_t count = 0;
		if (!ReadU16(&count) || count > kMaxEntityFields) {
			return false;
		}
		fields->reserve(count);
		for (std::uint16_t i = 0; i < count; ++i) {
			NetworkGameConfigField field;
			std::uint64_t int_value = 0;
			if (!ReadString(kMaxEntityFieldNameBytes, &field.name) ||
				!ReadU8(&field.type) || !ReadU64(&int_value) ||
				!ReadString(kMaxEntityFieldTextBytes, &field.text_value)) {
				return false;
			}
			field.int_value = static_cast<std::int64_t>(int_value);
			fields->push_back(std::move(field));
		}
		return true;
	}

	bool ReadSchema(std::vector<NetworkEntityFieldSchema> *schema) {
		std::uint16_t count = 0;
		if (!ReadU16(&count) || count > kMaxEntitySchemaFields) {
			return false;
		}
		schema->reserve(count);
		for (std::uint16_t i = 0; i < count; ++i) {
			NetworkEntityFieldSchema field;
			std::uint8_t type = 0;
			std::uint64_t min_value = 0;
			std::uint64_t max_value = 0;
			std::uint8_t flags = 0;
			if (!ReadString(kMaxEntityFieldNameBytes, &field.name) || !ReadU8(&type) ||
				!ReadU64(&min_value) || !ReadU64(&max_value) ||
				!ReadU16(&field.max_text_bytes) || !ReadU8(&flags)) {
				return false;
			}
			field.type = static_cast<NetworkEntityFieldType>(type);
			field.min_value = static_cast<std::int64_t>(min_value);
			field.max_value = static_cast<std::int64_t>(max_value);
			field.required = (flags & 0x01) != 0;
			field.opaque = (flags & 0x02) != 0;
			if (!ValidSchemaField(field)) {
				return false;
			}
			schema->push_back(std::move(field));
		}
		return true;
	}
};

} // namespace

void SealNetworkEntityTypes(NetworkEntityTypeRegistry *registry) {
	if (registry == nullptr) {
		return;
	}
	std::sort(
		registry->types.begin(),
		registry->types.end(),
		[](const NetworkEntityType &a, const NetworkEntityType &b) {
			return a.name < b.name;
		}
	);
}

std::uint64_t ComputeNetworkEntityTypesHash(const NetworkEntityTypeRegistry &registry) {
	std::uint64_t hash = kFnvOffset;
	HashU16(&hash, static_cast<std::uint16_t>(registry.types.size()));
	for (const NetworkEntityType &type : registry.types) {
		HashString(&hash, type.name);
		HashU16(&hash, type.version);
		HashU8(&hash, type.flags);
		HashU64(&hash, type.content_hash);
		HashSchema(&hash, type.state_schema);
	}
	return hash;
}

bool SameNetworkEntityTypes(
	const NetworkEntityTypeRegistry &a,
	const NetworkEntityTypeRegistry &b
) {
	if (a.types.size() != b.types.size()) {
		return false;
	}
	for (std::size_t i = 0; i < a.types.size(); ++i) {
		if (a.types[i].name != b.types[i].name ||
			a.types[i].version != b.types[i].version ||
			a.types[i].flags != b.types[i].flags ||
			a.types[i].content_hash != b.types[i].content_hash ||
			!SameSchema(a.types[i].state_schema, b.types[i].state_schema)) {
			return false;
		}
	}
	return true;
}

std::uint16_t NetworkEntityTypeSymbol(
	const NetworkEntityTypeRegistry &registry,
	const std::string &name
) {
	for (std::size_t i = 0; i < registry.types.size(); ++i) {
		if (registry.types[i].name == name) {
			return static_cast<std::uint16_t>(i);
		}
	}

	// Content packs store the short form "mod:leaf", while the registry keeps
	// the canonical "mod:category/leaf" name. Accept the short form here so a
	// game-mode schema can name the type the same way the pack does.
	const std::size_t colon = name.find(':');
	if (colon == std::string::npos || name.find('/', colon + 1) != std::string::npos) {
		return 0xffff;
	}
	const std::string_view short_leaf(name.data() + colon + 1, name.size() - colon - 1);
	for (std::size_t i = 0; i < registry.types.size(); ++i) {
		const std::string &canonical = registry.types[i].name;
		if (canonical.compare(0, colon + 1, name, 0, colon + 1) != 0) {
			continue;
		}
		const std::string_view rest(canonical.data() + colon + 1, canonical.size() - colon - 1);
		const std::size_t slash = rest.find('/');
		if (slash != std::string_view::npos && rest.substr(slash + 1) == short_leaf) {
			return static_cast<std::uint16_t>(i);
		}
	}
	return 0xffff;
}

const char *NetworkEntityFieldTypeName(NetworkEntityFieldType type) {
	switch (type) {
	case NetworkEntityFieldType::Int:
		return "int";
	case NetworkEntityFieldType::Bool:
		return "bool";
	case NetworkEntityFieldType::Text:
		return "text";
	}
	return "int";
}

bool ParseNetworkEntityFieldType(std::string_view text, NetworkEntityFieldType *type) {
	if (type == nullptr) {
		return false;
	}
	if (text == "int") {
		*type = NetworkEntityFieldType::Int;
		return true;
	}
	if (text == "bool") {
		*type = NetworkEntityFieldType::Bool;
		return true;
	}
	if (text == "text") {
		*type = NetworkEntityFieldType::Text;
		return true;
	}
	return false;
}

bool ValidateNetworkEntityState(
	const NetworkEntityType &type,
	const std::vector<NetworkGameConfigField> &state,
	std::string *error
) {
	auto fail = [error](std::string message) {
		if (error != nullptr) {
			*error = std::move(message);
		}
		return false;
	};
	if (state.size() > kMaxEntityFields) {
		return fail("entity state has too many fields");
	}
	std::set<std::string> names;
	for (const NetworkGameConfigField &field : state) {
		if (field.name.empty() || field.name.size() > kMaxEntityFieldNameBytes ||
			field.name.find('\0') != std::string::npos) {
			return fail("entity state field name must be 1..96 bytes");
		}
		if (!names.insert(field.name).second) {
			return fail("duplicate entity state field: " + field.name);
		}
		if (field.type < 1 || field.type > 3) {
			return fail("unknown entity state field type: " + std::to_string(field.type));
		}
	}
	if (type.state_schema.empty()) {
		return true;
	}
	for (const NetworkGameConfigField &field : state) {
		const NetworkEntityFieldSchema *schema = nullptr;
		for (const NetworkEntityFieldSchema &candidate : type.state_schema) {
			if (candidate.name == field.name) {
				schema = &candidate;
				break;
			}
		}
		if (schema == nullptr) {
			return fail("entity state field is not declared by type " + type.name + ": " + field.name);
		}
		if (static_cast<NetworkEntityFieldType>(field.type) != schema->type) {
			return fail(
				"entity state field type mismatch: " + field.name + " must be " +
				NetworkEntityFieldTypeName(schema->type)
			);
		}
		if (schema->opaque) {
			continue;
		}
		if (schema->type == NetworkEntityFieldType::Int &&
			(field.int_value < schema->min_value || field.int_value > schema->max_value)) {
			return fail("entity state field is out of range: " + field.name);
		}
		if (schema->type == NetworkEntityFieldType::Text &&
			field.text_value.size() > schema->max_text_bytes) {
			return fail("entity state field text is too long: " + field.name);
		}
	}
	for (const NetworkEntityFieldSchema &schema : type.state_schema) {
		if (schema.required && names.find(schema.name) == names.end()) {
			return fail("required entity state field is missing: " + schema.name);
		}
	}
	return true;
}

std::vector<std::uint8_t> SerializeNetworkEntityTypes(
	const NetworkEntityTypeRegistry &registry
) {
	if (registry.types.size() > kMaxEntityTypes) {
		return {};
	}
	NetworkEntityTypeRegistry sorted = registry;
	SealNetworkEntityTypes(&sorted);
	std::vector<std::uint8_t> out;
	AppendU16(&out, static_cast<std::uint16_t>(sorted.types.size()));
	for (const NetworkEntityType &type : sorted.types) {
		if (type.name.size() > kMaxEntityTypeNameBytes ||
			!ValidSchema(type.state_schema)) {
			return {};
		}
		AppendString(&out, type.name);
		AppendU16(&out, type.version);
		AppendU8(&out, type.flags);
		AppendU64(&out, type.content_hash);
		AppendSchema(&out, type.state_schema);
	}
	if (out.size() > kMaxEntityTypeRegistryBytes) {
		return {};
	}
	return out;
}

bool ParseNetworkEntityTypes(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityTypeRegistry *registry,
	std::string *error
) {
	if (registry == nullptr) {
		if (error != nullptr) {
			*error = "entity type destination is null";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	std::uint16_t count = 0;
	if (!cursor.ReadU16(&count) || count > kMaxEntityTypes) {
		if (error != nullptr) {
			*error = "entity type registry header is malformed";
		}
		return false;
	}
	NetworkEntityTypeRegistry parsed;
	parsed.types.reserve(count);
	for (std::uint16_t i = 0; i < count; ++i) {
		NetworkEntityType type;
		if (!cursor.ReadString(kMaxEntityTypeNameBytes, &type.name) ||
			!cursor.ReadU16(&type.version) || !cursor.ReadU8(&type.flags) ||
			!cursor.ReadU64(&type.content_hash) || !cursor.ReadSchema(&type.state_schema)) {
			if (error != nullptr) {
				*error = "entity type entry is truncated";
			}
			return false;
		}
		if (!ValidSchema(type.state_schema)) {
			if (error != nullptr) {
				*error = "entity type state schema is invalid";
			}
			return false;
		}
		parsed.types.push_back(std::move(type));
	}
	if (cursor.offset != size) {
		if (error != nullptr) {
			*error = "entity type registry has trailing bytes";
		}
		return false;
	}
	SealNetworkEntityTypes(&parsed);
	*registry = std::move(parsed);
	return true;
}

std::vector<std::uint8_t> SerializeNetworkEntityTypeAck(const NetworkEntityTypeAck &ack) {
	std::vector<std::uint8_t> out;
	out.push_back(ack.status);
	AppendU16(&out, ack.count);
	AppendU64(&out, ack.hash);
	return out;
}

bool ParseNetworkEntityTypeAck(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityTypeAck *ack,
	std::string *error
) {
	if (ack == nullptr || data == nullptr || size != 11) {
		if (error != nullptr) {
			*error = "entity type ack has invalid size";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	NetworkEntityTypeAck parsed;
	if (!cursor.ReadU8(&parsed.status) || !cursor.ReadU16(&parsed.count) ||
		!cursor.ReadU64(&parsed.hash)) {
		if (error != nullptr) {
			*error = "entity type ack is truncated";
		}
		return false;
	}
	*ack = parsed;
	return true;
}

std::vector<std::uint8_t> SerializeNetworkEntityCreate(
	const NetworkEntityCreateRequest &request
) {
	std::vector<std::uint8_t> out;
	AppendU32(&out, request.client_seq);
	AppendU16(&out, request.type_symbol);
	AppendU16(&out, request.type_version);
	AppendU16(&out, request.world);
	AppendU32(&out, static_cast<std::uint32_t>(request.x));
	AppendU32(&out, static_cast<std::uint32_t>(request.y));
	AppendU16(&out, static_cast<std::uint16_t>(request.radius));
	AppendFields(&out, request.state);
	return out;
}

bool ParseNetworkEntityCreate(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityCreateRequest *request,
	std::string *error
) {
	if (request == nullptr) {
		if (error != nullptr) {
			*error = "entity create destination is null";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	NetworkEntityCreateRequest parsed;
	std::uint32_t x = 0;
	std::uint32_t y = 0;
	std::uint16_t radius = 0;
	if (!cursor.ReadU32(&parsed.client_seq) || !cursor.ReadU16(&parsed.type_symbol) ||
		!cursor.ReadU16(&parsed.type_version) || !cursor.ReadU16(&parsed.world) ||
		!cursor.ReadU32(&x) || !cursor.ReadU32(&y) || !cursor.ReadU16(&radius) ||
		!cursor.ReadFields(&parsed.state)) {
		if (error != nullptr) {
			*error = "entity create payload is truncated";
		}
		return false;
	}
	parsed.x = static_cast<std::int32_t>(x);
	parsed.y = static_cast<std::int32_t>(y);
	parsed.radius = static_cast<std::int16_t>(radius);
	if (cursor.offset != size) {
		if (error != nullptr) {
			*error = "entity create payload has trailing bytes";
		}
		return false;
	}
	*request = std::move(parsed);
	return true;
}

std::vector<std::uint8_t> SerializeNetworkEntityUpdate(
	const NetworkEntityUpdateRequest &request
) {
	std::vector<std::uint8_t> out;
	AppendU64(&out, request.id.ToU64());
	AppendU32(&out, request.revision);
	AppendU32(&out, static_cast<std::uint32_t>(request.x));
	AppendU32(&out, static_cast<std::uint32_t>(request.y));
	AppendU16(&out, static_cast<std::uint16_t>(request.radius));
	AppendFields(&out, request.state);
	return out;
}

bool ParseNetworkEntityUpdate(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityUpdateRequest *request,
	std::string *error
) {
	if (request == nullptr) {
		if (error != nullptr) {
			*error = "entity update destination is null";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	NetworkEntityUpdateRequest parsed;
	std::uint64_t id = 0;
	std::uint32_t x = 0;
	std::uint32_t y = 0;
	std::uint16_t radius = 0;
	if (!cursor.ReadU64(&id) || !cursor.ReadU32(&parsed.revision) ||
		!cursor.ReadU32(&x) || !cursor.ReadU32(&y) || !cursor.ReadU16(&radius) ||
		!cursor.ReadFields(&parsed.state)) {
		if (error != nullptr) {
			*error = "entity update payload is truncated";
		}
		return false;
	}
	parsed.id = NetworkEntityId::FromU64(id);
	parsed.x = static_cast<std::int32_t>(x);
	parsed.y = static_cast<std::int32_t>(y);
	parsed.radius = static_cast<std::int16_t>(radius);
	if (cursor.offset != size) {
		if (error != nullptr) {
			*error = "entity update payload has trailing bytes";
		}
		return false;
	}
	*request = std::move(parsed);
	return true;
}

std::vector<std::uint8_t> SerializeNetworkEntityDelete(
	const NetworkEntityDeleteRequest &request
) {
	std::vector<std::uint8_t> out;
	AppendU64(&out, request.id.ToU64());
	return out;
}

bool ParseNetworkEntityDelete(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityDeleteRequest *request,
	std::string *error
) {
	if (request == nullptr || data == nullptr || size != 8) {
		if (error != nullptr) {
			*error = "entity delete payload has invalid size";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	std::uint64_t id = 0;
	if (!cursor.ReadU64(&id)) {
		if (error != nullptr) {
			*error = "entity delete payload is truncated";
		}
		return false;
	}
	request->id = NetworkEntityId::FromU64(id);
	return true;
}

std::vector<std::uint8_t> SerializeNetworkEntityRecord(const NetworkEntityRecord &record) {
	std::vector<std::uint8_t> out;
	AppendU64(&out, record.id.ToU64());
	AppendU16(&out, record.type_symbol);
	AppendU16(&out, record.type_version);
	AppendU8(&out, record.owner);
	AppendU16(&out, record.world);
	AppendU32(&out, static_cast<std::uint32_t>(record.x));
	AppendU32(&out, static_cast<std::uint32_t>(record.y));
	AppendU16(&out, static_cast<std::uint16_t>(record.radius));
	AppendU32(&out, record.revision);
	AppendFields(&out, record.state);
	return out;
}

bool ParseNetworkEntityRecord(
	const std::uint8_t *data,
	std::size_t size,
	NetworkEntityRecord *record,
	std::string *error
) {
	if (record == nullptr) {
		if (error != nullptr) {
			*error = "entity record destination is null";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	NetworkEntityRecord parsed;
	std::uint64_t id = 0;
	std::uint32_t x = 0;
	std::uint32_t y = 0;
	std::uint16_t radius = 0;
	if (!cursor.ReadU64(&id) || !cursor.ReadU16(&parsed.type_symbol) ||
		!cursor.ReadU16(&parsed.type_version) || !cursor.ReadU8(&parsed.owner) ||
		!cursor.ReadU16(&parsed.world) || !cursor.ReadU32(&x) ||
		!cursor.ReadU32(&y) || !cursor.ReadU16(&radius) ||
		!cursor.ReadU32(&parsed.revision) || !cursor.ReadFields(&parsed.state)) {
		if (error != nullptr) {
			*error = "entity record payload is truncated";
		}
		return false;
	}
	parsed.id = NetworkEntityId::FromU64(id);
	parsed.x = static_cast<std::int32_t>(x);
	parsed.y = static_cast<std::int32_t>(y);
	parsed.radius = static_cast<std::int16_t>(radius);
	if (cursor.offset != size) {
		if (error != nullptr) {
			*error = "entity record payload has trailing bytes";
		}
		return false;
	}
	*record = std::move(parsed);
	return true;
}

} // namespace vangers::network
