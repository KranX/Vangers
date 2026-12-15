#include "network_game_mode_runtime.h"

#include "script/game_mode.h"

#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(bool condition, const char *name) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name << '\n';
}

const vangers::network::NetworkObjectProperty *Field(
	const std::vector<vangers::network::NetworkObjectProperty> &state,
	const char *name
) {
	for (const vangers::network::NetworkObjectProperty &field : state) {
		if (field.name == name) {
			return &field;
		}
	}
	return nullptr;
}

std::string Text(
	const std::vector<vangers::network::NetworkObjectProperty> &state,
	const char *name
) {
	const vangers::network::NetworkObjectProperty *field = Field(state, name);
	return field != nullptr && field->type == 3 ? field->text_value : std::string();
}

vangers::script::GameModeDefinition SnakeMode() {
	using namespace vangers::script;
	GameModeDefinition mode;
	mode.name = "example:snake";
	mode.title = "Snake";
	mode.version = 1;
	mode.checkpoint_object_type = "example:snake_checkpoint";
	mode.view.checkpoint_model = "Teleport";
	mode.view.checkpoint_scale_percent = 250;
	mode.view.finish.message = "Snake complete";
	mode.view.finish.action = "network_end";
	mode.spawn_radius = 50;
	mode.spawn_ring_slots = 4;
	mode.checkpoints = {
		GameModeCheckpoint{0, 0, 0, 1},
		GameModeCheckpoint{1, 100, 0, 2},
		GameModeCheckpoint{2, 100, 100, -1},
	};
	return mode;
}

// A transition-table mode that ends after checkpoint 1. Checkpoint 2 is
// declared but outside the route, so it must stay a world object without
// becoming expected.
vangers::script::GameModeDefinition ShortcutMode() {
	using namespace vangers::script;
	GameModeDefinition mode;
	mode.name = "example:shortcut";
	mode.title = "Shortcut";
	mode.version = 1;
	mode.checkpoint_object_type = "example:snake_checkpoint";
	mode.spawn_radius = 50;
	mode.spawn_ring_slots = 4;
	mode.checkpoints = {
		GameModeCheckpoint{0, 0, 0},
		GameModeCheckpoint{1, 100, 0},
		GameModeCheckpoint{2, 200, 0},
	};
	mode.transitions = {
		GameModeTransition{0, 1},
		GameModeTransition{1, -1},
		GameModeTransition{2, -1},
	};
	return mode;
}

vangers::script::GameModeDefinition TwoStageMode() {
	using namespace vangers::script;
	GameModeDefinition mode;
	mode.name = "example:two_stage";
	mode.title = "Two Stage";
	mode.version = 1;
	mode.checkpoint_object_type = "example:snake_checkpoint";
	mode.spawn_radius = 50;
	mode.spawn_ring_slots = 4;
	mode.start_stage = "stage_1";
	mode.view.finish.message = "Campaign complete";
	mode.view.finish.action = "network_end";
	GameModeStage stage_one;
	stage_one.name = "stage_1";
	stage_one.world = 3;
	stage_one.checkpoints = {
		GameModeCheckpoint{0, 0, 0, 1},
		GameModeCheckpoint{1, 100, 0, -1},
	};
	GameModeStage stage_two;
	stage_two.name = "stage_2";
	stage_two.world = 4;
	stage_two.checkpoints = {
		GameModeCheckpoint{0, 0, 0, 1},
		GameModeCheckpoint{1, 100, 0, -1},
	};
	mode.stages = {stage_one, stage_two};
	mode.stage_transitions = {
		GameModeStageTransition{"stage_1", "stage_2", "route_complete"},
	};
	return mode;
}

vangers::script::GameModeDefinition TimedRaceMode() {
	using namespace vangers::script;
	GameModeDefinition mode;
	mode.name = "example:timed_race";
	mode.title = "Timed Race";
	mode.version = 1;
	mode.kind = "timed_race";
	mode.win_condition = "time_expired";
	mode.time_limit_seconds = 2;
	mode.timer_object_type = "example:race_timer";
	mode.checkpoint_object_type = "example:snake_checkpoint";
	mode.spawn_radius = 50;
	mode.spawn_ring_slots = 4;
	mode.checkpoints = {
		GameModeCheckpoint{0, 0, 0, -1},
	};
	mode.view.finish.message = "Time is up";
	mode.view.finish.action = "network_end";
	return mode;
}

