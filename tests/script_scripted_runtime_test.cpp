#include "script/game_data.h"
#include "script/script_engine.h"
#include "script/script_host.h"
#include "script/scripted_runtime.h"
#include "script/type_registry.h"

#include <algorithm>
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

} // namespace

int main() {
	using namespace vangers::script;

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

	ScriptedObjectRuntime runtime(engine, host, data);
	Check(runtime.Initialize(&error), "initialize runtime", error);
	Check(runtime.Behaviors().Has("example:object/runtime"), "runtime behavior");

	const std::uint32_t id = runtime.Spawn("example:object/runtime", "Runtime", 3, 4, 5, &error);
	Check(id == 1, "runtime spawn id", error);
	Check(runtime.Tick(9, &error), "runtime tick", error);
	const std::string snapshot = runtime.Save();
	Check(!snapshot.empty(), "runtime snapshot");

	ScriptedObjectRuntime restored(engine, host, data);
	Check(restored.Initialize(&error), "initialize restored runtime", error);
	Check(restored.Load(snapshot, &error), "restore runtime snapshot", error);
	Check(restored.Objects().Get(id) != nullptr, "restored runtime object");
	Check(restored.Save() == snapshot, "restored runtime round-trip");
	Check(restored.Despawn(id, &error), "despawn runtime object", error);

	ScriptedObjectRuntime sensors(engine, host, data, TypeCategory::Sensor);
	Check(sensors.Initialize(&error), "initialize sensor runtime", error);
	const std::uint32_t sensor_id =
		sensors.Spawn("example:sensor/runtime", "Sensor", 1, 2, 3, &error);
	Check(sensor_id == 1, "sensor spawn id", error);
	const std::string sensor_snapshot = sensors.Save();
	ScriptedObjectRuntime sensors_restored(engine, host, data, TypeCategory::Sensor);
	Check(sensors_restored.Initialize(&error), "initialize restored sensor runtime", error);
	Check(sensors_restored.Load(sensor_snapshot, &error), "restore sensor snapshot", error);
	Check(sensors_restored.Objects().Count() == 1, "sensor snapshot round-trip");

	// Schema 2 mods bind real `mod:start` callbacks and run them in the live
	// VM. The turret fixture is the single-player acceptance path for P0-11.
	error.clear();
	Check(host.LoadMods("modules/mods_schema2_live", &error), "load live schema2 mod", error);
	ScriptedObjectRuntime live(engine, host, data);
	Check(live.Initialize(&error), "initialize live schema2 runtime", error);
	Check(
		live.Behaviors().Has("live:object/turret"),
		"live schema2 canonical type"
	);
	Check(live.Behaviors().Has("live:turret"), "live schema2 alias type");
	std::vector<std::string> logs;
	live.Behaviors().SetLogCallback(
		[&](std::string_view module, std::string_view line) {
			logs.push_back(std::string(module) + ":" + std::string(line));
		}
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
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line.find("live:tick\t1\t16") != std::string::npos;
		}),
		"live schema2 on_tick log"
	);
	Check(
		std::any_of(logs.begin(), logs.end(), [](const std::string &line) {
			return line.find("live:damage\t1\t5\t2") != std::string::npos;
		}),
		"live schema2 on_damage log"
	);
	Check(live.Behaviors().HasMode("live:hold"), "live schema2 mode");
	Check(live.Behaviors().ModeCount() == 1, "live schema2 mode count");
	Check(live.Behaviors().StartMode("live:hold", &error), "live schema2 mode start", error);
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
			return line.find("live:mode host flag\tfalse") != std::string::npos;
		}),
		"live schema2 mode is_host",
		log_dump
	);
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

	// An unsealed catalog must not initialize the factory.
	GameData unsealed;
	Check(
		unsealed.LoadDirectory(std::string(TEST_DATA_DIR) + "/game_data", &error),
		"load unsealed data",
		error
	);
	ScriptedObjectRuntime invalid(engine, host, unsealed);
	error.clear();
	Check(!invalid.Initialize(&error), "unsealed runtime fails");
	Check(!error.empty(), "unsealed runtime error");

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
