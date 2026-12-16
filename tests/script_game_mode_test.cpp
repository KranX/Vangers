#include "network_game_settings.h"
#include "core/universe.h"
#include "script/behavior_host.h"
#include "script/game_data.h"
#include "script/game_mode.h"
#include "script/live_network.h"
#include "script/live_session.h"
#include "script/lua_runtime.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

class TestNetworkSink final: public vangers::script::LiveNetworkSink {
  public:
	int LocalStation() const override {
		return station;
	}
	int LocalWorld() const override {
		return world;
	}
	int MapSizeX() const override {
		return map_size_x;
	}
	int MapSizeY() const override {
		return map_size_y;
	}
	std::uint32_t NextClientSequence() override {
		return next_seq++;
	}
	std::vector<vangers::script::LiveNetworkObject> Objects() override {
		return entities;
	}
	bool SubmitCreate(
		const vangers::script::LiveNetworkCreateRequest &request,
		std::string *error
	) override {
		(void)error;
		vangers::script::LiveNetworkObject entity;
		entity.id = next_id++;
		entity.object_type = request.object_type;
		entity.type_version = request.type_version;
		entity.owner = static_cast<std::uint8_t>(station);
		entity.world = request.world >= 0 ? static_cast<std::uint16_t>(request.world)
										 : static_cast<std::uint16_t>(world);
		entity.x = request.x;
		entity.y = request.y;
		entity.radius = request.radius;
		entity.revision = 1;
		entity.client_seq = request.client_seq;
		entity.visible_to = request.visible_to;
		entity.team = request.team;
		entity.properties = request.properties;
		entities.push_back(entity);
		creates.push_back(request);
		return true;
	}
	bool SubmitUpdate(
		const vangers::script::LiveNetworkUpdateRequest &request,
		std::string *error
	) override {
		for (vangers::script::LiveNetworkObject &entity : entities) {
			if (entity.id != request.id) {
				continue;
			}
			if (request.has_position) {
				entity.x = request.x;
				entity.y = request.y;
			}
			if (request.has_radius) {
				entity.radius = request.radius;
			}
			if (request.has_visible_to) {
				entity.visible_to = request.visible_to;
			}
			if (request.has_team) {
				entity.team = request.team;
			}
			for (const vangers::script::LiveNetworkProperty &field : request.properties) {
				bool replaced = false;
				for (vangers::script::LiveNetworkProperty &existing : entity.properties) {
					if (existing.name == field.name) {
						existing = field;
						replaced = true;
						break;
					}
				}
				if (!replaced) {
					entity.properties.push_back(field);
				}
			}
			++entity.revision;
			updates.push_back(request);
			return true;
		}
		if (error != nullptr) {
			*error = "object_not_found";
		}
		return false;
	}
	bool SubmitDelete(std::uint64_t id, std::string *error) override {
		for (auto it = entities.begin(); it != entities.end(); ++it) {
			if (it->id == id) {
				entities.erase(it);
				deletes.push_back(id);
				return true;
			}
		}
		if (error != nullptr) {
			*error = "object_not_found";
		}
		return false;
	}

	bool HasCreate(const std::string &type) const {
		return std::any_of(
			creates.begin(),
			creates.end(),
			[&](const vangers::script::LiveNetworkCreateRequest &request) {
				return request.object_type == type;
			}
		);
	}

	std::vector<vangers::script::LiveNetworkObject> entities;
	std::vector<vangers::script::LiveNetworkCreateRequest> creates;
	std::vector<vangers::script::LiveNetworkUpdateRequest> updates;
	std::vector<std::uint64_t> deletes;
	std::uint64_t next_id = 1;
	std::uint32_t next_seq = 1;
	int station = 1;
	int world = 3;
	int map_size_x = 16384;
	int map_size_y = 16384;
};

class TestModeSink final: public vangers::script::LiveModeSink {
  public:
	void Finish(const std::string &reason) override {
		(void)reason;
	}
	void SetCompass(int x, int y, int world) override {
		last_compass_x = x;
		last_compass_y = y;
		last_compass_world = world;
		++compass_calls;
	}
	void SetSpawn(int x, int y) override {
		last_spawn_x = x;
		last_spawn_y = y;
		++spawn_calls;
	}
	void Message(const std::string &text) override {
		(void)text;
	}

