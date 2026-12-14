#include "network_entity_store.h"

namespace vangers::network {

NetworkEntityStore network_entity_store;

void NetworkEntityStore::Reset() {
	entities_.clear();
	snapshot_received_ = false;
}

bool NetworkEntityStore::ApplyRecord(
	const std::uint8_t *data,
	std::size_t size,
	std::string *error
) {
	NetworkEntityRecord record;
	if (!ParseNetworkEntityRecord(data, size, &record, error)) {
		return false;
	}
	entities_[record.id.ToU64()] = std::move(record);
	return true;
}

bool NetworkEntityStore::ApplyParsedRecord(NetworkEntityRecord record) {
	const std::uint64_t id = record.id.ToU64();
	entities_[id] = std::move(record);
	return true;
}

bool NetworkEntityStore::ApplyRemoved(
	const std::uint8_t *data,
	std::size_t size,
	std::string *error
) {
	NetworkEntityDeleteRequest request;
	if (!ParseNetworkEntityDelete(data, size, &request, error)) {
		return false;
	}
	entities_.erase(request.id.ToU64());
	return true;
}

const NetworkEntityRecord *NetworkEntityStore::Find(std::uint64_t id) const {
	const auto it = entities_.find(id);
	return it == entities_.end() ? nullptr : &it->second;
}

std::vector<NetworkEntityRecord> NetworkEntityStore::Snapshot(std::uint16_t world) const {
	std::vector<NetworkEntityRecord> result;
	for (const auto &[id, entity] : entities_) {
		(void)id;
		if (entity.world == world) {
			result.push_back(entity);
		}
	}
	return result;
}

std::vector<NetworkEntityRecord> NetworkEntityStore::All() const {
	std::vector<NetworkEntityRecord> result;
	result.reserve(entities_.size());
	for (const auto &[id, entity] : entities_) {
		(void)id;
		result.push_back(entity);
	}
	return result;
}

} // namespace vangers::network
