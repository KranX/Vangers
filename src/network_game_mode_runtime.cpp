#include "network_game_mode_runtime.h"

#include "script/game_mode.h"

#include <algorithm>
#include <cstdlib>
#include <set>
#include <string_view>

namespace vangers::network {
namespace {

constexpr std::uint64_t kCheckpointRetryMs = 5000;
constexpr std::uint64_t kProgressCreateRetryMs = 1000;
constexpr std::uint64_t kProgressUpdateRetryMs = 1500;
constexpr std::uint32_t kQuantInterval = 30;

const NetworkGameConfigField *EntityField(
	const NetworkEntityRecord &record,
	std::string_view name
) {
	for (const NetworkGameConfigField &field : record.state) {
		if (field.name == name) {
			return &field;
		}
	}
	return nullptr;
}

std::string EntityText(const NetworkEntityRecord &record, std::string_view name) {
	const NetworkGameConfigField *field = EntityField(record, name);
	return field != nullptr && field->type == 3 ? field->text_value : std::string();
}

std::int64_t EntityInt(
	const NetworkEntityRecord &record,
	std::string_view name,
	std::int64_t fallback
) {
	const NetworkGameConfigField *field = EntityField(record, name);
	return field != nullptr && (field->type == 1 || field->type == 2) ? field->int_value : fallback;
}

void AddEntityInt(
	std::vector<NetworkGameConfigField> *state,
	std::string_view name,
	std::int64_t value
) {
	NetworkGameConfigField field;
	field.name = std::string(name);
	field.type = 1;
	field.int_value = value;
	state->push_back(std::move(field));
}

void AddEntityText(
	std::vector<NetworkGameConfigField> *state,
	std::string_view name,
	const std::string &value
) {
	NetworkGameConfigField field;
	field.name = std::string(name);
	field.type = 3;
	field.text_value = value;
	state->push_back(std::move(field));
}

bool IsModeEntity(
	const NetworkEntityRecord &record,
	const vangers::script::GameModeDefinition &mode,
	const std::string &role
) {
	return EntityText(record, "mode") == mode.name &&
		   EntityText(record, mode.role_field) == role;
}

const vangers::script::GameModeCheckpoint *FindCheckpoint(
	const vangers::script::GameModeDefinition &mode,
	int index
) {
	for (const vangers::script::GameModeCheckpoint &checkpoint : mode.checkpoints) {
		if (checkpoint.index == index) {
			return &checkpoint;
		}
	}
	return nullptr;
}

void CollectCheckpointOrder(
	const vangers::script::GameModeDefinition &mode,
	std::vector<const vangers::script::GameModeCheckpoint *> *order
) {
	order->clear();
	if (mode.checkpoints.empty()) {
		return;
	}
	std::vector<bool> visited(mode.checkpoints.size(), false);
	const vangers::script::GameModeCheckpoint *current = &mode.checkpoints.front();
	while (current != nullptr && order->size() < mode.checkpoints.size()) {
		const int index = static_cast<int>(current->index);
		bool seen = false;
		for (std::size_t i = 0; i < mode.checkpoints.size(); ++i) {
			if (mode.checkpoints[i].index == index) {
				if (visited[i]) {
					seen = true;
				} else {
					visited[i] = true;
				}
				break;
			}
		}
		if (seen) {
			break;
		}
		order->push_back(current);
		current = FindCheckpoint(mode, current->next);
	}
	// Keep malformed or disconnected chains visible instead of dropping rows.
	for (std::size_t i = 0; i < mode.checkpoints.size(); ++i) {
		if (!visited[i]) {
			visited[i] = true;
			order->push_back(&mode.checkpoints[i]);
		}
	}
}

int CyclicDelta(int value, int reference, int size) {
	if (size <= 0) {
		return value - reference;
	}
	const int delta = value - reference;
	const int absolute = std::abs(delta);
	const int wrapped = size - absolute;
	if (absolute <= wrapped) {
		return delta;
	}
	return delta < 0 ? delta + size : delta - size;
}

int CheckpointCountForExpected(
	const vangers::script::GameModeDefinition &mode,
	int expected
) {
	if (expected < 0) {
		return static_cast<int>(mode.checkpoints.size());
	}
	std::vector<const vangers::script::GameModeCheckpoint *> order;
	CollectCheckpointOrder(mode, &order);
	for (std::size_t i = 0; i < order.size(); ++i) {
		if (order[i]->index == expected) {
			return static_cast<int>(i);
		}
	}
	return 0;
}

bool SendProgressUpdate(
	GameModeEntityBackend &backend,
	const NetworkEntityRecord &record,
	const std::string &progress_field,
	int next_checkpoint
) {
	NetworkEntityUpdateRequest request;
	request.id = record.id;
	request.revision = record.revision;
	request.x = record.x;
	request.y = record.y;
	request.radius = record.radius;
	request.state = record.state;
	for (NetworkGameConfigField &field : request.state) {
		if (field.name == progress_field) {
			field.int_value = next_checkpoint;
		}
	}
	return backend.UpdateEntity(request);
}

} // namespace

void GameModeRuntime::Reset() {
	*this = GameModeRuntime{};
}

void GameModeRuntime::EnsureOrigin(const GameModeRuntimeContext &context) {
	if (last_world_ == context.world) {
		return;
	}
	last_world_ = context.world;
	// A new world has its own entity set, so a finished race must be re-armed.
	finish_armed_ = false;
	finish_reported_ = false;
	if (context.mode == nullptr) {
		origin_x_ = 0;
		origin_y_ = 0;
		return;
	}
	// Content checkpoints are authored around (0, 0). Offset the pattern so
	// its bounding box is centred on the world centre, keeping the checkpoint
	// cluster and the spawn ring in the same well-visible area of the map.
	int min_x = 0;
	int max_x = 0;
	int min_y = 0;
	int max_y = 0;
	if (!context.mode->checkpoints.empty()) {
		min_x = max_x = static_cast<int>(context.mode->checkpoints.front().x);
		min_y = max_y = static_cast<int>(context.mode->checkpoints.front().y);
		for (const vangers::script::GameModeCheckpoint &checkpoint :
			 context.mode->checkpoints) {
			min_x = std::min(min_x, static_cast<int>(checkpoint.x));
			max_x = std::max(max_x, static_cast<int>(checkpoint.x));
			min_y = std::min(min_y, static_cast<int>(checkpoint.y));
			max_y = std::max(max_y, static_cast<int>(checkpoint.y));
		}
	}
	origin_x_ = context.map_size_x / 2 - (min_x + max_x) / 2;
	origin_y_ = context.map_size_y / 2 - (min_y + max_y) / 2;
}

void GameModeRuntime::WorldEnter(const GameModeRuntimeContext &context) {
	if (context.mode == nullptr) {
		return;
	}
	EnsureOrigin(context);
}

void GameModeRuntime::Tick(
	GameModeEntityBackend &backend,
	const GameModeRuntimeContext &context
) {
	const vangers::script::GameModeDefinition *mode = context.mode;
	if (mode == nullptr || mode->checkpoints.empty()) {
		return;
	}
	if (!context.network_active || context.world < 0 || !context.has_local_player) {
		return;
	}
	WorldEnter(context);

	if (pending_progress_) {
		const int current_expected = ExpectedCheckpoint(backend, context);
		const std::uint64_t now = backend.Now();
		if (current_expected == pending_progress_next_) {
			pending_progress_ = false;
		} else if (now - pending_progress_sent_ticks_ >= kProgressUpdateRetryMs) {
			const NetworkEntityRecord *record =
				backend.FindEntity(pending_progress_id_.ToU64());
			if (record != nullptr &&
				SendProgressUpdate(
					backend,
					*record,
					mode->progress_field,
					pending_progress_next_
				)) {
				pending_progress_sent_ticks_ = now;
			}
		}
	}

	if (++quant_tick_ % kQuantInterval != 0) {
		return;
	}

	const std::vector<NetworkEntityRecord> snapshot =
		backend.Snapshot(static_cast<std::uint16_t>(context.world));
	bool has_progress = false;
	std::set<int> found_checkpoints;
	for (const NetworkEntityRecord &record : snapshot) {
		if (!IsModeEntity(record, *mode, mode->checkpoint_role) &&
			!IsModeEntity(record, *mode, mode->progress_role)) {
			continue;
		}
		if (IsModeEntity(record, *mode, mode->checkpoint_role)) {
			found_checkpoints.insert(
				static_cast<int>(EntityInt(record, "checkpoint_index", -1))
			);
		}
		if (IsModeEntity(record, *mode, mode->progress_role) &&
			record.owner == static_cast<std::uint8_t>(context.local_station)) {
			has_progress = true;
		}
	}
	bool has_checkpoints = true;
	for (const vangers::script::GameModeCheckpoint &checkpoint : mode->checkpoints) {
		if (found_checkpoints.find(checkpoint.index) == found_checkpoints.end()) {
			has_checkpoints = false;
			break;
		}
	}

	if (has_checkpoints) {
		checkpoint_request_world_ = 0;
		checkpoint_request_armed_ = false;
		checkpoint_request_ticks_ = 0;
	}
	if (has_progress) {
		progress_request_world_ = 0;
		progress_request_armed_ = false;
		progress_request_ticks_ = 0;
	}

	if (context.is_host && !has_checkpoints) {
		const std::uint64_t now = backend.Now();
		if (checkpoint_request_armed_ &&
			checkpoint_request_world_ == static_cast<std::uint32_t>(context.world) &&
			now - checkpoint_request_ticks_ < kCheckpointRetryMs) {
			return;
		}
		std::uint16_t symbol = 0;
		std::uint16_t version = 0;
		if (!backend.ResolveType(mode->checkpoint_type, &symbol, &version)) {
			backend.Log(
				"GAME_MODE",
				"result=no_checkpoint_type type=" + mode->checkpoint_type
			);
			return;
		}
		// Keep one stable create sequence per checkpoint. A partial failure
		// then retries idempotently instead of duplicating the checkpoints
		// that already reached the relay.
		if (checkpoint_client_sequences_.size() != mode->checkpoints.size()) {
			checkpoint_client_sequences_.assign(mode->checkpoints.size(), 0);
		}
		checkpoint_request_world_ = static_cast<std::uint32_t>(context.world);
		checkpoint_request_armed_ = true;
		checkpoint_request_ticks_ = now;
		for (std::size_t i = 0; i < mode->checkpoints.size(); ++i) {
			const vangers::script::GameModeCheckpoint &checkpoint =
				mode->checkpoints[i];
			// A partial failure retries only the missing checkpoints, and a
			// newly promoted host does not duplicate records created by the
			// previous host.
			if (found_checkpoints.find(checkpoint.index) != found_checkpoints.end()) {
				continue;
			}
			if (checkpoint_client_sequences_[i] == 0) {
				checkpoint_client_sequences_[i] = backend.NextClientSequence();
			}
			NetworkEntityCreateRequest request;
			request.client_seq = checkpoint_client_sequences_[i];
			request.type_symbol = symbol;
			request.type_version = version;
			request.world = static_cast<std::uint16_t>(context.world);
			request.x = origin_x_ + checkpoint.x;
			request.y = origin_y_ + checkpoint.y;
			request.radius = 16;
			AddEntityText(&request.state, "mode", mode->name);
			AddEntityText(&request.state, mode->role_field, mode->checkpoint_role);
			AddEntityText(&request.state, "visibility", "world");
			AddEntityInt(&request.state, "checkpoint_index", checkpoint.index);
			AddEntityInt(&request.state, "next", checkpoint.next);
			AddEntityInt(&request.state, "origin_x", origin_x_);
			AddEntityInt(&request.state, "origin_y", origin_y_);
			AddEntityInt(&request.state, "z", 128);
			AddEntityInt(
				&request.state,
				"scale_percent",
				mode->presentation.checkpoint_scale_percent
			);
			AddEntityText(
				&request.state,
				"label",
				mode->presentation.label_prefix + std::to_string(checkpoint.index + 1)
			);
			AddEntityText(&request.state, "model", mode->presentation.checkpoint_model);
			if (!backend.CreateEntity(request)) {
				backend.Log(
					"GAME_MODE",
					"result=checkpoint_create_failed index=" +
						std::to_string(checkpoint.index)
				);
				return;
			}
		}
		checkpoint_world_ = context.world;
		backend.Log(
			"GAME_MODE",
			"result=checkpoints_created mode=" + mode->name +
				" count=" + std::to_string(mode->checkpoints.size()) +
				" origin=" + std::to_string(origin_x_) + "," +
				std::to_string(origin_y_)
		);
		return;
	}

	if (!has_progress) {
		const std::uint64_t now = backend.Now();
		if (progress_request_armed_ &&
			progress_request_world_ == static_cast<std::uint32_t>(context.world) &&
			now - progress_request_ticks_ < kProgressCreateRetryMs) {
			return;
		}
		std::uint16_t symbol = 0;
		std::uint16_t version = 0;
		if (!backend.ResolveType(mode->checkpoint_type, &symbol, &version)) {
			return;
		}
		if (progress_client_seq_ == 0) {
			progress_client_seq_ = backend.NextClientSequence();
		}
		NetworkEntityCreateRequest request;
		request.client_seq = progress_client_seq_;
		request.type_symbol = symbol;
		request.type_version = version;
		request.world = static_cast<std::uint16_t>(context.world);
		request.x = context.local_x;
		request.y = context.local_y;
		request.radius = 1;
		AddEntityText(&request.state, "mode", mode->name);
		AddEntityText(&request.state, mode->role_field, mode->progress_role);
		AddEntityText(&request.state, "visibility", "owner");
		AddEntityInt(&request.state, mode->progress_field, 0);
		progress_request_world_ = static_cast<std::uint32_t>(context.world);
		progress_request_armed_ = true;
		progress_request_ticks_ = now;
		if (backend.CreateEntity(request)) {
			backend.Log(
				"GAME_MODE", "result=progress_created mode=" + mode->name
			);
		}
	}
}

void GameModeRuntime::OnEntityChanged(
	const GameModeRuntimeContext &context,
	const NetworkEntityRecord &record
) {
	if (context.mode == nullptr) {
		return;
	}
	if (!IsModeEntity(record, *context.mode, context.mode->progress_role) ||
		record.world != static_cast<std::uint16_t>(context.world) ||
		record.owner != static_cast<std::uint8_t>(context.local_station)) {
		return;
	}
	progress_request_world_ = 0;
	progress_request_armed_ = false;
	if (!pending_progress_) {
		return;
	}
	const int expected =
		static_cast<int>(EntityInt(record, context.mode->progress_field, -1));
	if (expected == pending_progress_next_) {
		pending_progress_ = false;
	}
}

int GameModeRuntime::ExpectedCheckpoint(
	GameModeEntityBackend &backend,
	const GameModeRuntimeContext &context
) const {
	if (context.mode == nullptr) {
		return -1;
	}
	const std::vector<NetworkEntityRecord> snapshot =
		backend.Snapshot(static_cast<std::uint16_t>(context.world));
	for (const NetworkEntityRecord &record : snapshot) {
		if (IsModeEntity(record, *context.mode, context.mode->progress_role) &&
			record.owner == static_cast<std::uint8_t>(context.local_station)) {
			return static_cast<int>(EntityInt(record, context.mode->progress_field, 0));
		}
	}
	return 0;
}

bool GameModeRuntime::Finished(
	GameModeEntityBackend &backend,
	const GameModeRuntimeContext &context
) const {
	return context.mode != nullptr && ExpectedCheckpoint(backend, context) < 0;
}

bool GameModeRuntime::PollFinish(
	GameModeEntityBackend &backend,
	const GameModeRuntimeContext &context,
	GameModeFinishEvent *event
) {
	if (event != nullptr) {
		*event = GameModeFinishEvent{};
	}
	const vangers::script::GameModeDefinition *mode = context.mode;
	if (mode == nullptr || mode->checkpoints.empty() || !context.network_active ||
		context.world < 0 || !context.has_local_player) {
		return false;
	}
	WorldEnter(context);
	const int expected = ExpectedCheckpoint(backend, context);
	if (expected >= 0) {
		finish_armed_ = true;
		finish_reported_ = false;
		return false;
	}
	if (!finish_armed_ || finish_reported_) {
		return false;
	}
	finish_reported_ = true;
	if (event != nullptr) {
		event->finished = true;
		event->passed_checkpoints = static_cast<int>(mode->checkpoints.size());
		event->checkpoint_count = event->passed_checkpoints;
		event->message = mode->presentation.finish.message;
		event->action = mode->presentation.finish.action;
	}
	return true;
}

int GameModeRuntime::PassedCheckpointCount(
	GameModeEntityBackend &backend,
	const GameModeRuntimeContext &context
) const {
	if (context.mode == nullptr) {
		return 0;
	}
	int expected = ExpectedCheckpoint(backend, context);
	// The local store lags until the relay echoes the update. While a pass is
	// pending, its target is the authoritative count for local statistics.
	if (pending_progress_) {
		expected = pending_progress_next_;
	}
	return CheckpointCountForExpected(*context.mode, expected);
}

int GameModeRuntime::StationPassedCheckpointCount(
	GameModeEntityBackend &backend,
	const GameModeRuntimeContext &context,
	int station
) const {
	if (context.mode == nullptr) {
		return -1;
	}
	const std::vector<NetworkEntityRecord> snapshot =
		backend.Snapshot(static_cast<std::uint16_t>(context.world));
	for (const NetworkEntityRecord &record : snapshot) {
		if (!IsModeEntity(record, *context.mode, context.mode->progress_role) ||
			record.owner != static_cast<std::uint8_t>(station)) {
			continue;
		}
		const int expected =
			static_cast<int>(EntityInt(record, context.mode->progress_field, 0));
		return CheckpointCountForExpected(*context.mode, expected);
	}
	return -1;
}

int GameModeRuntime::CompassTarget(
	GameModeEntityBackend &backend,
	const GameModeRuntimeContext &context,
	int *x,
	int *y,
	int *z,
	int *order_index,
	int *order_count
) {
	const vangers::script::GameModeDefinition *mode = context.mode;
	if (mode == nullptr || mode->checkpoints.empty() || x == nullptr || y == nullptr ||
		z == nullptr || order_index == nullptr || order_count == nullptr) {
		return -1;
	}
	WorldEnter(context);
	std::vector<const vangers::script::GameModeCheckpoint *> order;
	CollectCheckpointOrder(*mode, &order);
	*order_count = static_cast<int>(order.size());
	*order_index = static_cast<int>(order.size());
	if (order.empty()) {
		return -1;
	}

	int origin_x = origin_x_;
	int origin_y = origin_y_;
	const std::vector<NetworkEntityRecord> snapshot =
		backend.Snapshot(static_cast<std::uint16_t>(context.world));
	for (const NetworkEntityRecord &record : snapshot) {
		if (!IsModeEntity(record, *mode, mode->checkpoint_role)) {
			continue;
		}
		origin_x = static_cast<int>(EntityInt(record, "origin_x", origin_x));
		origin_y = static_cast<int>(EntityInt(record, "origin_y", origin_y));
	}

	const int expected = ExpectedCheckpoint(backend, context);
	if (expected < 0) {
		return 0;
	}
	for (std::size_t i = 0; i < order.size(); ++i) {
		const vangers::script::GameModeCheckpoint &checkpoint = *order[i];
		if (checkpoint.index != expected) {
			continue;
		}
		int target_x = origin_x + checkpoint.x;
		int target_y = origin_y + checkpoint.y;
		int target_z = 32;
		for (const NetworkEntityRecord &record : snapshot) {
			if (!IsModeEntity(record, *mode, mode->checkpoint_role) ||
				static_cast<int>(EntityInt(record, "checkpoint_index", -1)) != expected) {
				continue;
			}
			target_x = record.x;
			target_y = record.y;
			target_z = static_cast<int>(EntityInt(record, "z", 0)) + 32;
			break;
		}
		*x = target_x;
		*y = target_y;
		*z = target_z;
		*order_index = static_cast<int>(i);
		return 1;
	}
	return 0;
}

bool GameModeRuntime::SpawnPoint(
	GameModeEntityBackend &backend,
	const GameModeRuntimeContext &context,
	int *x,
	int *y
) {
	if (x == nullptr || y == nullptr || context.mode == nullptr ||
		context.mode->checkpoints.empty() || context.mode->spawn_radius <= 0) {
		return false;
	}
	if (!context.network_active || context.world < 0 || !context.has_local_player) {
		return false;
	}
	WorldEnter(context);

	if (checkpoint_world_ >= 0 && context.world != checkpoint_world_) {
		return false;
	}
	int origin_x = origin_x_;
	int origin_y = origin_y_;
	const std::vector<NetworkEntityRecord> snapshot =
		backend.Snapshot(static_cast<std::uint16_t>(context.world));
	for (const NetworkEntityRecord &record : snapshot) {
		if (IsModeEntity(record, *context.mode, context.mode->checkpoint_role)) {
			origin_x = static_cast<int>(EntityInt(record, "origin_x", origin_x));
			origin_y = static_cast<int>(EntityInt(record, "origin_y", origin_y));
			break;
		}
	}

	const int slots = std::max(1, context.mode->spawn_ring_slots);
	const int slot = (context.local_station > 0 ? context.local_station - 1 : 0) % slots;
	const vangers::script::GameModeSpawnPoint point =
		vangers::script::GameModeRingSpawn(*context.mode, slot);
	*x = origin_x + point.x;
	*y = origin_y + point.y;
	backend.Log(
		"GAME_MODE",
		"result=spawn mode=" + context.mode->name +
			" slot=" + std::to_string(slot) +
			" x=" + std::to_string(*x) + " y=" + std::to_string(*y) +
			" origin=" + std::to_string(origin_x) + "," +
			std::to_string(origin_y)
	);
	return true;
}

bool GameModeRuntime::PassCheckpoint(
	GameModeEntityBackend &backend,
	const GameModeRuntimeContext &context,
	int checkpoint_index
) {
	const vangers::script::GameModeDefinition *mode = context.mode;
	if (mode == nullptr || !context.network_active) {
		return false;
	}
	if (ExpectedCheckpoint(backend, context) != checkpoint_index) {
		return false;
	}
	const vangers::script::GameModeCheckpoint *definition =
		FindCheckpoint(*mode, checkpoint_index);
	if (definition == nullptr) {
		return false;
	}

	const std::vector<NetworkEntityRecord> snapshot =
		backend.Snapshot(static_cast<std::uint16_t>(context.world));
	for (const NetworkEntityRecord &record : snapshot) {
		if (!IsModeEntity(record, *mode, mode->progress_role) ||
			record.owner != static_cast<std::uint8_t>(context.local_station)) {
			continue;
		}
		if (SendProgressUpdate(backend, record, mode->progress_field, definition->next)) {
			pending_progress_ = true;
			pending_progress_id_ = record.id;
			pending_progress_next_ = definition->next;
			pending_progress_sent_ticks_ = backend.Now();
			backend.Log(
				"GAME_MODE",
				"result=checkpoint_passed mode=" + mode->name +
					" index=" + std::to_string(checkpoint_index) +
					" next=" + std::to_string(definition->next)
			);
			return true;
		}
	}
	return false;
}

bool GameModeRuntime::CheckPass(
	GameModeEntityBackend &backend,
	const GameModeRuntimeContext &context,
	int x,
	int y,
	GameModePassEvent *event
) {
	if (event != nullptr) {
		*event = GameModePassEvent{};
	}
	if (!context.network_active || context.world < 0 || context.mode == nullptr ||
		context.mode->checkpoints.empty()) {
		return false;
	}
	const int expected = ExpectedCheckpoint(backend, context);
	if (expected < 0) {
		return false;
	}
	const std::uint64_t now = backend.Now();
	if (expected == last_pass_expected_ && now - last_pass_ticks_ < 1000) {
		return false;
	}
	const std::vector<NetworkEntityRecord> snapshot =
		backend.Snapshot(static_cast<std::uint16_t>(context.world));
	for (const NetworkEntityRecord &record : snapshot) {
		if (!IsModeEntity(record, *context.mode, context.mode->checkpoint_role)) {
			continue;
		}
		if (static_cast<int>(EntityInt(record, "checkpoint_index", -1)) != expected) {
			continue;
		}
		const int dx = CyclicDelta(x, record.x, context.map_size_x);
		const int dy = CyclicDelta(y, record.y, context.map_size_y);
		if (dx * dx + dy * dy <= context.mode->pass_radius * context.mode->pass_radius &&
			PassCheckpoint(backend, context, expected)) {
			last_pass_expected_ = expected;
			last_pass_ticks_ = now;
			if (event != nullptr) {
				const vangers::script::GameModeCheckpoint *definition =
					FindCheckpoint(*context.mode, expected);
				event->passed = true;
				event->checkpoint_index = expected;
				event->next_checkpoint = definition != nullptr ? definition->next : -1;
				event->x = record.x;
				event->y = record.y;
			}
			return true;
		}
		return false;
	}
	return false;
}

int GameModeRuntime::CheckpointCount(const GameModeRuntimeContext &context) const {
	return context.mode != nullptr ? static_cast<int>(context.mode->checkpoints.size()) : 0;
}

} // namespace vangers::network