class FakeBackend final : public vangers::network::GameModeObjectBackend {
  public:
	std::uint32_t next_seq = 0;
	std::uint64_t now_ms = 1000;
	std::uint32_t next_id = 1;
	std::uint16_t type_symbol = 0;
	std::uint16_t type_version = 1;
	bool resolve_type = true;
	int fail_on_create_call = -1;
	bool delay_updates = false;
	int create_calls = 0;
	int update_calls = 0;
	std::map<std::uint64_t, vangers::network::NetworkObjectRecord> records;
	std::map<std::uint64_t, std::uint64_t> sequences;
	std::vector<vangers::network::NetworkObjectCreateRequest> create_requests;
	std::vector<vangers::network::NetworkObjectUpdateRequest> update_requests;
	std::vector<std::string> logs;

	std::uint32_t NextClientSequence() override {
		return ++next_seq;
	}

	bool ResolveType(
		const std::string &,
		std::uint16_t *symbol,
		std::uint16_t *version
	) override {
		if (!resolve_type) {
			return false;
		}
		*symbol = type_symbol;
		*version = type_version;
		return true;
	}

	bool CreateObject(const vangers::network::NetworkObjectCreateRequest &request) override {
		++create_calls;
		if (create_calls == fail_on_create_call) {
			create_requests.push_back(request);
			return false;
		}
		const bool progress = Text(request.properties, "slot") == "progress";
		const std::uint8_t owner = progress ? 1 : 0;
		const std::uint64_t key =
			(static_cast<std::uint64_t>(owner) << 32) | request.client_seq;
		const auto existing = sequences.find(key);
		if (existing != sequences.end() &&
			records.find(existing->second) != records.end()) {
			create_requests.push_back(request);
			return true;
		}
		vangers::network::NetworkObjectRecord record;
		record.id = vangers::network::NetworkObjectId{next_id++, 1};
		record.type_symbol = request.type_symbol;
		record.type_version = request.type_version;
		record.owner = owner;
		record.world = request.world;
		record.x = request.x;
		record.y = request.y;
		record.radius = request.radius;
		record.revision = 1;
		record.visible_to = request.visible_to;
		record.team = request.team;
		record.properties = request.properties;
		records.emplace(record.id.ToU64(), record);
		sequences.emplace(key, record.id.ToU64());
		create_requests.push_back(request);
		return true;
	}

	bool UpdateObject(const vangers::network::NetworkObjectUpdateRequest &request) override {
		++update_calls;
		update_requests.push_back(request);
		const auto found = records.find(request.id.ToU64());
		if (found == records.end()) {
			return false;
		}
		if (delay_updates) {
			return true;
		}
		found->second.revision = request.revision + 1;
		found->second.x = request.x;
		found->second.y = request.y;
		found->second.radius = request.radius;
		found->second.visible_to = request.visible_to;
		found->second.team = request.team;
		found->second.properties = request.properties;
		return true;
	}

	const vangers::network::NetworkObjectRecord *FindObject(std::uint64_t id) const override {
		const auto found = records.find(id);
		return found != records.end() ? &found->second : nullptr;
	}

	std::vector<vangers::network::NetworkObjectRecord> Snapshot(std::uint16_t world) const override {
		std::vector<vangers::network::NetworkObjectRecord> result;
		for (const auto &entry : records) {
			if (entry.second.world == world) {
				result.push_back(entry.second);
			}
		}
		return result;
	}

	std::vector<vangers::network::NetworkObjectRecord> SnapshotAll() const override {
		std::vector<vangers::network::NetworkObjectRecord> result;
		for (const auto &entry : records) {
			result.push_back(entry.second);
		}
		return result;
	}

	std::uint64_t Now() const override {
		return now_ms;
	}

	void Log(const char *event, const std::string &message) override {
		logs.push_back(std::string(event) + ": " + message);
	}
};

vangers::network::GameModeRuntimeContext Context(
	const vangers::script::GameModeDefinition &mode
) {
	vangers::network::GameModeRuntimeContext context;
	context.mode = &mode;
	context.network_active = true;
	context.is_host = true;
	context.world = 3;
	context.local_station = 1;
	context.map_size_x = 1000;
	context.map_size_y = 1000;
	context.local_x = 500;
	context.local_y = 500;
	context.has_local_player = true;
	return context;
}

