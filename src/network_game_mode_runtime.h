#ifndef VANGERS_NETWORK_GAME_MODE_RUNTIME_H
#define VANGERS_NETWORK_GAME_MODE_RUNTIME_H

#include "network_object.h"

#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace vangers::script {
struct GameModeDefinition;
}

namespace vangers::network {

// World-facing context for one mode tick. The runtime is deliberately unaware
// of global legacy state: the network layer snapshots the current world, host
// flag and local player before calling it.
struct GameModeRuntimeContext {
	const vangers::script::GameModeDefinition *mode = nullptr;
	bool network_active = false;
	bool is_host = false;
	int world = -1;
	int local_station = 0;
	int map_size_x = 0;
	int map_size_y = 0;
	int local_x = 0;
	int local_y = 0;
	bool has_local_player = false;
};

// Transport seam used by the mode driver. The server never runs this code; it
// only exists on a client and forwards creates/updates to the relay.
class GameModeObjectBackend {
  public:
	virtual ~GameModeObjectBackend() = default;
	virtual std::uint32_t NextClientSequence() = 0;
	virtual bool ResolveType(
		const std::string &name,
		std::uint16_t *symbol,
		std::uint16_t *version
	) = 0;
	virtual bool CreateObject(const NetworkObjectCreateRequest &request) = 0;
	virtual bool UpdateObject(const NetworkObjectUpdateRequest &request) = 0;
	virtual const NetworkObjectRecord *FindObject(std::uint64_t id) const = 0;
	virtual std::vector<NetworkObjectRecord> Snapshot(std::uint16_t world) const = 0;
	// Every replicated record, regardless of world. Stage progress and shared
	// timers live outside the local player's current world.
	virtual std::vector<NetworkObjectRecord> SnapshotAll() const = 0;
	virtual std::uint64_t Now() const = 0;
	virtual void Log(const char *event, const std::string &message) = 0;
};

struct GameModePassEvent {
	bool passed = false;
	int checkpoint_index = -1;
	int next_checkpoint = -1;
	int x = 0;
	int y = 0;
};

// One-shot race-finish view. The runtime reports the completion and
// the descriptor values; the world layer applies the engine transition.
struct GameModeFinishEvent {
	bool finished = false;
	int passed_checkpoints = 0;
	int checkpoint_count = 0;
	std::string message;
	std::string action;
};

// Mode-scoped state machine for the networked checkpoint race. It owns
// checkpoint/progress object creation, expected-progress tracking, the compass
// target, spawn ring placement, pass detection and the one-shot finish report.
// The world layer applies the view descriptor but does not own race state.
class GameModeRuntime {
  public:
	void Reset();
	// Recomputes the deterministic cluster origin when the world changes.
	void WorldEnter(const GameModeRuntimeContext &context);
	// Lifecycle tick: retries pending progress, creates missing objects and
	// advances the expected checkpoint from the relayed progress record.
	void Tick(GameModeObjectBackend &backend, const GameModeRuntimeContext &context);
	// Consumes one replicated record as it arrives from the relay. Progress
	// records update the local pending/retry state immediately instead of
	// waiting for the next polling tick.
	void OnObjectChanged(
		const GameModeRuntimeContext &context,
		const NetworkObjectRecord &record
	);
	int ExpectedCheckpoint(
		GameModeObjectBackend &backend,
		const GameModeRuntimeContext &context
	) const;
	// Number of checkpoints passed in chain order, derived from the relayed
	// expected checkpoint. Returns the full count when the chain is finished.
	int PassedCheckpointCount(
		GameModeObjectBackend &backend,
		const GameModeRuntimeContext &context
	) const;
	// Passed count for any station from its replicated progress object, or -1
	// when the station has no progress record yet.
	int StationPassedCheckpointCount(
		GameModeObjectBackend &backend,
		const GameModeRuntimeContext &context,
		int station
	) const;
	bool Finished(
		GameModeObjectBackend &backend,
		const GameModeRuntimeContext &context
	) const;
	// Reports the finish exactly once per race/world. Returns true on the tick
	// that the chain becomes complete and fills the view event.
	bool PollFinish(
		GameModeObjectBackend &backend,
		const GameModeRuntimeContext &context,
		GameModeFinishEvent *event
	);
	int CompassTarget(
		GameModeObjectBackend &backend,
		const GameModeRuntimeContext &context,
		int *x,
		int *y,
		int *z,
		int *order_index,
		int *order_count,
		int *world = nullptr
	);
	bool SpawnPoint(
		GameModeObjectBackend &backend,
		const GameModeRuntimeContext &context,
		int *x,
		int *y
	);
	bool PassCheckpoint(
		GameModeObjectBackend &backend,
		const GameModeRuntimeContext &context,
		int checkpoint_index
	);
	bool CheckPass(
		GameModeObjectBackend &backend,
		const GameModeRuntimeContext &context,
		int x,
		int y,
		GameModePassEvent *event = nullptr
	);
	int CheckpointCount(const GameModeRuntimeContext &context) const;
	int OriginX() const noexcept {
		return origin_x_;
	}
	int OriginY() const noexcept {
		return origin_y_;
	}

