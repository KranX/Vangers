#include "script/game_data.h"
#include "script/live_network.h"
#include "script/script_engine.h"
#include "script/script_host.h"
#include "script/lua_runtime.h"
#include "script/type_registry.h"

#include <algorithm>
#include <iostream>
#include <map>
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

class RecordingNetworkSink final: public vangers::script::LiveNetworkSink {
  public:
	std::vector<vangers::script::LiveNetworkObject> Objects() override {
		std::vector<vangers::script::LiveNetworkObject> result;
		for (const auto &entry : stored) {
			result.push_back(entry.second);
		}
		return result;
	}

	bool SubmitCreate(
		const vangers::script::LiveNetworkCreateRequest &request,
		std::string *error
	) override {
		creates.push_back(request);
		if (reject) {
			if (error != nullptr) {
				*error = "server rejected create";
			}
			return false;
		}
		if (defer_accept) {
			// Simulates a request accepted into the transport queue whose
			// OBJECT_REJECTED arrives asynchronously.
			return true;
		}
		vangers::script::LiveNetworkObject entity;
		entity.id = next_id++;
		entity.object_type = request.object_type;
		entity.type_version = request.type_version;
		entity.world = static_cast<std::uint16_t>(request.world < 0 ? 0 : request.world);
		entity.x = request.x;
		entity.y = request.y;
		entity.radius = request.radius;
		entity.revision = 1;
		entity.client_seq = request.client_seq;
		entity.visible_to = request.visible_to;
		entity.team = request.team;
		entity.properties = request.properties;
		stored[entity.id] = entity;
		return true;
	}

	bool SubmitUpdate(
		const vangers::script::LiveNetworkUpdateRequest &request,
		std::string *error
	) override {
		updates.push_back(request);
		if (reject) {
			if (error != nullptr) {
				*error = "server rejected update";
			}
			return false;
		}
		auto found = stored.find(request.id);
		if (found == stored.end()) {
			return true;
		}
		if (request.has_position) {
			found->second.x = request.x;
			found->second.y = request.y;
		}
		if (request.has_radius) {
			found->second.radius = request.radius;
		}
		if (request.has_visible_to) {
			found->second.visible_to = request.visible_to;
		}
		if (request.has_team) {
			found->second.team = request.team;
		}
		for (const vangers::script::LiveNetworkProperty &field : request.properties) {
			bool replaced = false;
			for (vangers::script::LiveNetworkProperty &existing : found->second.properties) {
				if (existing.name == field.name) {
					existing = field;
					replaced = true;
					break;
				}
			}
			if (!replaced) {
				found->second.properties.push_back(field);
			}
		}
		++found->second.revision;
		return true;
	}

	bool SubmitDelete(std::uint64_t id, std::string *error) override {
		deletes.push_back(id);
		if (reject) {
			if (error != nullptr) {
				*error = "server rejected delete";
			}
			return false;
		}
		stored.erase(id);
		return true;
	}

	int LocalStation() const override {
		return 2;
	}
	int LocalWorld() const override {
		return 7;
	}
	int MapSizeX() const override {
		return 100;
	}
	int MapSizeY() const override {
		return 200;
	}

	std::map<std::uint64_t, vangers::script::LiveNetworkObject> stored;
	std::vector<vangers::script::LiveNetworkCreateRequest> creates;
	std::vector<vangers::script::LiveNetworkUpdateRequest> updates;
	std::vector<std::uint64_t> deletes;
	std::uint64_t next_id = 1;
	bool reject = false;
	bool defer_accept = false;
};

} // namespace