void TickTimes(
	vangers::network::GameModeRuntime &runtime,
	FakeBackend &backend,
	const vangers::network::GameModeRuntimeContext &context,
	int times
) {
	for (int i = 0; i < times; ++i) {
		runtime.Tick(backend, context);
	}
}

const vangers::network::NetworkObjectRecord *FindSlot(
	FakeBackend &backend,
	const char *slot
) {
	for (const auto &entry : backend.records) {
		if (Text(entry.second.properties, "slot") == slot) {
			return &entry.second;
		}
	}
	return nullptr;
}

} // namespace

int main() {
	using namespace vangers::network;

	const vangers::script::GameModeDefinition mode = SnakeMode();
	vangers::network::GameModeRuntimeContext context = Context(mode);

	GameModeRuntime runtime;
	FakeBackend backend;
	runtime.WorldEnter(context);
	Check(runtime.OriginX() == 450, "origin x centres the cluster");
	Check(runtime.OriginY() == 450, "origin y centres the cluster");

	TickTimes(runtime, backend, context, 30);
	Check(backend.create_requests.size() == 3, "host creates every checkpoint");
	Check(backend.records.size() == 3, "checkpoint records stored");
	if (backend.create_requests.size() == 3) {
		Check(backend.create_requests[0].x == 450, "checkpoint 0 x");
		Check(backend.create_requests[0].y == 450, "checkpoint 0 y");
		Check(backend.create_requests[1].x == 550, "checkpoint 1 x");
		Check(backend.create_requests[2].y == 550, "checkpoint 2 y");
		Check(
			Text(backend.create_requests[0].properties, "visibility") == "global",
			"checkpoints are globally replicated"
		);
		const std::uint32_t first = backend.create_requests[0].client_seq;
		Check(first != 0, "checkpoint sequence assigned");
		Check(
			backend.create_requests[1].client_seq != first &&
				backend.create_requests[2].client_seq != first,
			"checkpoint sequences are distinct"
		);
	}

	Check(runtime.ExpectedCheckpoint(backend, context) == 0, "initial expected checkpoint");
	TickTimes(runtime, backend, context, 30);
	const NetworkObjectRecord *progress = FindSlot(backend, "progress");
	Check(progress != nullptr, "progress entity created");
	Check(progress != nullptr && progress->owner == 1, "progress owner is the local station");
	Check(
		progress != nullptr && Text(progress->properties, "visibility") == "owner",
		"progress is owner-visible"
	);
	Check(
		progress != nullptr &&
			Field(progress->properties, "expected") != nullptr &&
			Field(progress->properties, "expected")->int_value == 0,
		"progress starts at checkpoint 0"
	);

	int target_x = 0;
	int target_y = 0;
	int target_z = 0;
	int order_index = 0;
	int order_count = 0;
	Check(
		runtime.CompassTarget(
			backend,
			context,
			&target_x,
			&target_y,
			&target_z,
			&order_index,
			&order_count
		) == 1,
		"compass has a target"
	);
	Check(order_count == 3 && order_index == 0, "compass order position");
	Check(target_x == 450 && target_y == 450 && target_z == 160, "compass target point");

	GameModeFinishEvent finish_event;
	Check(
		!runtime.PollFinish(backend, context, &finish_event),
		"race is not finished before checkpoints"
	);

	vangers::network::GameModeRuntimeContext joiner = context;
	joiner.local_station = 2;
	int spawn_x = 0;
	int spawn_y = 0;
	Check(runtime.SpawnPoint(backend, joiner, &spawn_x, &spawn_y), "spawn point enabled");
	Check(spawn_x == 450 && spawn_y == 500, "spawn ring slot follows the station");

	GameModePassEvent event;
	Check(
		runtime.CheckPass(backend, context, 450, 450, &event),
		"first checkpoint passes in range"
	);
	Check(
		event.passed && event.checkpoint_index == 0 && event.next_checkpoint == 1,
		"pass event advances the checkpoint"
	);
	Check(backend.update_calls == 1, "progress update sent");
	Check(runtime.ExpectedCheckpoint(backend, context) == 1, "expected advanced to 1");
	Check(runtime.PassedCheckpointCount(backend, context) == 1, "one checkpoint passed");
	Check(
		runtime.StationPassedCheckpointCount(backend, context, 1) == 1,
		"station progress count"
	);
	Check(
		runtime.StationPassedCheckpointCount(backend, context, 2) == -1,
		"missing station progress"
	);

	Check(
		runtime.CheckPass(backend, context, 550, 450, &event),
		"second checkpoint passes in range"
	);
	Check(runtime.ExpectedCheckpoint(backend, context) == 2, "expected advanced to 2");
	Check(
		runtime.CheckPass(backend, context, 550, 550, &event),
		"last checkpoint passes in range"
	);
	Check(runtime.Finished(backend, context), "race finished after the last checkpoint");
	Check(
		runtime.PollFinish(backend, context, &finish_event),
		"finish poll reports completion"
	);
	Check(
		finish_event.finished && finish_event.passed_checkpoints == 3 &&
			finish_event.checkpoint_count == 3,
		"finish event carries the full checkpoint count"
	);
	Check(
		finish_event.message == "Snake complete" && finish_event.action == "network_end",
		"finish event carries the view descriptor"
	);
	Check(
		!runtime.PollFinish(backend, context, &finish_event),
		"finish is reported exactly once"
	);
	Check(
		runtime.PassedCheckpointCount(backend, context) == 3,
		"finished race reports the full checkpoint count"
	);
	Check(
		runtime.StationPassedCheckpointCount(backend, context, 1) == 3,
		"finished station reports the full checkpoint count"
	);
	Check(
		runtime.CompassTarget(
			backend,
			context,
			&target_x,
			&target_y,
			&target_z,
			&order_index,
			&order_count
		) == 0,
		"finished race has no compass target"
	);
	runtime.Tick(backend, context);
	Check(backend.update_calls == 3, "no progress retry after the chain caught up");

	// Transition tables can finish before every declared checkpoint. The
	// off-route checkpoint still exists as a world object but is never expected.
	const vangers::script::GameModeDefinition shortcut_mode = ShortcutMode();
	vangers::network::GameModeRuntimeContext shortcut_context = Context(shortcut_mode);
	GameModeRuntime shortcut_runtime;
	FakeBackend shortcut_backend;
	TickTimes(shortcut_runtime, shortcut_backend, shortcut_context, 30);
	TickTimes(shortcut_runtime, shortcut_backend, shortcut_context, 30);
	Check(shortcut_backend.records.size() == 4, "shortcut creates all checkpoints and progress");
	Check(
		shortcut_runtime.ExpectedCheckpoint(shortcut_backend, shortcut_context) == 0,
		"shortcut starts at checkpoint 0"
	);
	GameModeFinishEvent shortcut_finish;
	Check(
		!shortcut_runtime.PollFinish(shortcut_backend, shortcut_context, &shortcut_finish),
		"shortcut race is not finished before checkpoints"
	);
	Check(
		shortcut_runtime.CheckPass(shortcut_backend, shortcut_context, 400, 500, &event),
		"shortcut first checkpoint passes"
	);
	Check(
		shortcut_runtime.ExpectedCheckpoint(shortcut_backend, shortcut_context) == 1,
		"shortcut expected advances to 1"
	);
	Check(
		shortcut_runtime.CheckPass(shortcut_backend, shortcut_context, 500, 500, &event),
		"shortcut last routed checkpoint passes"
	);
	Check(
		shortcut_runtime.Finished(shortcut_backend, shortcut_context),
		"shortcut race finishes early"
	);
	Check(
		shortcut_runtime.PollFinish(shortcut_backend, shortcut_context, &shortcut_finish),
		"shortcut finish poll reports completion"
	);
	Check(
		shortcut_finish.passed_checkpoints == 2 && shortcut_finish.checkpoint_count == 2,
		"shortcut finish counts only the routed checkpoints"
	);
	Check(
		shortcut_runtime.PassedCheckpointCount(shortcut_backend, shortcut_context) == 2,
		"shortcut passed count follows the route"
	);

	// Two-stage campaign: the host creates checkpoints in both worlds, the
	// progress record advances stages, and the compass reports the next world.
	const vangers::script::GameModeDefinition campaign_mode = TwoStageMode();
	vangers::network::GameModeRuntimeContext campaign_context = Context(campaign_mode);
	campaign_context.world = 3;
	GameModeRuntime campaign_runtime;
	FakeBackend campaign_backend;
	TickTimes(campaign_runtime, campaign_backend, campaign_context, 30);
	Check(
		campaign_backend.records.size() == 4,
		"campaign creates checkpoints in both worlds"
	);
	int world3_checkpoints = 0;
	int world4_checkpoints = 0;
	for (const auto &entry : campaign_backend.records) {
		if (Text(entry.second.properties, "slot") != "checkpoint") {
			continue;
		}
		if (entry.second.world == 3) {
			++world3_checkpoints;
		}
		if (entry.second.world == 4) {
			++world4_checkpoints;
		}
	}
	Check(
		world3_checkpoints == 2 && world4_checkpoints == 2,
		"campaign checkpoint worlds"
	);
	TickTimes(campaign_runtime, campaign_backend, campaign_context, 30);
	const NetworkObjectRecord *campaign_progress = FindSlot(campaign_backend, "progress");
	Check(campaign_progress != nullptr, "campaign progress created");
	Check(
		campaign_progress != nullptr && Text(campaign_progress->properties, "stage") == "stage_1",
		"campaign starts in stage 1"
	);
	Check(
		campaign_runtime.ExpectedCheckpoint(campaign_backend, campaign_context) == 0,
		"campaign expected starts at 0"
	);
	GameModeFinishEvent campaign_finish;
	Check(
		!campaign_runtime.PollFinish(campaign_backend, campaign_context, &campaign_finish),
		"campaign is not finished at the start"
	);
	GameModePassEvent campaign_event;
	Check(
		campaign_runtime.CheckPass(campaign_backend, campaign_context, 450, 500, &campaign_event),
		"campaign stage 1 first pass"
	);
	Check(
		campaign_runtime.CheckPass(campaign_backend, campaign_context, 550, 500, &campaign_event),
		"campaign stage 1 second pass"
	);
	campaign_runtime.Tick(campaign_backend, campaign_context);
	Check(
		campaign_runtime.ExpectedCheckpoint(campaign_backend, campaign_context) == 0,
		"campaign stage 2 expected 0"
	);
	const NetworkObjectRecord *campaign_progress2 = FindSlot(campaign_backend, "progress");
	Check(
		campaign_progress2 != nullptr && Text(campaign_progress2->properties, "stage") == "stage_2",
		"campaign advanced to stage 2"
	);
	int compass_world = -1;
	int campaign_x = 0;
	int campaign_y = 0;
	int campaign_z = 0;
	int campaign_oi = 0;
	int campaign_oc = 0;
	Check(
		campaign_runtime.CompassTarget(
			campaign_backend,
			campaign_context,
			&campaign_x,
			&campaign_y,
			&campaign_z,
			&campaign_oi,
			&campaign_oc,
			&compass_world
		) == 1,
		"campaign compass target"
	);
	Check(compass_world == 4, "campaign compass points to the stage 2 world");
	Check(
		campaign_x == 450 && campaign_y == 500,
		"campaign compass points at the stage 2 checkpoint"
	);
	vangers::network::GameModeRuntimeContext campaign_world4 = campaign_context;
	campaign_world4.world = 4;
	Check(
		!campaign_runtime.CheckPass(
			campaign_backend, campaign_context, 450, 500, &campaign_event
		),
		"campaign stage 2 is not passable from the stage 1 world"
	);
	Check(
		!campaign_runtime.PollFinish(campaign_backend, campaign_world4, &campaign_finish),
		"campaign stage 2 is not finished before its checkpoints"
	);
	Check(
		campaign_runtime.CheckPass(campaign_backend, campaign_world4, 450, 500, &campaign_event),
		"campaign stage 2 first pass in world 4"
	);
	Check(
		campaign_runtime.CheckPass(campaign_backend, campaign_world4, 550, 500, &campaign_event),
		"campaign stage 2 second pass in world 4"
	);
	Check(
		campaign_runtime.Finished(campaign_backend, campaign_world4),
		"campaign finished after the last stage"
	);
	Check(
		campaign_runtime.PollFinish(campaign_backend, campaign_world4, &campaign_finish),
		"campaign finish reported"
	);
	Check(
		campaign_finish.passed_checkpoints == 4,
		"campaign counts checkpoints from every stage"
	);

	// Timed race: the host owns a replicated timer entity and the mode
	// finishes when the relayed remaining time reaches zero.
	const vangers::script::GameModeDefinition timed_mode = TimedRaceMode();
	vangers::network::GameModeRuntimeContext timed_context = Context(timed_mode);
	timed_context.world = 3;
	GameModeRuntime timed_runtime;
	FakeBackend timed_backend;
	timed_backend.now_ms = 1000;
	TickTimes(timed_runtime, timed_backend, timed_context, 30);
	const NetworkObjectRecord *timer = FindSlot(timed_backend, "timer");
	Check(timer != nullptr, "timed race creates a timer entity");
	Check(
		timer != nullptr && Field(timer->properties, "remaining_ms") != nullptr &&
			Field(timer->properties, "remaining_ms")->int_value == 2000,
		"timed race starts with the full limit"
	);
	TickTimes(timed_runtime, timed_backend, timed_context, 30);
	Check(FindSlot(timed_backend, "progress") != nullptr, "timed race creates progress");
	GameModeFinishEvent timed_finish;
	Check(
		!timed_runtime.PollFinish(timed_backend, timed_context, &timed_finish),
		"timed race is not finished at the start"
	);
	timed_backend.now_ms += 1000;
	TickTimes(timed_runtime, timed_backend, timed_context, 1);
	timer = FindSlot(timed_backend, "timer");
	Check(
		timer != nullptr && Field(timer->properties, "remaining_ms") != nullptr &&
			Field(timer->properties, "remaining_ms")->int_value == 1000,
		"timed race counts down"
	);
	Check(!timed_runtime.Finished(timed_backend, timed_context), "timed race runs at 1s");
	timed_backend.now_ms += 2000;
	TickTimes(timed_runtime, timed_backend, timed_context, 1);
	timer = FindSlot(timed_backend, "timer");
	Check(
		timer != nullptr && Field(timer->properties, "remaining_ms") != nullptr &&
			Field(timer->properties, "remaining_ms")->int_value == 0,
		"timed race reaches zero"
	);
	Check(timed_runtime.Finished(timed_backend, timed_context), "timed race finishes at zero");
	Check(
		timed_runtime.PollFinish(timed_backend, timed_context, &timed_finish),
		"timed race finish is reported"
	);
	Check(
		timed_finish.message == "Time is up",
		"timed race carries its finish view"
	);

	// A relay event clears the pending progress immediately instead of waiting
	// for the retry interval.
	GameModeRuntime event_runtime;
	FakeBackend event_backend;
	event_backend.delay_updates = true;
	TickTimes(event_runtime, event_backend, context, 30);
	TickTimes(event_runtime, event_backend, context, 30);
	Check(
		event_runtime.CheckPass(event_backend, context, 450, 450, &event),
		"event hook pass"
	);
	Check(event_backend.update_calls == 1, "event hook update sent");
	const NetworkObjectRecord *event_progress = FindSlot(event_backend, "progress");
	Check(event_progress != nullptr, "event hook progress exists");
	if (event_progress != nullptr) {
		NetworkObjectRecord relayed = *event_progress;
		for (NetworkObjectProperty &field : relayed.properties) {
			if (field.name == "expected") {
				field.int_value = 1;
			}
		}
		event_runtime.OnObjectChanged(context, relayed);
		event_backend.now_ms += 2000;
		TickTimes(event_runtime, event_backend, context, 30);
		Check(
			event_backend.update_calls == 1,
			"relay event cleared the pending progress retry"
		);
	}

	// Partial creation: the first checkpoint reaches the relay, the second
	// fails. The retry must reuse the first sequence, create only the missing
	// checkpoints and recover after the 5 second throttle.
	GameModeRuntime retry_runtime;
	FakeBackend retry_backend;
	retry_backend.fail_on_create_call = 2;
	TickTimes(retry_runtime, retry_backend, context, 30);
	Check(retry_backend.records.size() == 1, "partial creation stores one checkpoint");
	TickTimes(retry_runtime, retry_backend, context, 29);
	Check(retry_backend.create_calls == 2, "retry is throttled before 5 seconds");
	retry_backend.now_ms += 5000;
	TickTimes(retry_runtime, retry_backend, context, 30);
	Check(retry_backend.records.size() == 3, "retry completes the checkpoint set");
	Check(retry_backend.create_calls == 4, "retry creates only missing checkpoints");
	Check(
		retry_backend.create_requests.size() >= 3 &&
			retry_backend.create_requests[2].client_seq ==
				retry_backend.create_requests[1].client_seq,
		"retry keeps the original sequence for the failed checkpoint"
	);

	// Declarative rules are consumed by the driver: a custom progress field
	// and a wider pass radius change creation and pass detection.
	vangers::script::GameModeDefinition declarative = SnakeMode();
	declarative.progress_field = "stage";
	declarative.pass_radius = 60;
	const vangers::network::GameModeRuntimeContext declarative_context =
		Context(declarative);
	GameModeRuntime declarative_runtime;
	FakeBackend declarative_backend;
	TickTimes(declarative_runtime, declarative_backend, declarative_context, 60);
	const NetworkObjectRecord *declarative_progress =
		FindSlot(declarative_backend, "progress");
	Check(
		declarative_progress != nullptr &&
			Field(declarative_progress->properties, "stage") != nullptr &&
			Field(declarative_progress->properties, "expected") == nullptr,
		"custom progress field is replicated"
	);
	Check(
		declarative_runtime.ExpectedCheckpoint(
			declarative_backend, declarative_context
		) == 0,
		"custom progress field drives the expected checkpoint"
	);
	Check(
		declarative_runtime.CheckPass(
			declarative_backend, declarative_context, 500, 450, &event
		),
		"custom pass radius reaches a farther checkpoint"
	);
	Check(
		declarative_runtime.ExpectedCheckpoint(
			declarative_backend, declarative_context
		) == 1,
		"custom field advanced after the pass"
	);

	// Lua modes expose the same checkpoint stats through replicated objects:
	// checkpoints carry `index`, progress carries the next expected index.
	std::vector<NetworkObjectRecord> lua_records;
	for (int index = 0; index < 3; ++index) {
		NetworkObjectRecord checkpoint;
		checkpoint.type_symbol = 5;
		checkpoint.x = 100 + index * 50;
		checkpoint.y = 200 + index * 25;
		checkpoint.properties.push_back({"index", 1, index, {}});
		checkpoint.properties.push_back({"game_mode", 3, 0, "snake:snake"});
		lua_records.push_back(checkpoint);
	}
	NetworkObjectRecord progress_record;
	progress_record.type_symbol = 6;
	progress_record.owner = 7;
	progress_record.properties.push_back({"game_mode", 3, 0, "snake:snake"});
	progress_record.properties.push_back({"expected", 1, 1, {}});
	lua_records.push_back(progress_record);
	LuaModeCheckpointState lua_state = ReadLuaModeCheckpointState(
		lua_records, "snake:snake", "expected", 5, 6, 0, 7
	);
	Check(
		lua_state.total == 3 && lua_state.has_progress && lua_state.passed == 1,
		"lua mode reads checkpoint total and passed count"
	);
	Check(
		!ReadLuaModeCheckpointState(lua_records, "snake:snake", "expected", 5, 6, 0, 8)
			 .has_progress,
		"lua mode missing station progress"
	);
	lua_records.back().properties.back().int_value = -1;
	lua_state = ReadLuaModeCheckpointState(
		lua_records, "snake:snake", "expected", 5, 6, 0, 7
	);
	Check(
		lua_state.total == 3 && lua_state.passed == 3,
		"lua mode completed chain reports total passed"
	);
	lua_records.pop_back();
	Check(
		ReadLuaModeCheckpointState(lua_records, "snake:snake", "expected", 5, 6, 9, 7)
				.total == 3,
		"lua mode checkpoint total derives from records"
	);
	Check(
		ReadLuaModeCheckpointState({}, "snake:snake", "expected", 5, 6, 9, 7).total == 9,
		"lua mode checkpoint total falls back to setting"
	);
	int lua_x = 0;
	int lua_y = 0;
	Check(
		FindLuaModeCheckpointCoordinates(lua_records, "snake:snake", 5, 2, &lua_x, &lua_y) &&
			lua_x == 200 && lua_y == 250,
		"lua mode checkpoint coordinates by index"
	);
	Check(
		!FindLuaModeCheckpointCoordinates(lua_records, "snake:snake", 5, 3, &lua_x, &lua_y),
		"lua mode missing checkpoint index"
	);

	return failures == 0 ? 0 : 1;
}
