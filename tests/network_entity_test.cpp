#include "network_entity.h"

#include <iostream>

namespace {

int failures = 0;

void Check(bool condition, const char *name) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name << '\n';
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

} // namespace

int main() {
	using namespace vangers::network;

	NetworkEntityTypeRegistry registry;
	registry.types = {
		NetworkEntityType{"example:snake", 1, 0, 0x1111},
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
