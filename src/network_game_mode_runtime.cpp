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

const NetworkObjectProperty *ObjectField(
	const NetworkObjectRecord &record,
	std::string_view name
) {
	for (const NetworkObjectProperty &field : record.properties) {
		if (field.name == name) {
			return &field;
		}
	}
	return nullptr;
}

std::string ObjectText(const NetworkObjectRecord &record, std::string_view name) {
	const NetworkObjectProperty *field = ObjectField(record, name);
	return field != nullptr && field->type == 3 ? field->text_value : std::string();
}

std::int64_t EntityInt(
	const NetworkObjectRecord &record,
	std::string_view name,
	std::int64_t fallback
) {
	const NetworkObjectProperty *field = ObjectField(record, name);
	return field != nullptr && (field->type == 1 || field->type == 2) ? field->int_value : fallback;
}

void AddEntityInt(
	std::vector<NetworkObjectProperty> *state,
	std::string_view name,
	std::int64_t value
) {
	NetworkObjectProperty field;
	field.name = std::string(name);
	field.type = 1;
	field.int_value = value;
	state->push_back(std::move(field));
}

void AddObjectText(
	std::vector<NetworkObjectProperty> *state,
	std::string_view name,
	const std::string &value
) {
	NetworkObjectProperty field;
	field.name = std::string(name);
	field.type = 3;
	field.text_value = value;
	state->push_back(std::move(field));
}

