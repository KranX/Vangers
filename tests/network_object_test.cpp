#include "network_object.h"

#include <iostream>
#include <string>

namespace {

int failures = 0;

void Check(bool condition, const char *name) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name << '\n';
}

void Check(bool condition, const char *name, const std::string &detail) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ')';
	}
	std::cerr << '\n';
}

std::vector<vangers::network::NetworkObjectProperty> Properties() {
	using vangers::network::NetworkObjectProperty;
	NetworkObjectProperty index;
	index.name = "index";
	index.type = 1;
	index.int_value = 4;
	NetworkObjectProperty label;
	label.name = "label";
	label.type = 3;
	label.text_value = "snake";
	return {index, label};
}

vangers::network::NetworkObjectPropertySchema IntProperty(
	const char *name,
	std::int64_t minimum,
	std::int64_t maximum,
	bool required = false
) {
	vangers::network::NetworkObjectPropertySchema property;
	property.name = name;
	property.type = vangers::network::NetworkObjectPropertyType::Int;
	property.min_value = minimum;
	property.max_value = maximum;
	property.required = required;
	return property;
}

vangers::network::NetworkObjectPropertySchema TextProperty(
	const char *name,
	std::uint16_t max_length,
	bool required = false,
	bool opaque = false
) {
	vangers::network::NetworkObjectPropertySchema property;
	property.name = name;
	property.type = vangers::network::NetworkObjectPropertyType::Text;
	property.max_text_bytes = max_length;
	property.required = required;
	property.opaque = opaque;
	return property;
}

vangers::network::NetworkObjectPropertySchema BoolProperty(const char *name) {
	vangers::network::NetworkObjectPropertySchema property;
	property.name = name;
	property.type = vangers::network::NetworkObjectPropertyType::Bool;
	return property;
}

std::vector<std::uint8_t> FromHex(const std::string &hex) {
	std::vector<std::uint8_t> bytes;
	bytes.reserve(hex.size() / 2);
	for (std::size_t i = 0; i + 1 < hex.size(); i += 2) {
		bytes.push_back(static_cast<std::uint8_t>(
			std::stoul(hex.substr(i, 2), nullptr, 16)
		));
	}
	return bytes;
}

} // namespace

