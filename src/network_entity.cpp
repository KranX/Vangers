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

std::uint8_t SchemaFlags(const NetworkObjectPropertySchema &property) {
	return static_cast<std::uint8_t>(
		(property.required ? 0x01 : 0x00) | (property.opaque ? 0x02 : 0x00)
	);
}

bool ValidVisibility(NetworkObjectVisibility visibility) {
	return visibility == NetworkObjectVisibility::SameWorld ||
		   visibility == NetworkObjectVisibility::Owner ||
		   visibility == NetworkObjectVisibility::Team ||
		   visibility == NetworkObjectVisibility::Everyone;
}

bool ValidTeam(int team) {
	return team == -1 || (team >= 0 && team <= 255);
}

bool IsText(std::string_view text, std::size_t max) {
	return text.size() <= max && text.find('\0') == std::string_view::npos;
}

void HashProperty(
	std::uint64_t *hash,
	const NetworkObjectPropertySchema &property
) {
	HashString(hash, property.name);
	HashU8(hash, static_cast<std::uint8_t>(property.type));
	switch (property.type) {
	case NetworkObjectPropertyType::Int:
		HashU64(hash, static_cast<std::uint64_t>(property.min_value));
		HashU64(hash, static_cast<std::uint64_t>(property.max_value));
		break;
	case NetworkObjectPropertyType::Text:
		HashU16(hash, property.max_text_bytes);
		break;
	case NetworkObjectPropertyType::Bool:
		break;
	}
	HashU8(hash, SchemaFlags(property));
}

void SortProperties(std::vector<NetworkObjectPropertySchema> *properties) {
	std::sort(
		properties->begin(),
		properties->end(),
		[](const NetworkObjectPropertySchema &a, const NetworkObjectPropertySchema &b) {
			return a.name < b.name;
		}
	);
}

void SortProperties(std::vector<NetworkObjectProperty> *properties) {
	std::sort(
		properties->begin(),
		properties->end(),
		[](const NetworkObjectProperty &a, const NetworkObjectProperty &b) {
			return a.name < b.name;
		}
	);
}

bool ValidSchemaField(const NetworkObjectPropertySchema &property) {
	if (property.name.empty() || property.name.size() > kMaxEntityFieldNameBytes ||
		property.name.find('\0') != std::string::npos) {
		return false;
	}
	if (property.type != NetworkObjectPropertyType::Int &&
		property.type != NetworkObjectPropertyType::Bool &&
		property.type != NetworkObjectPropertyType::Text) {
		return false;
	}
	if (property.max_text_bytes < 1 ||
		property.max_text_bytes >
			static_cast<std::uint16_t>(kMaxEntitySchemaTextBytes)) {
		return false;
	}
	if (property.type == NetworkObjectPropertyType::Int &&
		property.min_value > property.max_value) {
		return false;
	}
	return true;
}

bool ValidSchema(const std::vector<NetworkObjectPropertySchema> &schema) {
	if (schema.size() > kMaxEntitySchemaFields) {
		return false;
	}
	std::set<std::string> names;
	for (const NetworkObjectPropertySchema &property : schema) {
		if (!ValidSchemaField(property) || !names.insert(property.name).second) {
			return false;
		}
	}
	return true;
}

bool ValidObjectType(const NetworkObjectType &type) {
	return !type.name.empty() && type.name.size() <= kMaxEntityTypeNameBytes &&
		   type.name.find('\0') == std::string::npos && ValidVisibility(type.visible_to) &&
		   ValidTeam(type.team) && ValidSchema(type.properties);
}

