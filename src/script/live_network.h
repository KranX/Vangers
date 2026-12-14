#ifndef VANGERS_SCRIPT_LIVE_NETWORK_H
#define VANGERS_SCRIPT_LIVE_NETWORK_H

#include <cstdint>
#include <string>
#include <vector>

namespace vangers::script {

// Bridge between the script layer and the replicated mod-object channel. The
// script layer owns Lua parsing, queuing and limits; the network layer owns
// wire encoding, local access checks and transport. Keeping the structs
// plain keeps the script library independent from the network implementation.
enum class LiveNetworkPropertyType : std::uint8_t {
	Int = 1,
	Bool = 2,
	Text = 3,
};

struct LiveNetworkProperty {
	std::string name;
	LiveNetworkPropertyType type = LiveNetworkPropertyType::Int;
	std::int64_t int_value = 0;
	std::string text_value;
};

struct LiveNetworkObject {
	std::uint64_t id = 0;
	std::string object_type;
	std::uint16_t type_version = 1;
	std::uint8_t owner = 0;
	std::uint16_t world = 0;
	std::int32_t x = 0;
	std::int32_t y = 0;
	std::int16_t radius = 0;
	std::uint32_t revision = 0;
	// Set on OBJECT_CREATED so a pending ObjectCreation can bind the
	// server-assigned id. Zero for snapshots and updates.
	std::uint32_t client_seq = 0;
	std::string visible_to = "same_world";
	// Team id 0..255, or -1 for nil.
	int team = -1;
	std::vector<LiveNetworkProperty> properties;
};

struct LiveNetworkCreateRequest {
	std::string object_type;
	// 0 means "allocate one from the sink".
	std::uint32_t client_seq = 0;
	// 0 means "the sealed local version".
	std::uint16_t type_version = 0;
	// -1 means "the current world".
	int world = -1;
	std::int32_t x = 0;
	std::int32_t y = 0;
	std::int16_t radius = 0;
	std::string visible_to = "same_world";
	int team = -1;
	std::vector<LiveNetworkProperty> properties;
};

struct LiveNetworkUpdateRequest {
	std::uint64_t id = 0;
	// 0 means "the stored revision".
	std::uint32_t revision = 0;
	bool has_position = false;
	std::int32_t x = 0;
	std::int32_t y = 0;
	bool has_radius = false;
	std::int16_t radius = 0;
	bool has_visible_to = false;
	std::string visible_to;
	bool has_team = false;
	int team = -1;
	// Partial properties: entries present here override the stored record.
	std::vector<LiveNetworkProperty> properties;
};

// Asynchronous server rejection delivered to a pending ObjectCreation. The
// network layer maps OBJECT_REJECTED onto this plain immutable payload.
struct LiveNetworkRejection {
	std::uint32_t client_seq = 0;
	std::string code;
	std::string message;
};

enum class LiveNetworkEventKind {
	Created,
	Updated,
	Removed,
};

// High-level action request (chat, respawn, team, or a host-defined request).
// The payload stays opaque to the script layer; the host validates and maps it
// onto the active network protocol.
struct LiveNetworkAction {
	std::string action;
	std::string payload;
};

class LiveNetworkSink {
  public:
	virtual ~LiveNetworkSink() = default;

	// Full snapshot of the locally replicated objects. The caller filters.
	virtual std::vector<LiveNetworkObject> Objects() = 0;
	virtual bool SubmitCreate(const LiveNetworkCreateRequest &request, std::string *error) = 0;
	virtual bool SubmitUpdate(const LiveNetworkUpdateRequest &request, std::string *error) = 0;
	virtual bool SubmitDelete(std::uint64_t id, std::string *error) = 0;
	// Allocates the next create client sequence for ObjectCreation. Hosts that
	// do not implement async acknowledgements can keep the zero default.
	virtual std::uint32_t NextClientSequence() {
		return 0;
	}
	// Drains one queued action. Hosts that only implement object replication
	// can keep the default: the script queue is still cleared and the action is
	// reported as unsupported.
	virtual bool SubmitAction(const LiveNetworkAction &action, std::string *error) {
		(void)action;
		if (error != nullptr) {
			*error = "network actions are not supported";
		}
		return false;
	}
	// Local network identity. Side mods need the station and world to own,
	// filter and clean up their replicated objects without an active game
	// mode context. Defaults keep non-network hosts valid.
	virtual int LocalStation() const {
		return -1;
	}
	virtual int LocalWorld() const {
		return -1;
	}
	virtual int MapSizeX() const {
		return 0;
	}
	virtual int MapSizeY() const {
		return 0;
	}
};

} // namespace vangers::script

#endif // VANGERS_SCRIPT_LIVE_NETWORK_H
