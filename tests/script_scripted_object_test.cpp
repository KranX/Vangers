#include "script/behavior_host.h"
#include "script/script_engine.h"
#include "script/script_host.h"
#include "script/scripted_object.h"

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
	BehaviorHost behaviors(engine, host);
	Check(
		behaviors.Register(
			"example:object/beacon",
			"behaviors/test_behavior",
			&error
		),
		"register behavior",
		error
	);
	ScriptedObjectStore objects(behaviors, 3);

	const std::uint32_t first =
		objects.Spawn("example:object/beacon", "Beacon", 10, 20, 30, &error);
	Check(first == 1, "first scripted object id", error);
	Check(objects.Count() == 1, "first scripted object count");
	const ScriptedObject *beacon = objects.Get(first);
	Check(
		beacon != nullptr && beacon->type == "example:object/beacon" &&
			beacon->x == 10 && beacon->y == 20 && beacon->z == 30,
		"scripted object fields"
	);

	const std::uint32_t second =
		objects.Spawn("example:object/beacon", "Second", -1, -2, -3, &error);
	Check(second == 2, "second scripted object id", error);
	Check(objects.Count() == 2, "second scripted object count");

	Check(objects.Tick(7, &error), "tick scripted objects", error);
	ScriptedObject other;
	other.id = 2;
	other.type = "example:object/beacon";
	other.name = "Other";
	Check(objects.Touch(first, other, &error), "touch scripted object", error);

	Check(
		engine.LoadString(
			"local log = assert(vangers.behavior_log) "
			"assert(#log == 5, 'log length ' .. #log) "
			"assert(log[1] == 'spawn:example:object/beacon:Beacon:1:0', log[1]) "
			"assert(log[2] == 'spawn:example:object/beacon:Second:2:0', log[2]) "
			"assert(log[3] == 'tick:1:10:7', log[3]) "
			"assert(log[4] == 'tick:2:-1:7', log[4]) "
			"assert(log[5] == 'touch:1:2', log[5])",
			"scripted object log",
			&error
		),
		"scripted object hooks receive contexts",
		error
	);

	error.clear();
	Check(
		objects.Spawn("example:object/missing", "Missing", 0, 0, 0, &error) == 0,
		"unknown type spawn fails"
	);
	Check(!error.empty(), "unknown type spawn error");
	Check(objects.Count() == 2, "failed spawn leaves no instance");

	error.clear();
	Check(!objects.Despawn(99, &error), "unknown despawn fails");
	Check(!error.empty(), "unknown despawn error");

	Check(objects.Despawn(first, &error), "despawn scripted object", error);
	Check(objects.Count() == 1, "despawn count");
	Check(objects.Get(first) == nullptr, "despawned object is gone");

	// A failing spawn hook must not insert an instance.
	Check(
		behaviors.Register(
			"example:object/spawn_error",
			"behaviors/error_behavior",
			&error
		),
		"register spawn error behavior",
		error
	);
	error.clear();
	Check(
		objects.Spawn("example:object/spawn_error", "Broken", 0, 0, 0, &error) == 0,
		"failing spawn hook fails"
	);
	Check(
		error.find("behavior boom") != std::string::npos,
		"spawn hook error message",
		error
	);
	Check(objects.Count() == 1, "failed spawn hook leaves no instance");

	// Tick errors are reported but other objects still tick.
	Check(
		behaviors.Register(
			"example:object/tick_error",
			"behaviors/error_tick",
			&error
		),
		"register tick error behavior",
		error
	);
	const std::uint32_t ticking =
		objects.Spawn("example:object/beacon", "Ticking", 1, 1, 1, &error);
	Check(ticking != 0, "spawn valid object next to error", error);
	const std::uint32_t broken =
		objects.Spawn("example:object/tick_error", "BrokenTick", 0, 0, 0, &error);
	Check(broken != 0, "spawn tick error object", error);
	error.clear();
	Check(!objects.Tick(8, &error), "tick error is reported");
	Check(
		error.find("tick boom") != std::string::npos,
		"tick hook error message",
		error
	);
	Check(objects.Count() == 3, "objects remain after a tick error");

	// Limit enforcement.
	Check(
		objects.Spawn("example:object/beacon", "Fourth", 0, 0, 0, &error) == 0,
		"object limit is enforced"
	);

	const std::string snapshot = objects.Save();
	ScriptedObjectStore restored(behaviors, 5);
	Check(restored.Load(snapshot, &error), "load scripted object snapshot", error);
	Check(restored.Count() == objects.Count(), "snapshot object count");
	Check(restored.Get(2) != nullptr, "snapshot keeps ids");
	Check(restored.Save() == snapshot, "snapshot round-trip");
	error.clear();
	Check(!restored.Load("VSO1\nbad", &error), "malformed snapshot fails");
	Check(restored.Count() == objects.Count(), "failed load keeps the store");
	error.clear();
	Check(
		!restored.Load("VSO1\n1\tmissing:object/x\tX\t0\t0\t0\n", &error),
		"unknown snapshot type fails"
	);

	// Recovery mode drops unknown types and accepts type-version changes.
	TypeRegistry registry;
	TypeRecord record;
	record.category = TypeCategory::Object;
	record.name = "example:object/beacon";
	record.legacy_name = "beacon";
	record.source_mod = "example";
	record.version = 2;
	Check(registry.Register(record, &error), "register versioned type", error);
	Check(registry.Seal(&error), "seal versioned registry", error);

	ScriptedObjectStore recovered(behaviors, 5);
	recovered.SetRegistry(&registry);
	ScriptedLoadReport report;
	error.clear();
	Check(
		recovered.Load(
			"VSO2\n1\t1\tmissing:object/x\tX\t0\t0\t0\n",
			&error,
			true,
			&report
		),
		"recovery drops an unknown type",
		error
	);
	Check(
		recovered.Count() == 0 && report.dropped == 1 && report.migrated == 0,
		"unknown type is reported and dropped"
	);
	report = {};
	error.clear();
	Check(
		recovered.Load(
			"VSO2\n2\t1\texample:object/beacon\tOld\t0\t0\t0\n",
			&error,
			true,
			&report
		),
		"recovery migrates a type version",
		error
	);
	Check(
		recovered.Count() == 1 && report.migrated == 1 &&
			recovered.Get(2) != nullptr &&
			recovered.Get(2)->version == 2,
		"version change is migrated to the current record"
	);
	error.clear();
	Check(
		!recovered.Load(
			"VSO2\n3\t1\texample:object/beacon\tNew\t0\t0\t0\n",
			&error
		),
		"strict load still rejects a version mismatch"
	);
	Check(recovered.Count() == 1, "failed strict load keeps the store");

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