bool SameSchema(
	const std::vector<NetworkObjectPropertySchema> &a,
	const std::vector<NetworkObjectPropertySchema> &b
) {
	if (a.size() != b.size()) {
		return false;
	}
	for (std::size_t i = 0; i < a.size(); ++i) {
		const NetworkObjectPropertySchema &left = a[i];
		const NetworkObjectPropertySchema &right = b[i];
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

void AppendI64(std::vector<std::uint8_t> *out, std::int64_t value) {
	AppendU64(out, static_cast<std::uint64_t>(value));
}

void AppendString(std::vector<std::uint8_t> *out, const std::string &value) {
	AppendU16(out, static_cast<std::uint16_t>(value.size()));
	out->insert(out->end(), value.begin(), value.end());
}

void AppendProperties(
	std::vector<std::uint8_t> *out,
	const std::vector<NetworkObjectProperty> &properties
) {
	std::vector<NetworkObjectProperty> sorted = properties;
	SortProperties(&sorted);
	AppendU16(out, static_cast<std::uint16_t>(sorted.size()));
	for (const NetworkObjectProperty &property : sorted) {
		AppendString(out, property.name);
		AppendU8(out, property.type);
		AppendI64(out, property.int_value);
		AppendString(out, property.text_value);
	}
}

void AppendSchema(
	std::vector<std::uint8_t> *out,
	const std::vector<NetworkObjectPropertySchema> &schema
) {
	std::vector<NetworkObjectPropertySchema> sorted = schema;
	SortProperties(&sorted);
	AppendU16(out, static_cast<std::uint16_t>(sorted.size()));
	for (const NetworkObjectPropertySchema &property : sorted) {
		AppendString(out, property.name);
		AppendU8(out, static_cast<std::uint8_t>(property.type));
		const bool has_min_max = property.type == NetworkObjectPropertyType::Int;
		const bool has_max_text = property.type == NetworkObjectPropertyType::Text;
		AppendU8(out, has_min_max ? 1 : 0);
		if (has_min_max) {
			AppendI64(out, property.min_value);
		}
		AppendU8(out, has_min_max ? 1 : 0);
		if (has_min_max) {
			AppendI64(out, property.max_value);
		}
		AppendU8(out, has_max_text ? 1 : 0);
		if (has_max_text) {
			AppendU16(out, property.max_text_bytes);
		}
		AppendU8(out, property.required ? 1 : 0);
		AppendU8(out, property.opaque ? 1 : 0);
	}
}

void AppendObjectMeta(
	std::vector<std::uint8_t> *out,
	NetworkObjectVisibility visible_to,
	int team
) {
	AppendU8(out, static_cast<std::uint8_t>(visible_to));
	AppendU8(out, team >= 0 ? 1 : 0);
	if (team >= 0) {
		AppendU8(out, static_cast<std::uint8_t>(team));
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

	bool ReadI64(std::int64_t *value) {
		std::uint64_t raw = 0;
		if (!ReadU64(&raw)) {
			return false;
		}
		*value = static_cast<std::int64_t>(raw);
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

	bool ReadProperties(std::vector<NetworkObjectProperty> *properties) {
		std::uint16_t count = 0;
		if (!ReadU16(&count) || count > kMaxEntityFields) {
			return false;
		}
		properties->reserve(count);
		for (std::uint16_t i = 0; i < count; ++i) {
			NetworkObjectProperty property;
			std::uint64_t int_value = 0;
			if (!ReadString(kMaxEntityFieldNameBytes, &property.name) ||
				!ReadU8(&property.type) || !ReadU64(&int_value) ||
				!ReadString(kMaxEntityFieldTextBytes, &property.text_value)) {
				return false;
			}
			property.int_value = static_cast<std::int64_t>(int_value);
			properties->push_back(std::move(property));
		}
		SortProperties(properties);
		return true;
	}

	bool ReadSchema(std::vector<NetworkObjectPropertySchema> *schema) {
		std::uint16_t count = 0;
		if (!ReadU16(&count) || count > kMaxEntitySchemaFields) {
			return false;
		}
		schema->reserve(count);
		for (std::uint16_t i = 0; i < count; ++i) {
			NetworkObjectPropertySchema property;
			std::uint8_t type = 0;
			std::uint8_t has_min = 0;
			std::uint8_t has_max = 0;
			std::uint8_t has_max_text = 0;
			std::uint8_t required = 0;
			std::uint8_t opaque = 0;
			if (!ReadString(kMaxEntityFieldNameBytes, &property.name) ||
				!ReadU8(&type) || !ReadU8(&has_min)) {
				return false;
			}
			property.type = static_cast<NetworkObjectPropertyType>(type);
			if (has_min != 0 && !ReadI64(&property.min_value)) {
				return false;
			}
			if (!ReadU8(&has_max)) {
				return false;
			}
			if (has_max != 0 && !ReadI64(&property.max_value)) {
				return false;
			}
			if (!ReadU8(&has_max_text)) {
				return false;
			}
			if (has_max_text != 0 && !ReadU16(&property.max_text_bytes)) {
				return false;
			}
			if (!ReadU8(&required) || !ReadU8(&opaque)) {
				return false;
			}
			property.required = required != 0;
			property.opaque = opaque != 0;
			const bool expects_range = property.type == NetworkObjectPropertyType::Int;
			const bool expects_text = property.type == NetworkObjectPropertyType::Text;
			if (has_min != (expects_range ? 1 : 0) ||
				has_max != (expects_range ? 1 : 0) ||
				has_max_text != (expects_text ? 1 : 0)) {
				return false;
			}
			if (!ValidSchemaField(property)) {
				return false;
			}
			schema->push_back(std::move(property));
		}
		SortProperties(schema);
		return true;
	}

	bool ReadObjectMeta(
		NetworkObjectVisibility *visible_to,
		int *team
	) {
		std::uint8_t raw_visibility = 0;
		std::uint8_t has_team = 0;
		if (!ReadU8(&raw_visibility) || !ReadU8(&has_team)) {
			return false;
		}
		*visible_to = static_cast<NetworkObjectVisibility>(raw_visibility);
		if (!ValidVisibility(*visible_to)) {
			return false;
		}
		*team = -1;
		if (has_team != 0) {
			std::uint8_t raw_team = 0;
			if (!ReadU8(&raw_team)) {
				return false;
			}
			*team = static_cast<int>(raw_team);
		}
		return true;
	}
};

} // namespace

const char *NetworkObjectPropertyTypeName(NetworkObjectPropertyType type) {
	switch (type) {
	case NetworkObjectPropertyType::Int:
		return "int";
	case NetworkObjectPropertyType::Bool:
		return "bool";
	case NetworkObjectPropertyType::Text:
		return "text";
	}
	return "int";
}

bool ParseNetworkObjectPropertyType(
	std::string_view text,
	NetworkObjectPropertyType *type
) {
	if (type == nullptr) {
		return false;
	}
	if (text == "int") {
		*type = NetworkObjectPropertyType::Int;
		return true;
	}
	if (text == "bool") {
		*type = NetworkObjectPropertyType::Bool;
		return true;
	}
	if (text == "text") {
		*type = NetworkObjectPropertyType::Text;
		return true;
	}
	return false;
}

const char *NetworkObjectVisibilityName(NetworkObjectVisibility visibility) {
	switch (visibility) {
	case NetworkObjectVisibility::SameWorld:
		return "same_world";
	case NetworkObjectVisibility::Owner:
		return "owner";
	case NetworkObjectVisibility::Team:
		return "team";
	case NetworkObjectVisibility::Everyone:
		return "everyone";
	}
	return "same_world";
}

bool ParseNetworkObjectVisibility(
	std::string_view text,
	NetworkObjectVisibility *visibility
) {
	if (visibility == nullptr) {
		return false;
	}
	if (text == "same_world") {
		*visibility = NetworkObjectVisibility::SameWorld;
		return true;
	}
	if (text == "owner") {
		*visibility = NetworkObjectVisibility::Owner;
		return true;
	}
	if (text == "team") {
		*visibility = NetworkObjectVisibility::Team;
		return true;
	}
	if (text == "everyone") {
		*visibility = NetworkObjectVisibility::Everyone;
		return true;
	}
	return false;
}

void SealNetworkObjectTypes(NetworkObjectTypeRegistry *registry) {
	if (registry == nullptr) {
		return;
	}
	std::sort(
		registry->types.begin(),
		registry->types.end(),
		[](const NetworkObjectType &a, const NetworkObjectType &b) {
			return a.name < b.name;
		}
	);
	for (NetworkObjectType &type : registry->types) {
		SortProperties(&type.properties);
	}
}

std::uint64_t ComputeNetworkObjectTypeContentHash(const NetworkObjectType &type) {
	std::vector<NetworkObjectPropertySchema> properties = type.properties;
	SortProperties(&properties);
	std::uint64_t hash = kFnvOffset;
	HashString(&hash, type.name);
	HashU16(&hash, type.version);
	HashU8(&hash, static_cast<std::uint8_t>(type.visible_to));
	HashU8(&hash, type.team >= 0 ? 1 : 0);
	if (type.team >= 0) {
		HashU8(&hash, static_cast<std::uint8_t>(type.team));
	}
	HashU16(&hash, static_cast<std::uint16_t>(properties.size()));
	for (const NetworkObjectPropertySchema &property : properties) {
		HashProperty(&hash, property);
	}
	return hash == 0 ? 1 : hash;
}

std::uint64_t ComputeNetworkObjectTypesHash(const NetworkObjectTypeRegistry &registry) {
	std::uint64_t hash = kFnvOffset;
	HashU16(&hash, static_cast<std::uint16_t>(registry.types.size()));
	for (const NetworkObjectType &type : registry.types) {
		HashString(&hash, type.name);
		HashU16(&hash, type.version);
		HashU8(&hash, static_cast<std::uint8_t>(type.visible_to));
		HashU8(&hash, type.team >= 0 ? 1 : 0);
		if (type.team >= 0) {
			HashU8(&hash, static_cast<std::uint8_t>(type.team));
		}
		HashU64(&hash, type.content_hash);
		const std::vector<NetworkObjectPropertySchema> properties = [&] {
			std::vector<NetworkObjectPropertySchema> sorted = type.properties;
			SortProperties(&sorted);
			return sorted;
		}();
		HashU16(&hash, static_cast<std::uint16_t>(properties.size()));
		for (const NetworkObjectPropertySchema &property : properties) {
			HashProperty(&hash, property);
		}
	}
	return hash;
}

bool SameNetworkObjectTypes(
	const NetworkObjectTypeRegistry &a,
	const NetworkObjectTypeRegistry &b
) {
	if (a.types.size() != b.types.size()) {
		return false;
	}
	for (std::size_t i = 0; i < a.types.size(); ++i) {
		if (a.types[i].name != b.types[i].name ||
			a.types[i].version != b.types[i].version ||
			a.types[i].visible_to != b.types[i].visible_to ||
			a.types[i].team != b.types[i].team ||
			a.types[i].content_hash != b.types[i].content_hash ||
			!SameSchema(a.types[i].properties, b.types[i].properties)) {
			return false;
		}
	}
	return true;
}

std::uint16_t NetworkObjectTypeSymbol(
	const NetworkObjectTypeRegistry &registry,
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

bool ValidateNetworkObjectProperties(
	const NetworkObjectType &type,
	const std::vector<NetworkObjectProperty> &properties,
	std::string *error
) {
	auto fail = [error](std::string message) {
		if (error != nullptr) {
			*error = std::move(message);
		}
		return false;
	};
	if (properties.size() > kMaxEntityFields) {
		return fail("object has too many properties");
	}
	std::set<std::string> names;
	for (const NetworkObjectProperty &property : properties) {
		if (property.name.empty() || property.name.size() > kMaxEntityFieldNameBytes ||
			property.name.find('\0') != std::string::npos) {
			return fail("object property name must be 1..96 bytes");
		}
		if (!names.insert(property.name).second) {
			return fail("duplicate object property: " + property.name);
		}
		if (property.type < 1 || property.type > 3) {
			return fail("unknown object property type: " + std::to_string(property.type));
		}
	}
	if (type.properties.empty()) {
		return true;
	}
	for (const NetworkObjectProperty &property : properties) {
		const NetworkObjectPropertySchema *schema = nullptr;
		for (const NetworkObjectPropertySchema &candidate : type.properties) {
			if (candidate.name == property.name) {
				schema = &candidate;
				break;
			}
		}
		if (schema == nullptr) {
			return fail(
				"object property is not declared by type " + type.name + ": " +
				property.name
			);
		}
		if (static_cast<NetworkObjectPropertyType>(property.type) != schema->type) {
			return fail(
				"object property type mismatch: " + property.name + " must be " +
				NetworkObjectPropertyTypeName(schema->type)
			);
		}
		if (schema->opaque) {
			continue;
		}
		if (schema->type == NetworkObjectPropertyType::Bool &&
			property.int_value != 0 && property.int_value != 1) {
			return fail("object bool property must be 0 or 1: " + property.name);
		}
		if (schema->type == NetworkObjectPropertyType::Int &&
			(property.int_value < schema->min_value ||
			 property.int_value > schema->max_value)) {
			return fail("object property is out of range: " + property.name);
		}
		if (schema->type == NetworkObjectPropertyType::Text &&
			property.text_value.size() > schema->max_text_bytes) {
			return fail("object property text is too long: " + property.name);
		}
	}
	for (const NetworkObjectPropertySchema &schema : type.properties) {
		if (schema.required && names.find(schema.name) == names.end()) {
			return fail("required object property is missing: " + schema.name);
		}
	}
	return true;
}

std::vector<std::uint8_t> SerializeNetworkObjectTypes(
	const NetworkObjectTypeRegistry &registry
) {
	if (registry.types.size() > kMaxEntityTypes) {
		return {};
	}
	NetworkObjectTypeRegistry sorted = registry;
	SealNetworkObjectTypes(&sorted);
	std::vector<std::uint8_t> out;
	AppendU16(&out, static_cast<std::uint16_t>(sorted.types.size()));
	for (const NetworkObjectType &type : sorted.types) {
		if (!ValidObjectType(type)) {
			return {};
		}
		AppendString(&out, type.name);
		AppendU16(&out, type.version);
		AppendU8(&out, static_cast<std::uint8_t>(type.visible_to));
		AppendU8(&out, type.team >= 0 ? 1 : 0);
		if (type.team >= 0) {
			AppendU8(&out, static_cast<std::uint8_t>(type.team));
		}
		AppendSchema(&out, type.properties);
		AppendU64(&out, type.content_hash);
	}
	if (out.size() > kMaxEntityTypeRegistryBytes) {
		return {};
	}
	return out;
}

bool ParseNetworkObjectTypes(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectTypeRegistry *registry,
	std::string *error
) {
	if (registry == nullptr) {
		if (error != nullptr) {
			*error = "object type destination is null";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	std::uint16_t count = 0;
	if (!cursor.ReadU16(&count) || count > kMaxEntityTypes) {
		if (error != nullptr) {
			*error = "object type registry header is malformed";
		}
		return false;
	}
	NetworkObjectTypeRegistry parsed;
	parsed.types.reserve(count);
	for (std::uint16_t i = 0; i < count; ++i) {
		NetworkObjectType type;
		std::uint8_t raw_visibility = 0;
		std::uint8_t has_team = 0;
		if (!cursor.ReadString(kMaxEntityTypeNameBytes, &type.name) ||
			!cursor.ReadU16(&type.version) || !cursor.ReadU8(&raw_visibility) ||
			!cursor.ReadU8(&has_team)) {
			if (error != nullptr) {
				*error = "object type entry is truncated";
			}
			return false;
		}
		type.visible_to = static_cast<NetworkObjectVisibility>(raw_visibility);
		if (has_team != 0) {
			std::uint8_t raw_team = 0;
			if (!cursor.ReadU8(&raw_team)) {
				if (error != nullptr) {
					*error = "object type entry is truncated";
				}
				return false;
			}
			type.team = static_cast<int>(raw_team);
		}
		if (!cursor.ReadSchema(&type.properties) ||
			!cursor.ReadU64(&type.content_hash)) {
			if (error != nullptr) {
				*error = "object type entry is truncated";
			}
			return false;
		}
		if (!ValidObjectType(type)) {
			if (error != nullptr) {
				*error = "object type entry is invalid";
			}
			return false;
		}
		parsed.types.push_back(std::move(type));
	}
	if (cursor.offset != size) {
		if (error != nullptr) {
			*error = "object type registry has trailing bytes";
		}
		return false;
	}
	SealNetworkObjectTypes(&parsed);
	*registry = std::move(parsed);
	return true;
}

std::vector<std::uint8_t> SerializeNetworkObjectTypeAck(
	const NetworkObjectTypeAck &ack
) {
	std::vector<std::uint8_t> out;
	out.push_back(ack.status);
	AppendU16(&out, ack.count);
	AppendU64(&out, ack.hash);
	return out;
}

bool ParseNetworkObjectTypeAck(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectTypeAck *ack,
	std::string *error
) {
	if (ack == nullptr || data == nullptr || size != 11) {
		if (error != nullptr) {
			*error = "object type ack has invalid size";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	NetworkObjectTypeAck parsed;
	if (!cursor.ReadU8(&parsed.status) || !cursor.ReadU16(&parsed.count) ||
		!cursor.ReadU64(&parsed.hash)) {
		if (error != nullptr) {
			*error = "object type ack is truncated";
		}
		return false;
	}
	*ack = parsed;
	return true;
}

std::vector<std::uint8_t> SerializeNetworkObjectCreate(
	const NetworkObjectCreateRequest &request
) {
	if (!ValidVisibility(request.visible_to) || !ValidTeam(request.team)) {
		return {};
	}
	std::vector<std::uint8_t> out;
	AppendU32(&out, request.client_seq);
	AppendU16(&out, request.type_symbol);
	AppendU16(&out, request.type_version);
	AppendU16(&out, request.world);
	AppendU32(&out, static_cast<std::uint32_t>(request.x));
	AppendU32(&out, static_cast<std::uint32_t>(request.y));
	AppendU16(&out, static_cast<std::uint16_t>(request.radius));
	AppendObjectMeta(&out, request.visible_to, request.team);
	AppendProperties(&out, request.properties);
	return out;
}

bool ParseNetworkObjectCreate(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectCreateRequest *request,
	std::string *error
) {
	if (request == nullptr) {
		if (error != nullptr) {
			*error = "object create destination is null";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	NetworkObjectCreateRequest parsed;
	std::uint32_t x = 0;
	std::uint32_t y = 0;
	std::uint16_t radius = 0;
	if (!cursor.ReadU32(&parsed.client_seq) || !cursor.ReadU16(&parsed.type_symbol) ||
		!cursor.ReadU16(&parsed.type_version) || !cursor.ReadU16(&parsed.world) ||
		!cursor.ReadU32(&x) || !cursor.ReadU32(&y) || !cursor.ReadU16(&radius) ||
		!cursor.ReadObjectMeta(&parsed.visible_to, &parsed.team) ||
		!cursor.ReadProperties(&parsed.properties)) {
		if (error != nullptr) {
			*error = "object create payload is truncated";
		}
		return false;
	}
	parsed.x = static_cast<std::int32_t>(x);
	parsed.y = static_cast<std::int32_t>(y);
	parsed.radius = static_cast<std::int16_t>(radius);
	if (cursor.offset != size) {
		if (error != nullptr) {
			*error = "object create payload has trailing bytes";
		}
		return false;
	}
	*request = std::move(parsed);
	return true;
}

std::vector<std::uint8_t> SerializeNetworkObjectUpdate(
	const NetworkObjectUpdateRequest &request
) {
	if (!ValidVisibility(request.visible_to) || !ValidTeam(request.team)) {
		return {};
	}
	std::vector<std::uint8_t> out;
	AppendU64(&out, request.id.ToU64());
	AppendU32(&out, request.revision);
	AppendU32(&out, static_cast<std::uint32_t>(request.x));
	AppendU32(&out, static_cast<std::uint32_t>(request.y));
	AppendU16(&out, static_cast<std::uint16_t>(request.radius));
	AppendObjectMeta(&out, request.visible_to, request.team);
	AppendProperties(&out, request.properties);
	return out;
}

bool ParseNetworkObjectUpdate(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectUpdateRequest *request,
	std::string *error
) {
	if (request == nullptr) {
		if (error != nullptr) {
			*error = "object update destination is null";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	NetworkObjectUpdateRequest parsed;
	std::uint64_t id = 0;
	std::uint32_t x = 0;
	std::uint32_t y = 0;
	std::uint16_t radius = 0;
	if (!cursor.ReadU64(&id) || !cursor.ReadU32(&parsed.revision) ||
		!cursor.ReadU32(&x) || !cursor.ReadU32(&y) || !cursor.ReadU16(&radius) ||
		!cursor.ReadObjectMeta(&parsed.visible_to, &parsed.team) ||
		!cursor.ReadProperties(&parsed.properties)) {
		if (error != nullptr) {
			*error = "object update payload is truncated";
		}
		return false;
	}
	parsed.id = NetworkObjectId::FromU64(id);
	parsed.x = static_cast<std::int32_t>(x);
	parsed.y = static_cast<std::int32_t>(y);
	parsed.radius = static_cast<std::int16_t>(radius);
	if (cursor.offset != size) {
		if (error != nullptr) {
			*error = "object update payload has trailing bytes";
		}
		return false;
	}
	*request = std::move(parsed);
	return true;
}

std::vector<std::uint8_t> SerializeNetworkObjectDelete(
	const NetworkObjectDeleteRequest &request
) {
	std::vector<std::uint8_t> out;
	AppendU64(&out, request.id.ToU64());
	return out;
}

bool ParseNetworkObjectDelete(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectDeleteRequest *request,
	std::string *error
) {
	if (request == nullptr || data == nullptr || size != 8) {
		if (error != nullptr) {
			*error = "object delete payload has invalid size";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	std::uint64_t id = 0;
	if (!cursor.ReadU64(&id)) {
		if (error != nullptr) {
			*error = "object delete payload is truncated";
		}
		return false;
	}
	request->id = NetworkObjectId::FromU64(id);
	return true;
}

std::vector<std::uint8_t> SerializeNetworkObjectRecord(const NetworkObjectRecord &record) {
	if (!ValidVisibility(record.visible_to) || !ValidTeam(record.team)) {
		return {};
	}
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
	AppendObjectMeta(&out, record.visible_to, record.team);
	AppendProperties(&out, record.properties);
	return out;
}

bool ParseNetworkObjectRecord(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectRecord *record,
	std::string *error
) {
	if (record == nullptr) {
		if (error != nullptr) {
			*error = "object record destination is null";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	NetworkObjectRecord parsed;
	std::uint64_t id = 0;
	std::uint32_t x = 0;
	std::uint32_t y = 0;
	std::uint16_t radius = 0;
	if (!cursor.ReadU64(&id) || !cursor.ReadU16(&parsed.type_symbol) ||
		!cursor.ReadU16(&parsed.type_version) || !cursor.ReadU8(&parsed.owner) ||
		!cursor.ReadU16(&parsed.world) || !cursor.ReadU32(&x) ||
		!cursor.ReadU32(&y) || !cursor.ReadU16(&radius) ||
		!cursor.ReadU32(&parsed.revision) ||
		!cursor.ReadObjectMeta(&parsed.visible_to, &parsed.team) ||
		!cursor.ReadProperties(&parsed.properties)) {
		if (error != nullptr) {
			*error = "object record payload is truncated";
		}
		return false;
	}
	parsed.id = NetworkObjectId::FromU64(id);
	parsed.x = static_cast<std::int32_t>(x);
	parsed.y = static_cast<std::int32_t>(y);
	parsed.radius = static_cast<std::int16_t>(radius);
	if (cursor.offset != size) {
		if (error != nullptr) {
			*error = "object record payload has trailing bytes";
		}
		return false;
	}
	*record = std::move(parsed);
	return true;
}

std::vector<std::uint8_t> SerializeNetworkObjectCreated(
	std::uint32_t client_seq,
	const NetworkObjectRecord &record
) {
	const std::vector<std::uint8_t> payload = SerializeNetworkObjectRecord(record);
	if (payload.empty()) {
		return {};
	}
	std::vector<std::uint8_t> out;
	out.reserve(4 + payload.size());
	AppendU32(&out, client_seq);
	out.insert(out.end(), payload.begin(), payload.end());
	return out;
}

bool ParseNetworkObjectCreated(
	const std::uint8_t *data,
	std::size_t size,
	std::uint32_t *client_seq,
	NetworkObjectRecord *record,
	std::string *error
) {
	if (client_seq == nullptr || record == nullptr) {
		if (error != nullptr) {
			*error = "object created destination is null";
		}
		return false;
	}
	if (data == nullptr || size < 4) {
		if (error != nullptr) {
			*error = "object created payload is truncated";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	std::uint32_t sequence = 0;
	if (!cursor.ReadU32(&sequence)) {
		if (error != nullptr) {
			*error = "object created payload is truncated";
		}
		return false;
	}
	NetworkObjectRecord parsed;
	if (!ParseNetworkObjectRecord(
			data + cursor.offset,
			size - cursor.offset,
			&parsed,
			error
		)) {
		return false;
	}
	parsed.client_seq = sequence;
	*client_seq = sequence;
	*record = std::move(parsed);
	return true;
}

std::vector<std::uint8_t> SerializeNetworkObjectRejected(
	const NetworkObjectRejected &rejection
) {
	if (rejection.operation < 1 || rejection.operation > 3 ||
		rejection.code.size() > 64 || rejection.message.size() > 256 ||
		!IsText(rejection.code, 64) || !IsText(rejection.message, 256)) {
		return {};
	}
	std::vector<std::uint8_t> out;
	AppendU8(&out, rejection.operation);
	AppendU32(&out, rejection.client_seq);
	AppendU64(&out, rejection.object_id);
	AppendString(&out, rejection.code);
	AppendString(&out, rejection.message);
	return out;
}

bool ParseNetworkObjectRejected(
	const std::uint8_t *data,
	std::size_t size,
	NetworkObjectRejected *rejection,
	std::string *error
) {
	if (rejection == nullptr) {
		if (error != nullptr) {
			*error = "object rejection destination is null";
		}
		return false;
	}
	Cursor cursor{data, size, 0};
	NetworkObjectRejected parsed;
	if (!cursor.ReadU8(&parsed.operation) || !cursor.ReadU32(&parsed.client_seq) ||
		!cursor.ReadU64(&parsed.object_id) ||
		!cursor.ReadString(64, &parsed.code) ||
		!cursor.ReadString(256, &parsed.message)) {
		if (error != nullptr) {
			*error = "object rejection payload is truncated";
		}
		return false;
	}
	if (cursor.offset != size) {
		if (error != nullptr) {
			*error = "object rejection payload has trailing bytes";
		}
		return false;
	}
	if (parsed.operation < 1 || parsed.operation > 3 || parsed.code.empty()) {
		if (error != nullptr) {
			*error = "object rejection payload is invalid";
		}
		return false;
	}
	*rejection = std::move(parsed);
	return true;
}

} // namespace vangers::network
