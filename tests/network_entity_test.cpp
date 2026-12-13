#include "network_entity.h"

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

std::vector<vangers::network::NetworkGameConfigField> State() {
	using vangers::network::NetworkGameConfigField;
	NetworkGameConfigField index;
	index.name = "index";
	index.type = 1;
	index.int_value = 4;
	NetworkGameConfigField label;
	label.name = "label";
	label.type = 3;
	label.text_value = "snake";
	return {index, label};
}

vangers::network::NetworkEntityFieldSchema IntField(
	const char *name,
	std::int64_t minimum,
	std::int64_t maximum,
	bool required = false
) {
	vangers::network::NetworkEntityFieldSchema field;
	field.name = name;
	field.type = vangers::network::NetworkEntityFieldType::Int;
	field.min_value = minimum;
	field.max_value = maximum;
	field.required = required;
	return field;
}

vangers::network::NetworkEntityFieldSchema TextField(
	const char *name,
	std::uint16_t max_length,
	bool required = false,
	bool opaque = false
) {
	vangers::network::NetworkEntityFieldSchema field;
	field.name = name;
	field.type = vangers::network::NetworkEntityFieldType::Text;
	field.max_text_bytes = max_length;
	field.required = required;
	field.opaque = opaque;
	return field;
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

	NetworkEntityTypeRegistry registry;
	NetworkEntityType snake{"example:snake", 1, 0, 0x1111};
	snake.state_schema = {
		IntField("index", 1, 9, true),
		TextField("label", 16),
	};
	registry.types = {
		std::move(snake),
		NetworkEntityType{"example:beacon", 1, 1, 0x2222},
	};
	SealNetworkEntityTypes(&registry);
	Check(registry.types[0].name == "example:beacon", "registry sorted");
	Check(NetworkEntityTypeSymbol(registry, "example:snake") == 1, "symbol lookup");

	const std::vector<std::uint8_t> type_bytes = SerializeNetworkEntityTypes(registry);
	NetworkEntityTypeRegistry parsed_registry;
	std::string error;
	Check(ParseNetworkEntityTypes(type_bytes.data(), type_bytes.size(), &parsed_registry, &error), "types parse");
	Check(SameNetworkEntityTypes(registry, parsed_registry), "types roundtrip");
	Check(parsed_registry.types[0].content_hash == 0x2222, "type content hash");
	Check(
		parsed_registry.types[1].state_schema.size() == 2 &&
			parsed_registry.types[1].state_schema[0].name == "index" &&
			parsed_registry.types[1].state_schema[0].required &&
			parsed_registry.types[1].state_schema[1].max_text_bytes == 16,
		"type state schema"
	);
	Check(
		ComputeNetworkEntityTypesHash(registry) ==
			ComputeNetworkEntityTypesHash(parsed_registry),
		"types hash"
	);
	NetworkEntityTypeRegistry changed = registry;
	changed.types[0].content_hash = 0x3333;
	Check(!SameNetworkEntityTypes(registry, changed), "type content hash mismatch");
	Check(
		ComputeNetworkEntityTypesHash(registry) != ComputeNetworkEntityTypesHash(changed),
		"type content hash changes the aggregate"
	);
	NetworkEntityTypeRegistry changed_schema = registry;
	changed_schema.types[1].state_schema[0].max_value = 10;
	Check(!SameNetworkEntityTypes(registry, changed_schema), "type schema mismatch");
	Check(
		ComputeNetworkEntityTypesHash(registry) !=
			ComputeNetworkEntityTypesHash(changed_schema),
		"type schema changes the aggregate"
	);

	NetworkEntityTypeRegistry fixture;
	NetworkEntityType snake_type{"example:snake_checkpoint", 2, 0, 0x0123456789abcdefull};
	snake_type.state_schema = {
		TextField("mode", 96, true, true),
		IntField("checkpoint_index", 0, 63),
	};
	NetworkEntityType beacon_type{"example:beacon", 1, 1, 0x1111222233334444ull};
	fixture.types.push_back(std::move(snake_type));
	fixture.types.push_back(std::move(beacon_type));
	SealNetworkEntityTypes(&fixture);
	// Must match the Rust `cross_language_fixture_hash_is_stable` test. The
	// relay parses the client registry and compares this aggregate hash.
	Check(
		ComputeNetworkEntityTypesHash(fixture) == 0x80988d32ff4910f9ull,
		"cross-language type registry hash"
	);
	// Same fixture as the Rust `cross_language_fixture_hash_is_stable` test.
	Check(
		SerializeNetworkEntityTypes(fixture) ==
			FromHex(
				"02000e006578616d706c653a626561636f6e0100014444333322221111000018006578616d706c"
				"653a736e616b655f636865636b706f696e74020000efcdab8967452301020004006d6f646503"
				"000000000000000000000000000000006000031000636865636b706f696e745f696e64657801"
				"00000000000000003f00000000000000000100"
			),
		"cross-language type registry bytes"
	);

	std::string state_error;
	Check(
		ValidateNetworkEntityState(registry.types[1], State(), &state_error),
		"declared state accepted",
		state_error
	);
	std::vector<NetworkGameConfigField> missing = State();
	missing.erase(missing.begin());
	Check(
		!ValidateNetworkEntityState(registry.types[1], missing, &state_error),
		"missing required state rejected"
	);
	std::vector<NetworkGameConfigField> wrong_type = State();
	wrong_type[0].text_value = "four";
	wrong_type[0].type = 3;
	Check(
		!ValidateNetworkEntityState(registry.types[1], wrong_type, &state_error),
		"wrong state type rejected"
	);
	std::vector<NetworkGameConfigField> out_of_range = State();
	out_of_range[0].int_value = 10;
	Check(
		!ValidateNetworkEntityState(registry.types[1], out_of_range, &state_error),
		"out-of-range state rejected"
	);
	std::vector<NetworkGameConfigField> unknown = State();
	unknown.push_back(NetworkGameConfigField{"extra", 1, 1, std::string()});
	Check(
		!ValidateNetworkEntityState(registry.types[1], unknown, &state_error),
		"undeclared state field rejected"
	);
	std::vector<NetworkGameConfigField> long_label = State();
	long_label[1].text_value = "0123456789abcdefg";
	Check(
		!ValidateNetworkEntityState(registry.types[1], long_label, &state_error),
		"state text length rejected"
	);
	Check(
		ValidateNetworkEntityState(registry.types[0], unknown, &state_error),
		"type without schema keeps untyped state"
	);

	const NetworkEntityTypeAck ack{1, 2, ComputeNetworkEntityTypesHash(registry)};
	NetworkEntityTypeAck parsed_ack;
	const std::vector<std::uint8_t> ack_bytes = SerializeNetworkEntityTypeAck(ack);
	Check(ParseNetworkEntityTypeAck(ack_bytes.data(), ack_bytes.size(), &parsed_ack, &error), "ack parse");
	Check(parsed_ack.hash == ack.hash && parsed_ack.count == 2, "ack roundtrip");

	const NetworkEntityCreateRequest create{
		7, 1, 1, 3, 100, 200, 4, State()
	};
	NetworkEntityCreateRequest parsed_create;
	const std::vector<std::uint8_t> create_bytes = SerializeNetworkEntityCreate(create);
	Check(ParseNetworkEntityCreate(create_bytes.data(), create_bytes.size(), &parsed_create, &error), "create parse");
	Check(parsed_create.client_seq == 7 && parsed_create.world == 3, "create header");
	Check(parsed_create.state.size() == 2 && parsed_create.state[0].name == "index", "create state");

	const NetworkEntityUpdateRequest update{
		NetworkEntityId{5, 2}, 9, 101, 201, 4, State()
	};
	NetworkEntityUpdateRequest parsed_update;
	const std::vector<std::uint8_t> update_bytes = SerializeNetworkEntityUpdate(update);
	Check(ParseNetworkEntityUpdate(update_bytes.data(), update_bytes.size(), &parsed_update, &error), "update parse");
	Check(parsed_update.id.index == 5 && parsed_update.id.generation == 2, "update id");
	Check(parsed_update.revision == 9, "update revision");

	const NetworkEntityDeleteRequest del{NetworkEntityId{5, 2}};
	NetworkEntityDeleteRequest parsed_del;
	const std::vector<std::uint8_t> del_bytes = SerializeNetworkEntityDelete(del);
	Check(ParseNetworkEntityDelete(del_bytes.data(), del_bytes.size(), &parsed_del, &error), "delete parse");
	Check(parsed_del.id.index == 5 && parsed_del.id.generation == 2, "delete id");

	const NetworkEntityRecord record{
		NetworkEntityId{11, 3}, 1, 1, 8, 3, 10, 20, 5, 2, State()
	};
	NetworkEntityRecord parsed_record;
	const std::vector<std::uint8_t> record_bytes = SerializeNetworkEntityRecord(record);
	Check(ParseNetworkEntityRecord(record_bytes.data(), record_bytes.size(), &parsed_record, &error), "record parse");
	Check(parsed_record.id.index == 11 && parsed_record.owner == 8, "record header");
	Check(parsed_record.state.size() == 2, "record state");

	return failures == 0 ? 0 : 1;
}
