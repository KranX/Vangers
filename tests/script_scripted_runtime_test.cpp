#include "script/game_data.h"
#include "script/script_engine.h"
#include "script/script_host.h"
#include "script/scripted_runtime.h"
#include "script/type_registry.h"

#include <iostream>
#include <string>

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

	const std::uint32_t id =
		runtime.Spawn("example:object/runtime", "Runtime", 3, 4, 5, &error);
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
	Check(
		sensors_restored.Initialize(&error),
		"initialize restored sensor runtime",
		error
	);
	Check(
		sensors_restored.Load(sensor_snapshot, &error),
		"restore sensor snapshot",
		error
	);
	Check(
		sensors_restored.Objects().Count() == 1,
		"sensor snapshot round-trip"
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