	int compass_calls = 0;
	int spawn_calls = 0;
	int last_compass_x = 0;
	int last_compass_y = 0;
	int last_compass_world = -1;
	int last_spawn_x = 0;
	int last_spawn_y = 0;
};

} // namespace

int main() {
	using namespace vangers;
	using namespace vangers::script;

	const std::string data_root = std::string(TEST_DATA_DIR) + "/game_data";
	GameData data;
	std::string error;
	Check(data.LoadDirectory(data_root, &error), "load data", error);

	// Schema 2 built-in mods are compiled by ScriptHost, not by the legacy
	// content-pack TOML loader.
	std::vector<std::string> warnings;
	Check(
		data.LoadContentPacks(std::string(TEST_SCRIPTS_DIR) + "/mods", &warnings, &error),
		"scan shipped schema 2 mods",
		error
	);
	Check(
		data.FindGameMode("snake:snake") == nullptr,
		"schema 2 built-in mods add no content-pack game modes"
	);
	Check(
		data.Types().Find(TypeCategory::Object, "turret:turret") == nullptr,
		"schema 2 built-in mods add no content-pack types"
	);

	// Full live-session startup validates that the shipped mods compile through
	// the schema 2 path and register their behavior types and modes.
	std::error_code ec;
	if (std::filesystem::is_regular_file(
			std::filesystem::path(data_root) / "worlds.prm", ec
		)) {
		LiveScriptSession live(TEST_SCRIPTS_DIR, data_root);
		live.SetExtTypesEnabled(true);
		error.clear();
		Check(live.Initialize(&error), "initialize live session", error);
		const GameModeDefinition *control_point =
			live.ModGameModes().Find("control_point:control_point");
		Check(control_point != nullptr, "schema 2 control_point mode is compiled");
		Check(
			control_point != nullptr && control_point->settings.size() == 1 &&
				control_point->settings[0].name == "hold_ms" &&
				control_point->settings[0].int_value == 30000,
			"schema 2 mode carries its setting default"
		);
		const ModHashSet aggregate = live.AggregateModHashes();
		Check(aggregate.mod_schema_hash != 0, "aggregate mod schema hash");
		Check(aggregate.behavior_hash != 0, "aggregate behavior hash");
		Check(live.LuaObjects() != nullptr, "schema 2 object runtime is available");
		Check(
			live.LuaObjects() != nullptr &&
				live.LuaObjects()->Behaviors().Has("turret:turret"),
			"schema 2 turret type is registered"
		);
		Check(
			live.LuaObjects() != nullptr &&
				live.LuaObjects()->Behaviors().Has("snake:object/checkpoint"),
			"schema 2 snake checkpoint type is registered"
		);
		for (const char *mode_name : {
				 "control_point:control_point",
				 "snake:snake",
				 "timed_race:timed_race",
				 "snake_campaign:snake_campaign",
			 }) {
			const GameModeDefinition *mode = live.ModGameModes().Find(mode_name);
			Check(mode != nullptr, std::string("schema 2 mode compiled: ") + mode_name);
			Check(
				mode != nullptr && mode->kind == "lua",
				std::string("schema 2 mode is a Lua mode: ") + mode_name
			);
		}
		const GameModeDefinition *snake = live.ModGameModes().Find("snake:snake");
		Check(
			snake != nullptr && !snake->settings.empty() &&
				snake->settings[0].name == "checkpoints_number" &&
				snake->settings[0].int_value == 9,
			"snake checkpoints_number default"
		);
		const GameModeDefinition *timed = live.ModGameModes().Find("timed_race:timed_race");
		Check(
			timed != nullptr && !timed->settings.empty() &&
				timed->settings[0].name == "time_limit_seconds" &&
				timed->settings[0].int_value == 180,
			"timed_race time_limit_seconds default"
		);
	}

	// The shipped test mods execute in the live VM with a network sink:
	// control point creates marker/result/score, snake creates checkpoints and
	// progress, and the turret side mod deploys from the Y key and fires a
	// replicated volley.
	{
		LiveScriptSession session(TEST_SCRIPTS_DIR, data_root);
		TestNetworkSink sink;
		sink.next_id = 0x100000001ULL;
		TestModeSink mode_sink;
		session.SetExtTypesEnabled(true);
		session.SetNetworkSink(&sink);
		session.SetModeSink(&mode_sink);
		error.clear();
		Check(session.Initialize(&error), "initialize shipped mods live session", error);
		core::ActorState player;
		player.id = 1;
		player.kind = "player";
		player.has_unit = true;
		player.world = "Fostral";
		player.x = 8000;
		player.y = 8000;
		player.max_armor = 1000;
		player.armor = 1000;
		Check(session.SetActors({player}, &error), "set shipped mods live actor", error);

		LiveGameModeContext mode_ctx;
		mode_ctx.active = true;
		mode_ctx.host = true;
		mode_ctx.world = 3;
		mode_ctx.station = 1;
		mode_ctx.map_size_x = 16384;
		mode_ctx.map_size_y = 16384;
		mode_ctx.tick = 1;
		mode_ctx.now_ms = 1000;
		for (const char *mode_name : {
				 "control_point:control_point",
				 "snake:snake",
				 "timed_race:timed_race",
				 "snake_campaign:snake_campaign",
			 }) {
			mode_ctx.name = mode_name;
			sink.entities.clear();
			sink.creates.clear();
			const int compass_before = mode_sink.compass_calls;
			const int spawn_before = mode_sink.spawn_calls;
			session.SetGameModeContext(mode_ctx);
			session.SetNowMs(1000);
			session.PrepareGameModeWorldEntry();
			if (std::string(mode_name) != "control_point:control_point") {
				Check(
					mode_sink.spawn_calls > spawn_before,
					std::string("mode publishes spawn before world entry: ") + mode_name
				);
			}
			if (std::string(mode_name) == "snake:snake") {
				Check(
					mode_sink.last_spawn_x == 8292 && mode_sink.last_spawn_y == 7892,
					"snake spawn ring point matches map size and station"
				);
			}
			for (int tick = 1; tick <= 8; ++tick) {
				mode_ctx.tick = static_cast<std::uint64_t>(tick);
				mode_ctx.now_ms = 1000 + tick * 16;
				session.SetNowMs(static_cast<std::int64_t>(mode_ctx.now_ms));
				session.SetGameModeContext(mode_ctx);
				error.clear();
				Check(
					session.Tick(static_cast<std::uint64_t>(tick), &error),
					std::string("tick mode ") + mode_name,
					error
				);
			}
			Check(
				session.ModeFailures() == 0 && session.LastModeError().empty(),
				std::string("mode runs without Lua errors: ") + mode_name,
				session.LastModeError()
			);
			Check(
				session.LastLuaError().empty(),
				std::string("mod callbacks run without Lua errors: ") + mode_name,
				session.LastLuaError()
			);
			const std::string mode(mode_name);
			if (mode == "control_point:control_point") {
				Check(sink.HasCreate("control_point:object/marker"), "control point marker created");
				Check(sink.HasCreate("control_point:object/result"), "control point result created");
				Check(sink.HasCreate("control_point:object/score"), "control point score created");
				bool marker_near_bottom = false;
				bool result_near_bottom = false;
				for (const LiveNetworkCreateRequest &request : sink.creates) {
					if (request.object_type == "control_point:object/marker" &&
						request.x == 8192 && request.y == 16184) {
						marker_near_bottom = true;
					}
					if (request.object_type == "control_point:object/result" &&
						request.x == 8192 && request.y == 16184) {
						result_near_bottom = true;
					}
				}
				Check(marker_near_bottom, "control point marker sits 200 above lower border");
				Check(result_near_bottom, "control point result sits 200 above lower border");
				Check(
					mode_sink.compass_calls > compass_before,
					"control point sets compass"
				);
				Check(
					mode_sink.last_compass_x == 8192 &&
						mode_sink.last_compass_y == 16184 &&
						mode_sink.last_compass_world == 3,
					"control point compass targets the lower-border zone"
				);
			} else if (mode == "snake:snake") {
				Check(sink.HasCreate("snake:object/checkpoint"), "snake checkpoints created");
				Check(sink.HasCreate("snake:object/progress"), "snake progress created");
				Check(
					mode_sink.compass_calls > compass_before,
					"snake sees 64-bit replicated objects and sets compass"
				);
			} else if (mode == "timed_race:timed_race") {
				Check(sink.HasCreate("timed_race:object/timer"), "timed race timer created");
				Check(sink.HasCreate("timed_race:object/checkpoint"), "timed race checkpoints created");
				Check(sink.HasCreate("timed_race:object/progress"), "timed race progress created");
				Check(
					mode_sink.compass_calls > compass_before,
					"timed race sees 64-bit replicated objects and sets compass"
				);
			} else if (mode == "snake_campaign:snake_campaign") {
				Check(sink.HasCreate("snake_campaign:object/checkpoint"), "campaign checkpoints created");
				Check(sink.HasCreate("snake_campaign:object/progress"), "campaign progress created");
				Check(
					mode_sink.compass_calls > compass_before,
					"snake campaign sees 64-bit replicated objects and sets compass"
				);
			}
		}

		session.QueueInputKey(28, "Y", true, false);
		mode_ctx.active = false;
		session.SetGameModeContext(mode_ctx);
		session.SetNowMs(1000);
		error.clear();
		Check(session.Tick(9, &error), "tick turret deploy", error);
		Check(session.Tick(10, &error), "tick turret create flush", error);
		Check(session.Tick(11, &error), "tick turret created", error);
		Check(sink.HasCreate("turret:object/turret"), "turret deploys from Y key");
		mode_ctx.active = false;
		session.SetNowMs(3500);
		session.Tick(12, &error);
		session.Tick(13, &error);
		Check(sink.HasCreate("turret:object/fireball"), "turret fires a replicated volley");
		Check(
			session.LastLuaError().empty(),
			"turret callbacks run without Lua errors",
			session.LastLuaError()
		);
		session.Shutdown();
	}

	// A joining client has no host-created marker yet. The control point mode
	// must still publish the compass target and evaluate its zone from the
	// deterministic map position on the very first tick.
	{
		LiveScriptSession session(TEST_SCRIPTS_DIR, data_root);
		TestNetworkSink sink;
		sink.station = 2;
		sink.next_id = 0x200000001ULL;
		TestModeSink mode_sink;
		session.SetExtTypesEnabled(true);
		session.SetNetworkSink(&sink);
		session.SetModeSink(&mode_sink);
		error.clear();
		Check(session.Initialize(&error), "initialize joiner control point session", error);
		core::ActorState player;
		player.id = 1;
		player.kind = "player";
		player.has_unit = true;
		player.world = "Fostral";
		player.x = 8192;
		player.y = 16184;
		player.max_armor = 1000;
		player.armor = 1000;
		Check(session.SetActors({player}, &error), "set joiner control point actor", error);

		LiveGameModeContext mode_ctx;
		mode_ctx.active = true;
		mode_ctx.host = false;
		mode_ctx.name = "control_point:control_point";
		mode_ctx.world = 3;
		mode_ctx.station = 2;
		mode_ctx.map_size_x = 16384;
		mode_ctx.map_size_y = 16384;
		mode_ctx.tick = 1;
		mode_ctx.now_ms = 1000;
		session.SetGameModeContext(mode_ctx);
		session.SetNowMs(1000);
		for (int tick = 1; tick <= 8; ++tick) {
			mode_ctx.tick = static_cast<std::uint64_t>(tick);
			mode_ctx.now_ms = 1000 + tick * 16;
			session.SetNowMs(static_cast<std::int64_t>(mode_ctx.now_ms));
			session.SetGameModeContext(mode_ctx);
			error.clear();
			Check(
				session.Tick(static_cast<std::uint64_t>(tick), &error),
				"tick joiner control point mode",
				error
			);
		}
		Check(
			session.LastLuaError().empty(),
			"joiner control point callbacks run without Lua errors",
			session.LastLuaError()
		);
		Check(
			!sink.HasCreate("control_point:object/marker") &&
				!sink.HasCreate("control_point:object/result"),
			"joiner does not create host control point objects"
		);
		Check(sink.HasCreate("control_point:object/score"), "joiner creates its score");
		Check(
			mode_sink.compass_calls == 8 &&
				mode_sink.last_compass_x == 8192 &&
				mode_sink.last_compass_y == 16184 &&
				mode_sink.last_compass_world == 3,
			"joiner publishes compass before marker replication"
		);
		bool held_zone = false;
		for (const LiveNetworkObject &entity : sink.entities) {
			if (entity.object_type != "control_point:object/score") {
				continue;
			}
			for (const LiveNetworkProperty &property : entity.properties) {
				if (property.name == "hold_ms" && property.int_value > 0) {
					held_zone = true;
				}
			}
		}
		Check(held_zone, "joiner scores inside the deterministic zone");
		session.Shutdown();
	}

	return failures == 0 ? 0 : 1;
}
