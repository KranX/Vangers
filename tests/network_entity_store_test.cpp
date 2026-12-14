#include "network_entity_store.h"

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

vangers::network::NetworkEntityRecord Record(
	std::uint32_t index,
	std::uint16_t world
) {
	using namespace vangers::network;
	NetworkEntityRecord record;
	record.id = NetworkEntityId{index, 1};
	record.type_symbol = 1;
	record.type_version = 1;
	record.owner = 7;
	record.world = world;
	record.x = 10;
	record.y = 20;
	record.radius = 4;
	record.revision = 1;
	record.properties = {NetworkGameConfigField{"index", 1, 1, ""}};
	return record;
}

} // namespace

int main() {
	using namespace vangers::network;

	NetworkEntityStore store;
	const NetworkEntityRecord first = Record(5, 3);
	const std::vector<std::uint8_t> first_bytes = SerializeNetworkEntityRecord(first);
	std::string error;
	Check(store.ApplyRecord(first_bytes.data(), first_bytes.size(), &error), "apply record");
	Check(store.Count() == 1, "record count");
	Check(store.Find(first.id.ToU64()) != nullptr, "find record");
	Check(store.Snapshot(3).size() == 1, "world snapshot");
	Check(store.Snapshot(4).empty(), "empty other world");

	NetworkEntityRecord second = first;
	second.x = 99;
	second.revision = 2;
	const std::vector<std::uint8_t> second_bytes = SerializeNetworkEntityRecord(second);
	Check(store.ApplyRecord(second_bytes.data(), second_bytes.size(), &error), "update record");
	Check(store.Find(first.id.ToU64())->x == 99, "update applied");

	const NetworkEntityDeleteRequest remove{first.id};
	const std::vector<std::uint8_t> remove_bytes = SerializeNetworkEntityDelete(remove);
	Check(store.ApplyRemoved(remove_bytes.data(), remove_bytes.size(), &error), "remove record");
	Check(store.Count() == 0, "remove applied");

	Check(!store.ApplyRecord(first_bytes.data(), first_bytes.size() - 1, &error), "reject truncated record");
	Check(!store.ApplyRemoved(remove_bytes.data(), 4, &error), "reject short removal");

	store.ApplyRecord(first_bytes.data(), first_bytes.size(), &error);
	store.Reset();
	Check(store.Count() == 0, "reset");

	return failures == 0 ? 0 : 1;
}