int main() {
	using namespace vangers::network;

	NetworkObjectTypeRegistry registry;
	NetworkObjectType snake;
	snake.name = "example:snake";
	snake.version = 1;
	snake.visible_to = NetworkObjectVisibility::Everyone;
	snake.team = 3;
	snake.properties = {
		IntProperty("index", 1, 9, true),
		TextProperty("label", 16),
		BoolProperty("active"),
	};
	snake.content_hash = ComputeNetworkObjectTypeContentHash(snake);
	NetworkObjectType beacon;
	beacon.name = "example:beacon";
	beacon.version = 1;
	beacon.visible_to = NetworkObjectVisibility::Owner;
	beacon.content_hash = ComputeNetworkObjectTypeContentHash(beacon);
	registry.types = {std::move(snake), std::move(beacon)};
	SealNetworkObjectTypes(&registry);
	Check(registry.types[0].name == "example:beacon", "registry sorted");
	Check(NetworkObjectTypeSymbol(registry, "example:snake") == 1, "symbol lookup");
	Check(
		ComputeNetworkObjectTypeContentHash(registry.types[1]) ==
			registry.types[1].content_hash,
		"type content hash is stable"
	);

	const std::vector<std::uint8_t> type_bytes = SerializeNetworkObjectTypes(registry);
	NetworkObjectTypeRegistry parsed_registry;
	std::string error;
	Check(
		ParseNetworkObjectTypes(type_bytes.data(), type_bytes.size(), &parsed_registry, &error),
		"types parse",
		error
	);
	Check(SameNetworkObjectTypes(registry, parsed_registry), "types roundtrip");
	Check(
		parsed_registry.types[1].visible_to == NetworkObjectVisibility::Everyone &&
			parsed_registry.types[1].team == 3,
		"type visibility and team"
	);
	Check(
		parsed_registry.types[1].content_hash == registry.types[1].content_hash,
		"type content hash roundtrip"
	);
	Check(
		parsed_registry.types[1].properties.size() == 3 &&
			parsed_registry.types[1].properties[0].name == "active" &&
			parsed_registry.types[1].properties[1].name == "index" &&
			parsed_registry.types[1].properties[1].required &&
			parsed_registry.types[1].properties[2].name == "label" &&
			parsed_registry.types[1].properties[2].max_text_bytes == 16,
		"type property schema"
	);
	Check(
		ComputeNetworkObjectTypesHash(registry) ==
			ComputeNetworkObjectTypesHash(parsed_registry),
		"types hash"
	);
	NetworkObjectTypeRegistry changed = registry;
	changed.types[0].content_hash ^= 1;
	Check(!SameNetworkObjectTypes(registry, changed), "type content hash mismatch");
	Check(
		ComputeNetworkObjectTypesHash(registry) != ComputeNetworkObjectTypesHash(changed),
		"type content hash changes the aggregate"
	);
	NetworkObjectTypeRegistry changed_schema = registry;
	changed_schema.types[1].properties[1].max_value = 10;
	Check(!SameNetworkObjectTypes(registry, changed_schema), "type schema mismatch");
	Check(
		ComputeNetworkObjectTypesHash(registry) !=
			ComputeNetworkObjectTypesHash(changed_schema),
		"type schema changes the aggregate"
	);
	NetworkObjectTypeRegistry changed_visibility = registry;
	changed_visibility.types[1].visible_to = NetworkObjectVisibility::Team;
	changed_visibility.types[1].team = 7;
	Check(
		!SameNetworkObjectTypes(registry, changed_visibility),
		"type visibility mismatch"
	);
	Check(
		ComputeNetworkObjectTypeContentHash(registry.types[1]) !=
			ComputeNetworkObjectTypeContentHash(changed_visibility.types[1]),
		"visibility changes content hash"
	);

	// Symbol ids are deterministic from sorted names, regardless of input order.
	NetworkObjectTypeRegistry reversed;
	reversed.types = {registry.types[1], registry.types[0]};
	SealNetworkObjectTypes(&reversed);
	Check(
		NetworkObjectTypeSymbol(reversed, "example:snake") ==
			NetworkObjectTypeSymbol(registry, "example:snake"),
		"symbol ids are deterministic"
	);

	NetworkObjectTypeRegistry fixture;
	NetworkObjectType snake_type;
	snake_type.name = "example:snake_checkpoint";
	snake_type.version = 2;
	snake_type.visible_to = NetworkObjectVisibility::Everyone;
	snake_type.team = 4;
	snake_type.properties = {
		TextProperty("mode", 96, true, true),
		IntProperty("checkpoint_index", 0, 63),
	};
	snake_type.content_hash = ComputeNetworkObjectTypeContentHash(snake_type);
	NetworkObjectType beacon_type;
	beacon_type.name = "example:beacon";
	beacon_type.version = 1;
	beacon_type.visible_to = NetworkObjectVisibility::Owner;
	beacon_type.content_hash = ComputeNetworkObjectTypeContentHash(beacon_type);
	fixture.types.push_back(std::move(snake_type));
	fixture.types.push_back(std::move(beacon_type));
	SealNetworkObjectTypes(&fixture);
	Check(
		ComputeNetworkObjectTypesHash(fixture) == 3715789010551523884ull,
		"v4 type registry golden hash"
	);
	Check(
		SerializeNetworkObjectTypes(fixture) ==
			FromHex(
				"02000e006578616d706c653a626561636f6e0100020000000cda309e0c5962dd18"
				"006578616d706c653a736e616b655f636865636b706f696e74020004010402001000"
				"636865636b706f696e745f696e64657801010000000000000000013f0000000000"
				"000000000004006d6f64650300000160000101d3023a342ff76a99"
			),
		"v4 type registry golden bytes"
	);

	std::string state_error;
	Check(
		ValidateNetworkObjectProperties(registry.types[1], Properties(), &state_error),
		"declared properties accepted",
		state_error
	);
	std::vector<NetworkObjectProperty> missing = Properties();
	missing.erase(missing.begin());
	Check(
		!ValidateNetworkObjectProperties(registry.types[1], missing, &state_error),
		"missing required property rejected"
	);
	std::vector<NetworkObjectProperty> wrong_type = Properties();
	wrong_type[0].text_value = "four";
	wrong_type[0].type = 3;
	Check(
		!ValidateNetworkObjectProperties(registry.types[1], wrong_type, &state_error),
		"wrong property type rejected"
	);
	std::vector<NetworkObjectProperty> out_of_range = Properties();
	out_of_range[0].int_value = 10;
	Check(
		!ValidateNetworkObjectProperties(registry.types[1], out_of_range, &state_error),
		"out-of-range property rejected"
	);
	std::vector<NetworkObjectProperty> unknown = Properties();
	unknown.push_back(NetworkObjectProperty{"extra", 1, 1, std::string()});
	Check(
		!ValidateNetworkObjectProperties(registry.types[1], unknown, &state_error),
		"undeclared property rejected"
	);
	std::vector<NetworkObjectProperty> long_label = Properties();
	long_label[1].text_value = "0123456789abcdefg";
	Check(
		!ValidateNetworkObjectProperties(registry.types[1], long_label, &state_error),
		"property text length rejected"
	);
	Check(
		ValidateNetworkObjectProperties(registry.types[0], unknown, &state_error),
		"type without schema keeps untyped properties"
	);

	const NetworkObjectTypeAck ack{1, 2, ComputeNetworkObjectTypesHash(registry)};
	NetworkObjectTypeAck parsed_ack;
	const std::vector<std::uint8_t> ack_bytes = SerializeNetworkObjectTypeAck(ack);
	Check(
		ParseNetworkObjectTypeAck(ack_bytes.data(), ack_bytes.size(), &parsed_ack, &error),
		"ack parse"
	);
	Check(parsed_ack.hash == ack.hash && parsed_ack.count == 2, "ack roundtrip");

	NetworkObjectCreateRequest create;
	create.client_seq = 7;
	create.type_symbol = 1;
	create.type_version = 1;
	create.world = 3;
	create.x = 100;
	create.y = 200;
	create.radius = 4;
	create.visible_to = NetworkObjectVisibility::Team;
	create.team = 9;
	create.properties = Properties();
	NetworkObjectCreateRequest parsed_create;
	const std::vector<std::uint8_t> create_bytes = SerializeNetworkObjectCreate(create);
	Check(
		ParseNetworkObjectCreate(create_bytes.data(), create_bytes.size(), &parsed_create, &error),
		"create parse",
		error
	);
	Check(parsed_create.client_seq == 7 && parsed_create.world == 3, "create header");
	Check(
		parsed_create.visible_to == NetworkObjectVisibility::Team &&
			parsed_create.team == 9,
		"create visibility and team"
	);
	Check(
		parsed_create.properties.size() == 2 &&
			parsed_create.properties[0].name == "index",
		"create properties"
	);

	NetworkObjectUpdateRequest update;
	update.id = NetworkObjectId{5, 2};
	update.revision = 9;
	update.x = 101;
	update.y = 201;
	update.radius = 4;
	update.visible_to = NetworkObjectVisibility::Owner;
	update.properties = Properties();
	NetworkObjectUpdateRequest parsed_update;
	const std::vector<std::uint8_t> update_bytes = SerializeNetworkObjectUpdate(update);
	Check(
		ParseNetworkObjectUpdate(update_bytes.data(), update_bytes.size(), &parsed_update, &error),
		"update parse",
		error
	);
	Check(
		parsed_update.id.index == 5 && parsed_update.id.generation == 2,
		"update id"
	);
	Check(parsed_update.revision == 9, "update revision");
	Check(parsed_update.team == -1, "update empty team");

	const NetworkObjectDeleteRequest del{NetworkObjectId{5, 2}};
	NetworkObjectDeleteRequest parsed_del;
	const std::vector<std::uint8_t> del_bytes = SerializeNetworkObjectDelete(del);
	Check(
		ParseNetworkObjectDelete(del_bytes.data(), del_bytes.size(), &parsed_del, &error),
		"delete parse"
	);
	Check(parsed_del.id.index == 5 && parsed_del.id.generation == 2, "delete id");

	NetworkObjectRecord record;
	record.id = NetworkObjectId{11, 3};
	record.type_symbol = 1;
	record.type_version = 1;
	record.owner = 8;
	record.world = 3;
	record.x = 10;
	record.y = 20;
	record.radius = 5;
	record.revision = 2;
	record.visible_to = NetworkObjectVisibility::Everyone;
	record.team = 12;
	record.properties = Properties();
	NetworkObjectRecord parsed_record;
	const std::vector<std::uint8_t> record_bytes = SerializeNetworkObjectRecord(record);
	Check(
		ParseNetworkObjectRecord(record_bytes.data(), record_bytes.size(), &parsed_record, &error),
		"record parse",
		error
	);
	Check(parsed_record.id.index == 11 && parsed_record.owner == 8, "record header");
	Check(
		parsed_record.visible_to == NetworkObjectVisibility::Everyone &&
			parsed_record.team == 12,
		"record visibility and team"
	);
	Check(parsed_record.properties.size() == 2, "record properties");

	const std::vector<std::uint8_t> created_bytes =
		SerializeNetworkObjectCreated(42, record);
	std::uint32_t created_seq = 0;
	NetworkObjectRecord created_record;
	Check(
		ParseNetworkObjectCreated(
			created_bytes.data(),
			created_bytes.size(),
			&created_seq,
			&created_record,
			&error
		),
		"created parse",
		error
	);
	Check(
		created_seq == 42 && created_record.client_seq == 42 &&
			created_record.id.index == 11 && created_record.team == 12,
		"created client sequence and record"
	);
	Check(
		!ParseNetworkObjectCreated(
			created_bytes.data(),
			created_bytes.size() - 1,
			&created_seq,
			&created_record,
			&error
		),
		"created payload rejects truncation"
	);

	NetworkObjectRejected rejection;
	rejection.operation = 1;
	rejection.client_seq = 7;
	rejection.object_id = 0;
	rejection.code = "not_authorized";
	rejection.message = "role denied";
	NetworkObjectRejected parsed_rejection;
	const std::vector<std::uint8_t> rejection_bytes =
		SerializeNetworkObjectRejected(rejection);
	Check(
		ParseNetworkObjectRejected(
			rejection_bytes.data(),
			rejection_bytes.size(),
			&parsed_rejection,
			&error
		),
		"rejection parse",
		error
	);
	Check(
		parsed_rejection.operation == 1 && parsed_rejection.client_seq == 7 &&
			parsed_rejection.code == "not_authorized" &&
			parsed_rejection.message == "role denied",
		"rejection roundtrip"
	);
	std::vector<std::uint8_t> bad_rejection = rejection_bytes;
	bad_rejection.push_back(0);
	Check(
		!ParseNetworkObjectRejected(
			bad_rejection.data(),
			bad_rejection.size(),
			&parsed_rejection,
			&error
		),
		"rejection trailing bytes rejected"
	);

	return failures == 0 ? 0 : 1;
}