int main() {	using namespace vangers::script;

	std::string error;
	ScriptEngine engine;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_DATA_DIR);

	GameData data;
	Check(
		data.LoadDirectory(std::string(TEST_DATA_DIR) + "/game_data", &error),
		"load game data",
		error
	);
	TypeRecord record;
	record.category = TypeCategory::Object;
	record.name = "example:object/runtime";
	record.source_mod = "example";
	record.behavior = "behaviors/test_behavior";
	Check(data.RegisterType(record, &error), "register runtime type", error);
	TypeRecord sensor_record;
	sensor_record.category = TypeCategory::Sensor;
	sensor_record.name = "example:sensor/runtime";
	sensor_record.source_mod = "example";
	sensor_record.behavior = "behaviors/test_behavior";
	Check(data.RegisterType(sensor_record, &error), "register sensor type", error);
	Check(data.SealTypes(&error), "seal runtime types", error);

	LuaObjectRuntime runtime(engine, host, data);
	Check(runtime.Initialize(&error), "initialize runtime", error);
	Check(runtime.Behaviors().Has("example:object/runtime"), "runtime behavior");

	const std::uint32_t id = runtime.Spawn("example:object/runtime", "Runtime", 3, 4, 5, &error);
	Check(id == 1, "runtime spawn id", error);
	Check(runtime.Tick(9, &error), "runtime tick", error);
	const std::string snapshot = runtime.Save();
	Check(!snapshot.empty(), "runtime snapshot");

	LuaObjectRuntime restored(engine, host, data);
	Check(restored.Initialize(&error), "initialize restored runtime", error);
	Check(restored.Load(snapshot, &error), "restore runtime snapshot", error);
	Check(restored.Objects().Get(id) != nullptr, "restored runtime object");
	Check(restored.Save() == snapshot, "restored runtime round-trip");
	Check(restored.Despawn(id, &error), "despawn runtime object", error);

	LuaObjectRuntime sensors(engine, host, data, TypeCategory::Sensor);
	Check(sensors.Initialize(&error), "initialize sensor runtime", error);
	const std::uint32_t sensor_id =
		sensors.Spawn("example:sensor/runtime", "Sensor", 1, 2, 3, &error);
	Check(sensor_id == 1, "sensor spawn id", error);
	const std::string sensor_snapshot = sensors.Save();
	LuaObjectRuntime sensors_restored(engine, host, data, TypeCategory::Sensor);
	Check(sensors_restored.Initialize(&error), "initialize restored sensor runtime", error);
	Check(sensors_restored.Load(sensor_snapshot, &error), "restore sensor snapshot", error);
	Check(sensors_restored.Objects().Count() == 1, "sensor snapshot round-trip");

	// Schema 2 mods bind real `mod:start` callbacks and run them in the live
	// VM. The turret fixture is the single-player acceptance path for P0-11.
	error.clear();
	Check(host.LoadMods("modules/mods_schema2_live", &error), "load live schema2 mod", error);
	LuaObjectRuntime live(engine, host, data);
	std::vector<std::string> logs;
	live.Behaviors().SetLogCallback(
		[&](std::string_view module, std::string_view line) {
			logs.push_back(std::string(module) + ":" + std::string(line));
		}
	);
	Check(live.Initialize(&error), "initialize live schema2 runtime", error);
	Check(
		live.Behaviors().Has("live:object/turret"),
		"live schema2 canonical type"
	);
	Check(live.Behaviors().Has("live:turret"), "live schema2 alias type");
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:ctx mods\thelper";
		}),
		"live ctx.mods exposes dependency public values"
	);
	Check(
		engine.LoadString(
			"assert(vangers.mods.helper.has_net() == false)",
			"live ctx gating",
			&error
		),
		"live ctx gating hides undeclared net capability",
		error
	);
	Check(
		engine.LoadString(
			"local ok, message = vangers.mods.helper.try_write(); "
			"assert(ok == false); "
			"assert(type(message) == 'string' and message:find('ctx_read_only'))",
			"live ctx read-only",
			&error
		),
		"live ctx is read-only",
		error
	);
	const std::uint32_t turret_id =
		live.Spawn("live:object/turret", "Turret", 10, 20, 30, &error);
	Check(turret_id == 1, "live schema2 spawn", error);
	Check(live.Tick(16, &error), "live schema2 tick", error);
	Check(live.Damage(turret_id, 5, 2, &error), "live schema2 damage", error);
	Check(live.Despawn(turret_id, &error), "live schema2 despawn", error);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line.find("live:create\t1\t0") != std::string::npos;
		}),
		"live schema2 on_create log"
	);
	bool long_log_truncated = false;
	for (const std::string &line : logs) {
		if (line.rfind("live:long\t", 0) == 0) {
			long_log_truncated = line.size() == 5 + 1024;
		}
	}
	Check(long_log_truncated, "live ctx.log is truncated to 1024 bytes");
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line.find("live:tick\t1\t16") != std::string::npos;
		}),
		"live schema2 on_tick log"
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line.find("live:diag\t1\t16\t0\t0") != std::string::npos;
		}),
		"live schema2 diagnostics report"
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line.find("live:damage\t1\t5\t2") != std::string::npos;
		}),
		"live schema2 on_damage log"
	);
	Check(live.Behaviors().HasMode("live:hold"), "live schema2 mode");
	Check(live.Behaviors().ModeCount() == 1, "live schema2 mode count");
	int compass_calls = 0;
	int spawn_calls = 0;
	int compass_world = -1;
	live.SetModeContext(true, true, 3, 7, 42, 5000, 100, 200);
	live.SetModeIntentCallbacks(
		[&](int x, int y, int world) {
			++compass_calls;
			compass_world = world;
			Check(x == 11 && y == 22, "schema2 compass intent values");
		},
		[&](int x, int y) {
			++spawn_calls;
			Check(x == 33 && y == 44, "schema2 spawn intent values");
		}
	);
	Check(live.Behaviors().StartMode("live:hold", &error), "live schema2 mode start", error);
	Check(live.FlushNetwork(&error), "live schema2 net flush", error);
	Check(live.Behaviors().TickMode("live:hold", 33, &error), "live schema2 mode tick", error);
	Check(
		live.Behaviors().HostStartMode("live:hold", &error),
		"live schema2 mode host start",
		error
	);
	Check(
		live.Behaviors().FinishMode("live:hold", "held", &error),
		"live schema2 mode finish",
		error
	);
	Check(live.Behaviors().ModeFinished("live:hold"), "live schema2 mode finished");
	Check(
		live.Behaviors().ModeFinishReason("live:hold") == "held",
		"live schema2 mode finish reason"
	);
	Check(
		!live.Behaviors().FinishMode("live:hold", "again", &error),
		"live schema2 second finish fails"
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:mode start\t30000";
		}),
		"live schema2 mode start log"
	);
	std::string log_dump;
	for (const std::string &line : logs) {
		log_dump += line;
		log_dump += '\n';
	}
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line.find("live:mode type\tlive:turret") != std::string::npos;
		}),
		"live schema2 mode object type",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line.find("live:mode context\tlive:hold\t30000") != std::string::npos;
		}),
		"live schema2 mode context",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line.find("live:mode host flag\ttrue") != std::string::npos;
		}),
		"live schema2 mode is_host",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:mode compass\tok";
		}),
		"live schema2 mode compass",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:mode spawn\tok";
		}),
		"live schema2 mode spawn",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:mode world\t3";
		}),
		"live schema2 mode world",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:mode tick\t42";
		}),
		"live schema2 mode tick",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:mode time\t5000";
		}),
		"live schema2 mode time",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:mode map\t100\t200";
		}),
		"live schema2 mode map size",
		log_dump
	);
	Check(
		compass_calls == 1 && compass_world == 3,
		"live schema2 compass intent"
	);
	Check(spawn_calls == 1, "live schema2 spawn intent");
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:net connected\tfalse";
		}),
		"live net status",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:net creation state\tcreated";
		}),
		"live net creation state",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:net created\t1\t7";
		}),
		"live net created",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:net find\t1";
		}),
		"live net find",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:net get\t7\t1";
		}),
		"live net get",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:net set\t11";
		}),
		"live net set",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:net delete\ttrue";
		}),
		"live net delete",
		log_dump
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:mode tick\t33";
		}),
		"live schema2 mode tick log"
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:mode host";
		}),
		"live schema2 mode host log"
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:mode finish\theld";
		}),
		"live schema2 mode finish log"
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line.find("live:destroy\t1\tdespawned") != std::string::npos;
		}),
		"live schema2 on_destroy log"
	);
	Check(live.Stop(&error), "live schema2 stop", error);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line == "live:stop";
		}),
		"live schema2 on_stop log"
	);
	Check(
		!live.Spawn("live:object/turret", "Stopped", 0, 0, 0, &error),
		"live schema2 spawn after stop fails"
	);

	// Network-backed ctx.net.objects: create is pending until the tick flush,
	// updates coalesce, revisions advance, and server rejections reach
	// on_rejected.
	error.clear();
	RecordingNetworkSink net_sink;
	const std::uint64_t high_id = 0x100000001ULL;
	net_sink.next_id = high_id;
	Check(host.LoadMods("modules/mods_schema2_net", &error), "load net schema2 mod", error);
	LuaObjectRuntime net_runtime(engine, host, data);
	net_runtime.SetNetworkSink(&net_sink);
	Check(net_runtime.Initialize(&error), "initialize net schema2 runtime", error);
	Check(net_runtime.Behaviors().Has("net:object/marker"), "net schema2 type");
	std::vector<std::string> net_logs;
	net_runtime.Behaviors().SetLogCallback(
		[&](std::string_view module, std::string_view line) {
			net_logs.push_back(std::string(module) + ":" + std::string(line));
		}
	);
	Check(
		engine.LoadString(
			"assert(vangers.mods.net.net_create() == 'pending')",
			"net create pending",
			&error
		),
		"net create starts pending",
		error
	);
	Check(net_runtime.FlushNetwork(&error), "net create flush", error);
	Check(net_sink.creates.size() == 1, "net create submitted");
	Check(
		net_sink.creates.size() == 1 && net_sink.creates[0].object_type == "net:object/marker" &&
			net_sink.creates[0].x == 5 && net_sink.creates[0].y == 6,
		"net create request payload"
	);
	Check(
		engine.LoadString(
			"assert(vangers.mods.net.net_state() == 'pending')",
			"net create still pending before server record",
			&error
		),
		"net create waits for server acknowledgement",
		error
	);
	Check(net_runtime.FlushNetwork(&error), "net create settle flush", error);
	Check(
		engine.LoadString(
			"assert(vangers.mods.net.net_state() == 'created')",
			"net create state",
			&error
		),
		"net create resolves created",
		error
	);
	Check(
		std::any_of(net_logs.begin(), net_logs.end(), [](const std::string &line) {
			return line.find("net:created_cb\t4294967297\t3") != std::string::npos;
		}),
		"net on_created callback with 64-bit id"
	);
	Check(
		std::any_of(net_logs.begin(), net_logs.end(), [](const std::string &line) {
			return line.find("net:global_created\t4294967297\t3") != std::string::npos;
		}),
		"net global created event with 64-bit id"
	);
	Check(
		engine.LoadString(
			"assert(vangers.mods.net.net_object():id() == 4294967297)\n"
			"assert(vangers.mods.net.net_find_id() == 4294967297)\n"
			"assert(vangers.mods.net:net_get_value(4294967297) == 3)\n",
			"net 64-bit id lookup",
			&error
		),
		"net find/get preserve 64-bit id",
		error
	);
	Check(
		engine.LoadString(
			"assert(vangers.mods.net.net_set() == 1)",
			"net set revision",
			&error
		),
		"net set queues at revision 1",
		error
	);
	Check(net_runtime.FlushNetwork(&error), "net update flush", error);
	Check(net_sink.updates.size() == 1, "coalesced update submitted");
	if (net_sink.updates.size() == 1) {
		const auto &update = net_sink.updates[0];
		Check(update.id == high_id, "net update 64-bit id");
		Check(update.revision == 1, "net update revision");
		const auto value = std::find_if(
			update.properties.begin(),
			update.properties.end(),
			[](const vangers::script::LiveNetworkProperty &field) {
				return field.name == "value";
			}
		);
		const auto active = std::find_if(
			update.properties.begin(),
			update.properties.end(),
			[](const vangers::script::LiveNetworkProperty &field) {
				return field.name == "active";
			}
		);
		Check(
			value != update.properties.end() && value->int_value == 20,
			"net coalesced property value"
		);
		Check(
			active != update.properties.end() && active->int_value == 1,
			"net coalesced boolean"
		);
		Check(
			update.has_visible_to && update.visible_to == "team",
			"net visible_to update"
		);
		Check(
			update.has_team && update.team == 4,
			"net team update"
		);
	}
	Check(
		engine.LoadString(
			"assert(vangers.mods.net.net_object():revision() == 2)",
			"net update revision",
			&error
		),
		"net revision advances after update",
		error
	);
	Check(
		engine.LoadString(
			"local view = vangers.mods.net.net_object():view(); "
			"assert(view.model == 'Bug' and view.label == 'Marker')",
			"net view",
			&error
		),
		"net view set",
		error
	);
	Check(
		engine.LoadString(
			"assert(vangers.mods.net.net_delete())",
			"net delete",
			&error
		),
		"net delete queues",
		error
	);
	Check(net_runtime.FlushNetwork(&error), "net delete flush", error);
	Check(net_sink.deletes.size() == 1, "net delete submitted");
	Check(
		net_sink.deletes.size() == 1 && net_sink.deletes[0] == high_id,
		"net delete 64-bit id"
	);
	Check(
		std::any_of(net_logs.begin(), net_logs.end(), [](const std::string &line) {
			return line.find("net:global_removed\t4294967297\tdeleted") != std::string::npos;
		}),
		"net removed event with 64-bit id"
	);

	net_sink.reject = true;
	Check(
		engine.LoadString(
			"assert(vangers.mods.net.net_create() == 'pending')",
			"net rejected create pending",
			&error
		),
		"net rejected create starts pending",
		error
	);
	error.clear();
	Check(!net_runtime.FlushNetwork(&error), "net rejected create flush");
	Check(
		engine.LoadString(
			"assert(vangers.mods.net.net_state() == 'rejected')",
			"net rejected state",
			&error
		),
		"net create resolves rejected",
		error
	);
	Check(
		std::any_of(net_logs.begin(), net_logs.end(), [](const std::string &line) {
			return line.find("net:rejected_cb\tserver_rejected") != std::string::npos;
		}),
		"net on_rejected callback"
	);
	net_sink.reject = false;
	net_sink.defer_accept = true;
	Check(
		engine.LoadString(
			"assert(vangers.mods.net.net_create() == 'pending')",
			"net async create pending",
			&error
		),
		"net async create starts pending",
		error
	);
	Check(net_runtime.FlushNetwork(&error), "net async create flush", error);
	Check(
		!net_sink.creates.empty() && net_sink.creates.back().client_seq != 0,
		"net async create has a client sequence"
	);
	const std::uint32_t async_seq = net_sink.creates.back().client_seq;
	std::string reject_error;
	Check(
		net_runtime.Behaviors().RejectCreation(
			async_seq,
			"not_authorized",
			"slot denied",
			&reject_error
		),
		"net async rejection reaches the pending creation",
		reject_error
	);
	Check(net_runtime.FlushNetwork(&error), "net async reject flush", error);
	Check(
		engine.LoadString(
			"assert(vangers.mods.net.net_state() == 'rejected')",
			"net async rejected state",
			&error
		),
		"net async create resolves rejected",
		error
	);
	Check(
		std::any_of(net_logs.begin(), net_logs.end(), [](const std::string &line) {
			return line.find("net:rejected_cb\tnot_authorized\tslot denied") !=
				   std::string::npos;
		}),
		"net async on_rejected callback"
	);
	net_sink.defer_accept = false;
	Check(net_runtime.Stop(&error), "stop net schema2 runtime", error);

	// An unsealed catalog must not initialize the factory.
	GameData unsealed;
	Check(
		unsealed.LoadDirectory(std::string(TEST_DATA_DIR) + "/game_data", &error),
		"load unsealed data",
		error
	);
	LuaObjectRuntime invalid(engine, host, unsealed);
	error.clear();
	Check(!invalid.Initialize(&error), "unsealed runtime fails");
	Check(!error.empty(), "unsealed runtime error");

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
