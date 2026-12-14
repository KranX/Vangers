#ifndef VANGERS_NETWORK_OBJECT_STORE_H
#define VANGERS_NETWORK_OBJECT_STORE_H

#include "network_object.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace vangers::network {

// Client-side received data for generic mod objects. Rendering and gameplay
// consumption are separate; the network parser only keeps the latest record
// per server-assigned id.
class NetworkObjectStore {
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
	// Stores an already parsed record (OBJECT_CREATED carries client_seq
	// transport metadata that is not part of the record payload).
	bool ApplyParsedRecord(NetworkObjectRecord record);
	const NetworkObjectRecord *Find(std::uint64_t id) const;	std::vector<NetworkObjectRecord> Snapshot(std::uint16_t world) const;
	// Every replicated record, regardless of world. Used by the script bridge,
	// which filters in Lua.
	std::vector<NetworkObjectRecord> All() const;
	std::size_t Count() const {
		return objects_.size();
	}
	void SetSnapshotReceived(bool received) noexcept {
		snapshot_received_ = received;
	}
	bool SnapshotReceived() const noexcept {
		return snapshot_received_;
	}

  private:
	std::map<std::uint64_t, NetworkObjectRecord> objects_;
	bool snapshot_received_ = false;
};

extern NetworkObjectStore network_object_store;

} // namespace vangers::network

#endif // VANGERS_NETWORK_OBJECT_STORE_H
