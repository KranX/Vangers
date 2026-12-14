#ifndef VANGERS_NETWORK_ENTITY_STORE_H
#define VANGERS_NETWORK_ENTITY_STORE_H

#include "network_entity.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace vangers::network {

// Client-side received state for generic mod entities. Rendering and gameplay
// consumption are separate; the network parser only keeps the latest record
// per server-assigned id.
class NetworkEntityStore {
  public:
	void Reset();
	bool ApplyRecord(
		const std::uint8_t *data,
		std::size_t size,
		std::string *error = nullptr
	);
	bool ApplyRemoved(
		const std::uint8_t *data,
		std::size_t size,
		std::string *error = nullptr
	);
	// Stores an already parsed record (ENTITY_CREATED carries client_seq
	// transport metadata that is not part of the record payload).
	bool ApplyParsedRecord(NetworkEntityRecord record);
	const NetworkEntityRecord *Find(std::uint64_t id) const;	std::vector<NetworkEntityRecord> Snapshot(std::uint16_t world) const;
	// Every replicated record, regardless of world. Used by the script bridge,
	// which filters in Lua.
	std::vector<NetworkEntityRecord> All() const;
	std::size_t Count() const {
		return entities_.size();
	}
	void SetSnapshotReceived(bool received) noexcept {
		snapshot_received_ = received;
	}
	bool SnapshotReceived() const noexcept {
		return snapshot_received_;
	}

  private:
	std::map<std::uint64_t, NetworkEntityRecord> entities_;
	bool snapshot_received_ = false;
};

extern NetworkEntityStore network_entity_store;

} // namespace vangers::network

#endif // VANGERS_NETWORK_ENTITY_STORE_H