  private:
	void EnsureOrigin(const GameModeRuntimeContext &context);
	void TickTimer(
		GameModeObjectBackend &backend,
		const GameModeRuntimeContext &context,
		const std::vector<NetworkObjectRecord> &snapshot
	);
	bool TimedRaceFinished(
		GameModeObjectBackend &backend,
		const GameModeRuntimeContext &context
	) const;

	int origin_x_ = 0;
	int origin_y_ = 0;
	int last_world_ = -1;
	int checkpoint_world_ = -1;
	std::uint32_t checkpoint_request_world_ = 0;
	bool checkpoint_request_armed_ = false;
	std::uint64_t checkpoint_request_ticks_ = 0;
	std::vector<std::uint32_t> checkpoint_client_sequences_;
	std::set<std::pair<std::string, int>> created_checkpoints_;
	std::uint32_t progress_client_seq_ = 0;
	std::uint32_t progress_request_world_ = 0;
	bool progress_request_armed_ = false;
	std::uint64_t progress_request_ticks_ = 0;
	std::uint32_t quant_tick_ = 0;
	bool pending_progress_ = false;
	NetworkObjectId pending_progress_id_;
	int pending_progress_next_ = -1;
	std::string pending_progress_stage_;
	std::uint64_t pending_progress_sent_ticks_ = 0;
	int last_pass_expected_ = -1;
	std::uint64_t last_pass_ticks_ = 0;
	bool finish_armed_ = false;
	bool finish_reported_ = false;
	std::uint64_t last_stage_advance_ticks_ = 0;
	std::uint32_t timer_client_seq_ = 0;
	std::uint32_t timer_request_world_ = 0;
	bool timer_request_armed_ = false;
	std::uint64_t timer_request_ticks_ = 0;
	bool timer_started_ = false;
	std::uint64_t timer_started_ticks_ = 0;
	std::uint64_t timer_base_ms_ = 0;
	std::uint64_t timer_last_update_ms_ = 0;
	int timer_remaining_ms_ = -1;
};

// Read-only progress view derived from replicated objects owned by Lua modes.
// Built-in Lua modes store the next expected checkpoint index in their
// progress object and create one checkpoint object per route point.
struct LuaModeCheckpointState {
	int total = 0;
	bool has_progress = false;
	int expected = 0;
	int passed = 0;
};

LuaModeCheckpointState ReadLuaModeCheckpointState(
	const std::vector<NetworkObjectRecord> &snapshot,
	const std::string &mode_name,
	const std::string &progress_field,
	std::uint16_t checkpoint_type_symbol,
	std::uint16_t progress_type_symbol,
	int fallback_total,
	int station
);

// Finds the replicated checkpoint at the zero-based route index.
bool FindLuaModeCheckpointCoordinates(
	const std::vector<NetworkObjectRecord> &snapshot,
	const std::string &mode_name,
	std::uint16_t checkpoint_type_symbol,
	int checkpoint_index,
	int *x,
	int *y
);

} // namespace vangers::network

#endif // VANGERS_NETWORK_GAME_MODE_RUNTIME_H
