#include "network_object_store.h"

namespace vangers::network {

NetworkObjectStore network_object_store;

void NetworkObjectStore::Reset() {
	objects_.clear();
	snapshot_received_ = false;
}

bool NetworkObjectStore::ApplyRecord(
	const std::uint8_t *data,
	std::size_t size,
	std::string *error
) {
	NetworkObjectRecord record;
	if (!ParseNetworkObjectRecord(data, size, &record, error)) {
		return false;
	}
	objects_[record.id.ToU64()] = std::move(record);
	return true;
}

bool NetworkObjectStore::ApplyParsedRecord(NetworkObjectRecord record) {
	const std::uint64_t id = record.id.ToU64();
	objects_[id] = std::move(record);
	return true;
}

bool NetworkObjectStore::ApplyRemoved(
	const std::uint8_t *data,
	std::size_t size,
	std::string *error
) {
	NetworkObjectDeleteRequest request;
	if (!ParseNetworkObjectDelete(data, size, &request, error)) {
		return false;
	}
	objects_.erase(request.id.ToU64());
	return true;
}

const NetworkObjectRecord *NetworkObjectStore::Find(std::uint64_t id) const {
	const auto it = objects_.find(id);
	return it == objects_.end() ? nullptr : &it->second;
}

std::vector<NetworkObjectRecord> NetworkObjectStore::Snapshot(std::uint16_t world) const {
	std::vector<NetworkObjectRecord> result;
	for (const auto &[id, entity] : objects_) {
		(void)id;
		if (entity.world == world) {
			result.push_back(entity);
		}
	}
	return result;
}

std::vector<NetworkObjectRecord> NetworkObjectStore::All() const {
	std::vector<NetworkObjectRecord> result;
	result.reserve(objects_.size());
	for (const auto &[id, entity] : objects_) {
		(void)id;
		result.push_back(entity);
	}
	return result;
}

} // namespace vangers::network