bool IsModeObject(
	const NetworkObjectRecord &record,
	const vangers::script::GameModeDefinition &mode,
	const std::string &slot
) {
	return ObjectText(record, "mode") == mode.name &&
		   ObjectText(record, mode.slot_field) == slot;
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

const vangers::script::GameModeCheckpoint *FindCheckpoint(
	const vangers::script::GameModeStage &stage,
	int index
) {
	for (const vangers::script::GameModeCheckpoint &checkpoint : stage.checkpoints) {
		if (checkpoint.index == index) {
			return &checkpoint;
		}
	}
	return nullptr;
}

vangers::script::GameModeStage StageForProgress(
	const vangers::script::GameModeDefinition &mode,
	const std::string &stage_name,
	int context_world
) {
	if (mode.stages.empty()) {
		return vangers::script::GameModeFlatStage(mode, context_world);
	}
	const vangers::script::GameModeStage *stage =
		vangers::script::FindGameModeStage(mode, stage_name);
	if (stage == nullptr) {
		stage = vangers::script::GameModeStartStage(mode);
	}
	if (stage == nullptr) {
		return vangers::script::GameModeFlatStage(mode, context_world);
	}
	vangers::script::GameModeStage copy = *stage;
	if (copy.world < 0) {
		copy.world = context_world;
	}
	return copy;
}

int StageWorld(const vangers::script::GameModeStage &stage, int context_world) {
	return stage.world >= 0 ? stage.world : context_world;
}

const vangers::script::GameModeStageTransition *StageTransition(
	const vangers::script::GameModeDefinition &mode,
	const std::string &stage_name
) {
	for (const vangers::script::GameModeStageTransition &transition :
		 mode.stage_transitions) {
		if (transition.from == stage_name) {
			return &transition;
		}
	}
	return nullptr;
}

const NetworkObjectRecord *FindOwnedProgress(
	const std::vector<NetworkObjectRecord> &snapshot,
	const vangers::script::GameModeDefinition &mode,
	int station
) {
	for (const NetworkObjectRecord &record : snapshot) {
		if (IsModeObject(record, mode, mode.progress_slot) &&
			record.owner == static_cast<std::uint8_t>(station)) {
			return &record;
		}
	}
	return nullptr;
}

const NetworkObjectRecord *FindCheckpointRecord(
	const std::vector<NetworkObjectRecord> &snapshot,
	const vangers::script::GameModeDefinition &mode,
	const std::string &stage_name,
	int checkpoint_index
) {
	for (const NetworkObjectRecord &record : snapshot) {
		if (!IsModeObject(record, mode, mode.checkpoint_slot)) {
			continue;
		}
		if (ObjectText(record, "stage") != stage_name) {
			continue;
		}
		if (static_cast<int>(EntityInt(record, "checkpoint_index", -1)) !=
			checkpoint_index) {
			continue;
		}
		return &record;
	}
	return nullptr;
}

const NetworkObjectRecord *FindTimerRecord(
	const std::vector<NetworkObjectRecord> &snapshot,
	const vangers::script::GameModeDefinition &mode
) {
	for (const NetworkObjectRecord &record : snapshot) {
		if (IsModeObject(record, mode, mode.timer_slot)) {
			return &record;
		}
	}
	return nullptr;
}

int StageRouteSize(const vangers::script::GameModeStage &stage) {
	return static_cast<int>(vangers::script::GameModeCheckpointOrder(stage).size());
}

void ComputeStageOrigin(
	const vangers::script::GameModeStage &stage,
	int map_size_x,
	int map_size_y,
	int *origin_x,
	int *origin_y
) {
	int min_x = 0;
	int max_x = 0;
	int min_y = 0;
	int max_y = 0;
	if (!stage.checkpoints.empty()) {
		min_x = max_x = static_cast<int>(stage.checkpoints.front().x);
		min_y = max_y = static_cast<int>(stage.checkpoints.front().y);
		for (const vangers::script::GameModeCheckpoint &checkpoint : stage.checkpoints) {
			min_x = std::min(min_x, static_cast<int>(checkpoint.x));
			max_x = std::max(max_x, static_cast<int>(checkpoint.x));
			min_y = std::min(min_y, static_cast<int>(checkpoint.y));
			max_y = std::max(max_y, static_cast<int>(checkpoint.y));
		}
	}
	*origin_x = map_size_x / 2 - (min_x + max_x) / 2;
	*origin_y = map_size_y / 2 - (min_y + max_y) / 2;
}

int StageStartExpected(const vangers::script::GameModeStage &stage) {
	return stage.checkpoints.empty() ? -1 : 0;
}

int StagePassedCount(const vangers::script::GameModeStage &stage, int expected) {
	if (expected < 0) {
		return StageRouteSize(stage);
	}
	const std::vector<int> order = vangers::script::GameModeCheckpointOrder(stage);
	for (std::size_t i = 0; i < order.size(); ++i) {
		if (order[i] == expected) {
			return static_cast<int>(i);
		}
	}
	return 0;
}

int CompletedStageCount(
	const vangers::script::GameModeDefinition &mode,
	const std::string &stage_name
) {
	if (mode.stages.empty()) {
		return 0;
	}
	int completed = 0;
	for (const vangers::script::GameModeStage &stage : mode.stages) {
		if (stage.name == stage_name) {
			break;
		}
		completed += StageRouteSize(stage);
	}
	return completed;
}

void CollectCheckpointOrder(
	const vangers::script::GameModeStage &stage,
	std::vector<const vangers::script::GameModeCheckpoint *> *order
) {
	order->clear();
	for (int index : vangers::script::GameModeCheckpointOrder(stage)) {
		const vangers::script::GameModeCheckpoint *checkpoint = FindCheckpoint(stage, index);
		if (checkpoint != nullptr) {
			order->push_back(checkpoint);
		}
	}
}

void CollectCheckpointOrder(
	const vangers::script::GameModeDefinition &mode,
	std::vector<const vangers::script::GameModeCheckpoint *> *order
) {
	CollectCheckpointOrder(vangers::script::GameModeFlatStage(mode, -1), order);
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
	const vangers::script::GameModeStage &stage,
	int expected
) {
	if (expected < 0) {
		return StageRouteSize(stage);
	}
	std::vector<const vangers::script::GameModeCheckpoint *> order;
	CollectCheckpointOrder(stage, &order);
	for (std::size_t i = 0; i < order.size(); ++i) {
		if (order[i]->index == expected) {
			return static_cast<int>(i);
		}
	}
	return 0;
}

int CheckpointCountForExpected(
	const vangers::script::GameModeDefinition &mode,
	int expected
) {
	return CheckpointCountForExpected(
		vangers::script::GameModeFlatStage(mode, -1), expected
	);
}

bool SendProgressUpdate(
	GameModeObjectBackend &backend,
	const NetworkObjectRecord &record,
	const std::string &progress_field,
	int next_checkpoint,
	const std::string &stage_name,
	bool update_stage
) {
	NetworkObjectUpdateRequest request;
	request.id = record.id;
	request.revision = record.revision;
	request.x = record.x;
	request.y = record.y;
	request.radius = record.radius;
	request.visible_to = record.visible_to;
	request.team = record.team;
	request.properties = record.properties;
	for (NetworkObjectProperty &field : request.properties) {
		if (field.name == progress_field) {
			field.int_value = next_checkpoint;
		}
		if (update_stage && field.name == "stage") {
			field.type = 3;
			field.text_value = stage_name;
		}
	}
	return backend.UpdateObject(request);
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
	const vangers::script::GameModeStage *start_stage =
		context.mode->stages.empty()
			? nullptr
			: vangers::script::GameModeStartStage(*context.mode);
	const std::vector<vangers::script::GameModeCheckpoint> *checkpoints =
		start_stage != nullptr ? &start_stage->checkpoints : &context.mode->checkpoints;
	if (!checkpoints->empty()) {
		min_x = max_x = static_cast<int>(checkpoints->front().x);
		min_y = max_y = static_cast<int>(checkpoints->front().y);
		for (const vangers::script::GameModeCheckpoint &checkpoint : *checkpoints) {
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

bool GameModeRuntime::TimedRaceFinished(
	GameModeObjectBackend &backend,
	const GameModeRuntimeContext &context
) const {
	if (context.mode == nullptr || context.mode->kind != "timed_race") {
		return false;
	}
	const std::vector<NetworkObjectRecord> all = backend.SnapshotAll();
	const NetworkObjectRecord *timer = FindTimerRecord(all, *context.mode);
	if (timer == nullptr) {
		return false;
	}
	return EntityInt(*timer, context.mode->timer_field, 0) <= 0;
}

void GameModeRuntime::TickTimer(
	GameModeObjectBackend &backend,
	const GameModeRuntimeContext &context,
	const std::vector<NetworkObjectRecord> &snapshot
) {
	const vangers::script::GameModeDefinition *mode = context.mode;
	if (mode == nullptr || mode->kind != "timed_race") {
		return;
	}
	const int limit_ms = mode->time_limit_seconds * 1000;
	const std::uint64_t now = backend.Now();
	const NetworkObjectRecord *timer = FindTimerRecord(snapshot, *mode);
	if (timer == nullptr) {
		timer_remaining_ms_ = limit_ms;
		if (!context.is_host) {
			return;
		}
		if (timer_request_armed_ &&
			now - timer_request_ticks_ < kProgressCreateRetryMs) {
			return;
		}
		std::uint16_t symbol = 0;
		std::uint16_t version = 0;
		if (!backend.ResolveType(mode->timer_object_type, &symbol, &version)) {
			backend.Log("GAME_MODE", "result=no_timer_object_type type=" + mode->timer_object_type);
			return;
		}
		if (timer_client_seq_ == 0) {
			timer_client_seq_ = backend.NextClientSequence();
		}
		int timer_world = context.world;
		if (!mode->stages.empty()) {
			const vangers::script::GameModeStage *start =
				vangers::script::GameModeStartStage(*mode);
			if (start != nullptr) {
				timer_world = start->world >= 0 ? start->world : context.world;
			}
		}
		NetworkObjectCreateRequest request;
		request.client_seq = timer_client_seq_;
		request.type_symbol = symbol;
		request.type_version = version;
		request.world = static_cast<std::uint16_t>(timer_world);
		request.x = context.map_size_x / 2;
		request.y = context.map_size_y / 2;
		request.radius = 1;
		request.visible_to = NetworkObjectVisibility::Everyone;
		AddObjectText(&request.properties, "mode", mode->name);
		AddObjectText(&request.properties, mode->slot_field, mode->timer_slot);
		AddObjectText(&request.properties, "visibility", "global");
		AddEntityInt(&request.properties, mode->timer_field, limit_ms);
		AddEntityInt(&request.properties, "limit_ms", limit_ms);
		timer_request_world_ = static_cast<std::uint32_t>(context.world);
		timer_request_armed_ = true;
		timer_request_ticks_ = now;
		if (backend.CreateObject(request)) {
			timer_started_ = true;
			timer_started_ticks_ = now;
			timer_base_ms_ = static_cast<std::uint64_t>(limit_ms);
			timer_remaining_ms_ = limit_ms;
			backend.Log(
				"GAME_MODE",
				"result=timer_created mode=" + mode->name +
					" limit_ms=" + std::to_string(limit_ms)
			);
		}
		return;
	}

	const int remaining =
		static_cast<int>(EntityInt(*timer, mode->timer_field, 0));
	timer_remaining_ms_ = remaining;
	if (!context.is_host) {
		return;
	}
	if (!timer_started_) {
		timer_started_ = true;
		timer_started_ticks_ = now;
		timer_base_ms_ = static_cast<std::uint64_t>(remaining);
		timer_last_update_ms_ = now;
	}
	const std::uint64_t elapsed = now - timer_started_ticks_;
	int next = elapsed >= timer_base_ms_
				   ? 0
				   : static_cast<int>(timer_base_ms_ - elapsed);
	if (next > limit_ms) {
		next = limit_ms;
	}
	if (next != remaining && (next == 0 || remaining - next >= 1000)) {
		NetworkObjectUpdateRequest request;
		request.id = timer->id;
		request.revision = timer->revision;
		request.x = timer->x;
		request.y = timer->y;
		request.radius = timer->radius;
		request.visible_to = timer->visible_to;
		request.team = timer->team;
		request.properties = timer->properties;
		for (NetworkObjectProperty &field : request.properties) {
			if (field.name == mode->timer_field) {
				field.int_value = next;
			}
		}
		if (backend.UpdateObject(request)) {
			timer_last_update_ms_ = now;
		}
	}
	if (next == 0) {
		timer_remaining_ms_ = 0;
	}
}

void GameModeRuntime::Tick(
	GameModeObjectBackend &backend,
	const GameModeRuntimeContext &context
) {
	const vangers::script::GameModeDefinition *mode = context.mode;
	if (mode == nullptr) {
		return;
	}
	if (!context.network_active || context.world < 0 || !context.has_local_player) {
		return;
	}
	WorldEnter(context);

	const std::vector<NetworkObjectRecord> all = backend.SnapshotAll();
	const NetworkObjectRecord *progress =
		FindOwnedProgress(all, *mode, context.local_station);
	const std::string progress_stage =
		progress != nullptr ? ObjectText(*progress, "stage") : std::string();
	vangers::script::GameModeStage stage = StageForProgress(*mode, progress_stage, context.world);
	TickTimer(backend, context, all);

	if (pending_progress_) {
		const int current_expected =
			progress != nullptr ? static_cast<int>(EntityInt(*progress, mode->progress_field, 0))
								: 0;
		const std::string current_stage =
			progress != nullptr ? ObjectText(*progress, "stage") : std::string();
		const std::uint64_t now = backend.Now();
		if (current_expected == pending_progress_next_ &&
			current_stage == pending_progress_stage_) {
			pending_progress_ = false;
		} else if (now - pending_progress_sent_ticks_ >= kProgressUpdateRetryMs) {
			const NetworkObjectRecord *record =
				backend.FindObject(pending_progress_id_.ToU64());
			if (record != nullptr &&
				SendProgressUpdate(
					backend,
					*record,
					mode->progress_field,
					pending_progress_next_,
					pending_progress_stage_,
					!mode->stages.empty()
				)) {
				pending_progress_sent_ticks_ = now;
			}
		}
	}

	// A completed stage with a declared transition advances the local
	// progress record instead of finishing the mode.
	if (!pending_progress_ && progress != nullptr) {
		const int expected =
			static_cast<int>(EntityInt(*progress, mode->progress_field, 0));
		const vangers::script::GameModeStageTransition *transition =
			StageTransition(*mode, stage.name);
		const std::uint64_t now = backend.Now();
		if (expected < 0 && transition != nullptr &&
			(last_stage_advance_ticks_ == 0 ||
			 now - last_stage_advance_ticks_ >= kProgressUpdateRetryMs)) {
			last_stage_advance_ticks_ = now;
			const vangers::script::GameModeStage *next_stage =
				vangers::script::FindGameModeStage(*mode, transition->to);
			if (next_stage != nullptr) {
				vangers::script::GameModeStage next = *next_stage;
				if (next.world < 0) {
					next.world = context.world;
				}
				const int next_expected = StageStartExpected(next);
				if (SendProgressUpdate(
						backend,
						*progress,
						mode->progress_field,
						next_expected,
						next.name,
						true
					)) {
					pending_progress_ = true;
					pending_progress_id_ = progress->id;
					pending_progress_next_ = next_expected;
					pending_progress_stage_ = next.name;
					pending_progress_sent_ticks_ = backend.Now();
					finish_armed_ = false;
					finish_reported_ = false;
					backend.Log(
						"GAME_MODE",
						"result=stage_advanced mode=" + mode->name +
							" from=" + stage.name + " to=" + next.name
					);
				}
			}
		}
	}

	if (++quant_tick_ % kQuantInterval != 0) {
		return;
	}

	struct CheckpointRef {
		std::string stage;
		const vangers::script::GameModeCheckpoint *checkpoint = nullptr;
		int world = 0;
		int origin_x = 0;
		int origin_y = 0;
	};
	std::vector<CheckpointRef> refs;
	if (mode->stages.empty()) {
		int origin_x = 0;
		int origin_y = 0;
		ComputeStageOrigin(stage, context.map_size_x, context.map_size_y, &origin_x, &origin_y);
		for (const vangers::script::GameModeCheckpoint &checkpoint : mode->checkpoints) {
			refs.push_back(CheckpointRef{"", &checkpoint, context.world, origin_x, origin_y});
		}
	} else {
		for (const vangers::script::GameModeStage &stage_def : mode->stages) {
			int origin_x = 0;
			int origin_y = 0;
			ComputeStageOrigin(
				stage_def, context.map_size_x, context.map_size_y, &origin_x, &origin_y
			);
			const int world = stage_def.world >= 0 ? stage_def.world : context.world;
			for (const vangers::script::GameModeCheckpoint &checkpoint :
				 stage_def.checkpoints) {
				refs.push_back(
					CheckpointRef{stage_def.name, &checkpoint, world, origin_x, origin_y}
				);
			}
		}
	}

	std::set<std::pair<std::string, int>> found_checkpoints;
	for (const NetworkObjectRecord &record : all) {
		if (IsModeObject(record, *mode, mode->checkpoint_slot)) {
			found_checkpoints.insert(
				{ObjectText(record, "stage"),
				 static_cast<int>(EntityInt(record, "checkpoint_index", -1))}
			);
		}
	}
	found_checkpoints.insert(created_checkpoints_.begin(), created_checkpoints_.end());
	bool has_checkpoints = true;
	for (const CheckpointRef &ref : refs) {
		if (found_checkpoints.find({ref.stage, ref.checkpoint->index}) ==
			found_checkpoints.end()) {
			has_checkpoints = false;
			break;
		}
	}
	if (has_checkpoints) {
		checkpoint_request_world_ = 0;
		checkpoint_request_armed_ = false;
		checkpoint_request_ticks_ = 0;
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
		if (!backend.ResolveType(mode->checkpoint_object_type, &symbol, &version)) {
			backend.Log(
				"GAME_MODE",
				"result=no_checkpoint_object_type type=" + mode->checkpoint_object_type
			);
			return;
		}
		if (checkpoint_client_sequences_.size() != refs.size()) {
			checkpoint_client_sequences_.assign(refs.size(), 0);
		}
		checkpoint_request_world_ = static_cast<std::uint32_t>(context.world);
		checkpoint_request_armed_ = true;
		checkpoint_request_ticks_ = now;
		for (std::size_t i = 0; i < refs.size(); ++i) {
			const CheckpointRef &ref = refs[i];
			if (found_checkpoints.find({ref.stage, ref.checkpoint->index}) !=
				found_checkpoints.end()) {
				continue;
			}
			if (checkpoint_client_sequences_[i] == 0) {
				checkpoint_client_sequences_[i] = backend.NextClientSequence();
			}
			NetworkObjectCreateRequest request;
			request.client_seq = checkpoint_client_sequences_[i];
			request.type_symbol = symbol;
			request.type_version = version;
			request.world = static_cast<std::uint16_t>(ref.world);
			request.x = ref.origin_x + ref.checkpoint->x;
			request.y = ref.origin_y + ref.checkpoint->y;
			request.radius = 16;
			request.visible_to = NetworkObjectVisibility::Everyone;
			AddObjectText(&request.properties, "mode", mode->name);
			AddObjectText(&request.properties, mode->slot_field, mode->checkpoint_slot);
			AddObjectText(&request.properties, "visibility", "global");
			if (!ref.stage.empty()) {
				AddObjectText(&request.properties, "stage", ref.stage);
			}
			AddEntityInt(&request.properties, "checkpoint_index", ref.checkpoint->index);
			AddEntityInt(
				&request.properties,
				"next",
				vangers::script::GameModeNextCheckpoint(
					StageForProgress(*mode, ref.stage, context.world),
					ref.checkpoint->index
				)
			);
			AddEntityInt(&request.properties, "origin_x", ref.origin_x);
			AddEntityInt(&request.properties, "origin_y", ref.origin_y);
			AddEntityInt(&request.properties, "z", 128);
			AddEntityInt(
				&request.properties,
				"scale_percent",
				mode->view.checkpoint_scale_percent
			);
			AddObjectText(
				&request.properties,
				"label",
				mode->view.label_prefix +
					std::to_string(ref.checkpoint->index + 1)
			);
			AddObjectText(&request.properties, "model", mode->view.checkpoint_model);
			if (!backend.CreateObject(request)) {
				backend.Log(
					"GAME_MODE",
					"result=checkpoint_create_failed stage=" + ref.stage +
						" index=" + std::to_string(ref.checkpoint->index)
				);
				return;
			}
			created_checkpoints_.insert({ref.stage, ref.checkpoint->index});
		}
		checkpoint_request_armed_ = false;
		checkpoint_world_ = context.world;
		backend.Log(
			"GAME_MODE",
			"result=checkpoints_created mode=" + mode->name +
				" count=" + std::to_string(refs.size()) +
				" stages=" + std::to_string(mode->stages.size())
		);
		return;
	}

	if (progress == nullptr) {
		const std::uint64_t now = backend.Now();
		if (progress_request_armed_ &&
			progress_request_world_ == static_cast<std::uint32_t>(context.world) &&
			now - progress_request_ticks_ < kProgressCreateRetryMs) {
			return;
		}
		std::uint16_t symbol = 0;
		std::uint16_t version = 0;
		if (!backend.ResolveType(mode->checkpoint_object_type, &symbol, &version)) {
			return;
		}
		if (progress_client_seq_ == 0) {
			progress_client_seq_ = backend.NextClientSequence();
		}
		NetworkObjectCreateRequest request;
		request.client_seq = progress_client_seq_;
		request.type_symbol = symbol;
		request.type_version = version;
		request.world = static_cast<std::uint16_t>(context.world);
		request.x = context.local_x;
		request.y = context.local_y;
		request.radius = 1;
		request.visible_to = NetworkObjectVisibility::Owner;
		AddObjectText(&request.properties, "mode", mode->name);
		AddObjectText(&request.properties, mode->slot_field, mode->progress_slot);
		AddObjectText(&request.properties, "visibility", "owner");
		if (!mode->stages.empty()) {
			AddObjectText(&request.properties, "stage", stage.name);
		}
		AddEntityInt(&request.properties, mode->progress_field, StageStartExpected(stage));
		progress_request_world_ = static_cast<std::uint32_t>(context.world);
		progress_request_armed_ = true;
		progress_request_ticks_ = now;
		if (backend.CreateObject(request)) {
			backend.Log(
				"GAME_MODE",
				"result=progress_created mode=" + mode->name +
					" stage=" + stage.name
			);
		}
	}
}

void GameModeRuntime::OnObjectChanged(
	const GameModeRuntimeContext &context,
	const NetworkObjectRecord &record
) {
	if (context.mode == nullptr) {
		return;
	}
	if (!IsModeObject(record, *context.mode, context.mode->progress_slot) ||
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
	const std::string stage = ObjectText(record, "stage");
	if (expected == pending_progress_next_ && stage == pending_progress_stage_) {
		pending_progress_ = false;
	}
}

int GameModeRuntime::ExpectedCheckpoint(
	GameModeObjectBackend &backend,
	const GameModeRuntimeContext &context
) const {
	if (context.mode == nullptr) {
		return -1;
	}
	const std::vector<NetworkObjectRecord> all = backend.SnapshotAll();
	const NetworkObjectRecord *progress =
		FindOwnedProgress(all, *context.mode, context.local_station);
	if (progress != nullptr) {
		return static_cast<int>(EntityInt(*progress, context.mode->progress_field, 0));
	}
	return 0;
}

bool GameModeRuntime::Finished(
	GameModeObjectBackend &backend,
	const GameModeRuntimeContext &context
) const {
	if (context.mode == nullptr) {
		return false;
	}
	if (context.mode->kind == "timed_race") {
		return TimedRaceFinished(backend, context);
	}
	const std::vector<NetworkObjectRecord> all = backend.SnapshotAll();
	const NetworkObjectRecord *progress =
		FindOwnedProgress(all, *context.mode, context.local_station);
	const std::string stage_name =
		progress != nullptr ? ObjectText(*progress, "stage") : std::string();
	const vangers::script::GameModeStage stage =
		StageForProgress(*context.mode, stage_name, context.world);
	const int expected =
		progress != nullptr ? static_cast<int>(EntityInt(*progress, context.mode->progress_field, 0))
							: 0;
	if (expected >= 0) {
		return false;
	}
	return StageTransition(*context.mode, stage.name) == nullptr;
}

bool GameModeRuntime::PollFinish(
	GameModeObjectBackend &backend,
	const GameModeRuntimeContext &context,
	GameModeFinishEvent *event
) {
	if (event != nullptr) {
		*event = GameModeFinishEvent{};
	}
	const vangers::script::GameModeDefinition *mode = context.mode;
	if (mode == nullptr || !context.network_active || context.world < 0 ||
		!context.has_local_player) {
		return false;
	}
	if (mode->kind == "timed_race") {
		if (!TimedRaceFinished(backend, context)) {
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
			event->passed_checkpoints = PassedCheckpointCount(backend, context);
			event->checkpoint_count = event->passed_checkpoints;
			event->message = mode->view.finish.message;
			event->action = mode->view.finish.action;
		}
		return true;
	}
	WorldEnter(context);
	const std::vector<NetworkObjectRecord> all = backend.SnapshotAll();
	const NetworkObjectRecord *progress =
		FindOwnedProgress(all, *mode, context.local_station);
	const std::string stage_name =
		progress != nullptr ? ObjectText(*progress, "stage") : std::string();
	const vangers::script::GameModeStage stage =
		StageForProgress(*mode, stage_name, context.world);
	const int expected =
		progress != nullptr ? static_cast<int>(EntityInt(*progress, mode->progress_field, 0))
							: 0;
	if (expected >= 0) {
		finish_armed_ = true;
		finish_reported_ = false;
		return false;
	}
	if (StageTransition(*mode, stage.name) != nullptr) {
		return false;
	}
	if (!finish_armed_ || finish_reported_) {
		return false;
	}
	finish_reported_ = true;
	if (event != nullptr) {
		event->finished = true;
		event->passed_checkpoints =
			CompletedStageCount(*mode, stage.name) +
			CheckpointCountForExpected(stage, expected);
		event->checkpoint_count = event->passed_checkpoints;
		event->message = mode->view.finish.message;
		event->action = mode->view.finish.action;
	}
	return true;
}

int GameModeRuntime::PassedCheckpointCount(
	GameModeObjectBackend &backend,
	const GameModeRuntimeContext &context
) const {
	if (context.mode == nullptr) {
		return 0;
	}
	const std::vector<NetworkObjectRecord> all = backend.SnapshotAll();
	const NetworkObjectRecord *progress =
		FindOwnedProgress(all, *context.mode, context.local_station);
	std::string stage_name =
		progress != nullptr ? ObjectText(*progress, "stage") : std::string();
	int expected =
		progress != nullptr ? static_cast<int>(EntityInt(*progress, context.mode->progress_field, 0))
							: 0;
	if (pending_progress_) {
		stage_name = pending_progress_stage_;
		expected = pending_progress_next_;
	}
	const vangers::script::GameModeStage stage =
		StageForProgress(*context.mode, stage_name, context.world);
	return CompletedStageCount(*context.mode, stage.name) +
		   StagePassedCount(stage, expected);
}

int GameModeRuntime::StationPassedCheckpointCount(
	GameModeObjectBackend &backend,
	const GameModeRuntimeContext &context,
	int station
) const {
	if (context.mode == nullptr) {
		return -1;
	}
	const std::vector<NetworkObjectRecord> all = backend.SnapshotAll();
	const NetworkObjectRecord *progress =
		FindOwnedProgress(all, *context.mode, station);
	if (progress == nullptr) {
		return -1;
	}
	const std::string stage_name = ObjectText(*progress, "stage");
	const vangers::script::GameModeStage stage =
		StageForProgress(*context.mode, stage_name, context.world);
	const int expected =
		static_cast<int>(EntityInt(*progress, context.mode->progress_field, 0));
	return CompletedStageCount(*context.mode, stage.name) +
		   StagePassedCount(stage, expected);
}

int GameModeRuntime::CompassTarget(
	GameModeObjectBackend &backend,
	const GameModeRuntimeContext &context,
	int *x,
	int *y,
	int *z,
	int *order_index,
	int *order_count,
	int *world
) {
	const vangers::script::GameModeDefinition *mode = context.mode;
	if (mode == nullptr || x == nullptr || y == nullptr || z == nullptr ||
		order_index == nullptr || order_count == nullptr) {
		return -1;
	}
	WorldEnter(context);
	const std::vector<NetworkObjectRecord> all = backend.SnapshotAll();
	const NetworkObjectRecord *progress =
		FindOwnedProgress(all, *mode, context.local_station);
	const std::string progress_stage =
		progress != nullptr ? ObjectText(*progress, "stage") : std::string();
	vangers::script::GameModeStage stage = StageForProgress(*mode, progress_stage, context.world);
	int expected =
		progress != nullptr ? static_cast<int>(EntityInt(*progress, mode->progress_field, 0))
							: 0;

	// A completed stage with a transition points at the next stage's first
	// checkpoint so the compass routes the player through the passage.
	if (expected < 0) {
		const vangers::script::GameModeStageTransition *transition =
			StageTransition(*mode, stage.name);
		if (transition == nullptr) {
			*order_count = 0;
			*order_index = 0;
			return 0;
		}
		const vangers::script::GameModeStage *next_stage =
			vangers::script::FindGameModeStage(*mode, transition->to);
		if (next_stage == nullptr) {
			*order_count = 0;
			*order_index = 0;
			return 0;
		}
		stage = *next_stage;
		if (stage.world < 0) {
			stage.world = context.world;
		}
		const std::vector<int> next_order =
			vangers::script::GameModeCheckpointOrder(stage);
		expected = next_order.empty() ? -1 : next_order.front();
	}

	const std::vector<int> order = vangers::script::GameModeCheckpointOrder(stage);
	*order_count = static_cast<int>(order.size());
	*order_index = static_cast<int>(order.size());
	const int target_world = StageWorld(stage, context.world);
	if (world != nullptr) {
		*world = target_world;
	}
	if (expected < 0) {
		// A transition to an empty stage still needs a world target.
		*x = context.map_size_x / 2;
		*y = context.map_size_y / 2;
		*z = 32;
		return 1;
	}
	for (std::size_t i = 0; i < order.size(); ++i) {
		if (order[i] != expected) {
			continue;
		}
		const vangers::script::GameModeCheckpoint *checkpoint =
			FindCheckpoint(stage, expected);
		if (checkpoint == nullptr) {
			return 0;
		}
		int origin_x = 0;
		int origin_y = 0;
		ComputeStageOrigin(stage, context.map_size_x, context.map_size_y, &origin_x, &origin_y);
		int target_x = origin_x + checkpoint->x;
		int target_y = origin_y + checkpoint->y;
		int target_z = 32;
		for (const NetworkObjectRecord &record : all) {
			if (!IsModeObject(record, *mode, mode->checkpoint_slot) ||
				record.world != static_cast<std::uint16_t>(target_world) ||
				ObjectText(record, "stage") != stage.name ||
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
	GameModeObjectBackend &backend,
	const GameModeRuntimeContext &context,
	int *x,
	int *y
) {
	if (x == nullptr || y == nullptr || context.mode == nullptr ||
		context.mode->spawn_radius <= 0) {
		return false;
	}
	if (!context.network_active || context.world < 0 || !context.has_local_player) {
		return false;
	}
	WorldEnter(context);

	vangers::script::GameModeStage stage;
	if (context.mode->stages.empty()) {
		stage = vangers::script::GameModeFlatStage(*context.mode, context.world);
	} else {
		const vangers::script::GameModeStage *selected = nullptr;
		for (const vangers::script::GameModeStage &candidate : context.mode->stages) {
			const int candidate_world =
				candidate.world >= 0 ? candidate.world : context.world;
			if (candidate_world == context.world) {
				selected = &candidate;
				break;
			}
		}
		if (selected == nullptr) {
			// A stage mode only spawns players in a stage world. Elsewhere the
			// legacy spawn point applies and the compass routes to the stage.
			return false;
		}
		stage = *selected;
		if (stage.world < 0) {
			stage.world = context.world;
		}
	}
	if (stage.checkpoints.empty()) {
		return false;
	}

	int origin_x = 0;
	int origin_y = 0;
	ComputeStageOrigin(stage, context.map_size_x, context.map_size_y, &origin_x, &origin_y);
	const std::vector<NetworkObjectRecord> all = backend.SnapshotAll();
	for (const NetworkObjectRecord &record : all) {
		if (IsModeObject(record, *context.mode, context.mode->checkpoint_slot) &&
			ObjectText(record, "stage") == stage.name &&
			record.world == static_cast<std::uint16_t>(StageWorld(stage, context.world))) {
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
			" stage=" + stage.name +
			" slot=" + std::to_string(slot) +
			" x=" + std::to_string(*x) + " y=" + std::to_string(*y) +
			" origin=" + std::to_string(origin_x) + "," +
			std::to_string(origin_y)
	);
	return true;
}

bool GameModeRuntime::PassCheckpoint(
	GameModeObjectBackend &backend,
	const GameModeRuntimeContext &context,
	int checkpoint_index
) {
	const vangers::script::GameModeDefinition *mode = context.mode;
	if (mode == nullptr || !context.network_active) {
		return false;
	}
	const std::vector<NetworkObjectRecord> all = backend.SnapshotAll();
	const NetworkObjectRecord *progress =
		FindOwnedProgress(all, *mode, context.local_station);
	if (progress == nullptr) {
		return false;
	}
	const std::string stage_name = ObjectText(*progress, "stage");
	const vangers::script::GameModeStage stage =
		StageForProgress(*mode, stage_name, context.world);
	if (ExpectedCheckpoint(backend, context) != checkpoint_index) {
		return false;
	}
	const vangers::script::GameModeCheckpoint *definition =
		FindCheckpoint(stage, checkpoint_index);
	if (definition == nullptr) {
		return false;
	}
	const int next = vangers::script::GameModeNextCheckpoint(stage, checkpoint_index);
	if (SendProgressUpdate(
			backend,
			*progress,
			mode->progress_field,
			next,
			stage.name,
			false
		)) {
		pending_progress_ = true;
		pending_progress_id_ = progress->id;
		pending_progress_next_ = next;
		pending_progress_stage_ = stage.name;
		pending_progress_sent_ticks_ = backend.Now();
		backend.Log(
			"GAME_MODE",
			"result=checkpoint_passed mode=" + mode->name +
				" stage=" + stage.name +
				" index=" + std::to_string(checkpoint_index) +
				" next=" + std::to_string(next)
		);
		return true;
	}
	return false;
}

bool GameModeRuntime::CheckPass(
	GameModeObjectBackend &backend,
	const GameModeRuntimeContext &context,
	int x,
	int y,
	GameModePassEvent *event
) {
	if (event != nullptr) {
		*event = GameModePassEvent{};
	}
	if (!context.network_active || context.world < 0 || context.mode == nullptr) {
		return false;
	}
	const std::vector<NetworkObjectRecord> all = backend.SnapshotAll();
	const NetworkObjectRecord *progress =
		FindOwnedProgress(all, *context.mode, context.local_station);
	const std::string stage_name =
		progress != nullptr ? ObjectText(*progress, "stage") : std::string();
	const vangers::script::GameModeStage stage =
		StageForProgress(*context.mode, stage_name, context.world);
	const int expected =
		progress != nullptr ? static_cast<int>(EntityInt(*progress, context.mode->progress_field, 0))
							: 0;
	if (expected < 0) {
		return false;
	}
	const std::uint64_t now = backend.Now();
	if (expected == last_pass_expected_ && now - last_pass_ticks_ < 1000) {
		return false;
	}
	const int target_world = StageWorld(stage, context.world);
	if (target_world != context.world) {
		return false;
	}
	const NetworkObjectRecord *record =
		FindCheckpointRecord(all, *context.mode, stage.name, expected);
	if (record == nullptr ||
		record->world != static_cast<std::uint16_t>(target_world)) {
		return false;
	}
	const int dx = CyclicDelta(x, record->x, context.map_size_x);
	const int dy = CyclicDelta(y, record->y, context.map_size_y);
	if (dx * dx + dy * dy <= context.mode->pass_radius * context.mode->pass_radius &&
		PassCheckpoint(backend, context, expected)) {
		last_pass_expected_ = expected;
		last_pass_ticks_ = now;
		if (event != nullptr) {
			event->passed = true;
			event->checkpoint_index = expected;
			event->next_checkpoint =
				vangers::script::GameModeNextCheckpoint(stage, expected);
			event->x = record->x;
			event->y = record->y;
		}
		return true;
	}
	return false;
}

int GameModeRuntime::CheckpointCount(const GameModeRuntimeContext &context) const {
	if (context.mode == nullptr) {
		return 0;
	}
	if (context.mode->stages.empty()) {
		return static_cast<int>(context.mode->checkpoints.size());
	}
	int total = 0;
	for (const vangers::script::GameModeStage &stage : context.mode->stages) {
		total += static_cast<int>(stage.checkpoints.size());
	}
	return total;
}

namespace {

bool RecordMatchesMode(
	const NetworkObjectRecord &record,
	const std::string &mode_name
) {
	const std::string record_mode = ObjectText(record, "game_mode");
	return record_mode.empty() || record_mode == mode_name;
}

} // namespace

LuaModeCheckpointState ReadLuaModeCheckpointState(
	const std::vector<NetworkObjectRecord> &snapshot,
	const std::string &mode_name,
	const std::string &progress_field,
	std::uint16_t checkpoint_type_symbol,
	std::uint16_t progress_type_symbol,
	int fallback_total,
	int station
) {
	LuaModeCheckpointState state;
	int checkpoint_count = 0;
	if (checkpoint_type_symbol != 0xffffu) {
		for (const NetworkObjectRecord &record : snapshot) {
			if (record.type_symbol == checkpoint_type_symbol &&
				RecordMatchesMode(record, mode_name)) {
				++checkpoint_count;
			}
		}
	}
	state.total = checkpoint_count > 0 ? checkpoint_count : std::max(0, fallback_total);
	if (progress_type_symbol != 0xffffu && station >= 0 && station <= 255) {
		for (const NetworkObjectRecord &record : snapshot) {
			if (record.type_symbol != progress_type_symbol ||
				record.owner != static_cast<std::uint8_t>(station) ||
				!RecordMatchesMode(record, mode_name)) {
				continue;
			}
			state.has_progress = true;
			state.expected = static_cast<int>(EntityInt(record, progress_field, 0));
			break;
		}
	}
	if (state.has_progress) {
		if (state.expected < 0) {
			state.passed = state.total;
		} else if (state.total <= 0) {
			state.passed = state.expected;
		} else {
			state.passed = std::min(state.expected, state.total);
		}
	}
	return state;
}

bool FindLuaModeCheckpointCoordinates(
	const std::vector<NetworkObjectRecord> &snapshot,
	const std::string &mode_name,
	std::uint16_t checkpoint_type_symbol,
	int checkpoint_index,
	int *x,
	int *y
) {
	if (checkpoint_type_symbol == 0xffffu) {
		return false;
	}
	constexpr std::int64_t kMissingIndex = -1000000000;
	for (const NetworkObjectRecord &record : snapshot) {
		if (record.type_symbol != checkpoint_type_symbol ||
			!RecordMatchesMode(record, mode_name)) {
			continue;
		}
		std::int64_t index = EntityInt(record, "checkpoint_index", kMissingIndex);
		if (index == kMissingIndex) {
			index = EntityInt(record, "index", kMissingIndex);
		}
		if (index != checkpoint_index) {
			continue;
		}
		if (x != nullptr) {
			*x = record.x;
		}
		if (y != nullptr) {
			*y = record.y;
		}
		return true;
	}
	return false;
}

} // namespace vangers::network
