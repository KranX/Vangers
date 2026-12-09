#include "script/behavior_host.h"
#include "script/script_engine.h"
#include "script/script_host.h"
#include "script/scripted_object.h"
#include "script/type_registry.h"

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
	Check(behaviors.Count() == 1, "behavior count");
	Check(behaviors.Has("example:object/beacon"), "behavior lookup");

	error.clear();
	Check(
		!behaviors.Register(
			"example:object/beacon",
			"behaviors/test_behavior",
			&error
		),
		"duplicate behavior is rejected"
	);
	Check(!error.empty(), "duplicate behavior error");

	error.clear();
	Check(
		!behaviors.Register("beacon", "behaviors/test_behavior", &error),
		"invalid behavior type is rejected"
	);
	Check(!error.empty(), "invalid behavior type error");

	error.clear();
	Check(
		!behaviors.Register("example:object/missing", "behaviors/missing", &error),
		"missing behavior module is rejected"
	);
	Check(!error.empty(), "missing behavior module error");

	error.clear();
	Check(
		!behaviors.Register("example:object/value", "behaviors/bad_value", &error),
		"non-table behavior module is rejected"
	);
	Check(!error.empty(), "non-table behavior error");

	error.clear();
	Check(
		!behaviors.Register("example:object/hook", "behaviors/bad_hook", &error),
		"invalid behavior hook is rejected"
	);
	Check(!error.empty(), "invalid behavior hook error");

	BehaviorContext context;
	context.id = 1;
	context.type = "example:object/beacon";
	context.name = "Beacon";
	context.x = 10;
	context.y = 20;
	context.z = 0;
	context.tick = 5;

	Check(behaviors.Spawn(context, &error), "spawn hook", error);
	Check(behaviors.Tick(context, &error), "tick hook", error);
	BehaviorContext other;
	other.id = 2;
	other.type = "example:object/other";
	Check(behaviors.Touch(context, other, &error), "touch hook", error);
	Check(behaviors.Destroy(context, &error), "destroy hook", error);

	Check(
		engine.LoadString(
			"local log = assert(vangers.behavior_log, 'behavior log') "
			"assert(#log == 4, 'log length ' .. #log) "
			"assert(log[1] == 'spawn:example:object/beacon:Beacon:1:5', log[1]) "
			"assert(log[2] == 'tick:1:10:5', log[2]) "
			"assert(log[3] == 'touch:1:2', log[3]) "
			"assert(log[4] == 'destroy:1', log[4])",
			"behavior log",
			&error
		),
		"behavior hooks receive the context",
		error
	);

	error.clear();
	BehaviorContext unknown = context;
	unknown.type = "example:object/unknown";
	Check(!behaviors.Tick(unknown, &error), "unknown behavior hook fails");
	Check(!error.empty(), "unknown behavior error");

	Check(
		behaviors.Register(
			"example:object/error",
			"behaviors/error_behavior",
			&error
		),
		"register error behavior",
		error
	);
	BehaviorContext error_context = context;
	error_context.type = "example:object/error";
	error.clear();
	Check(!behaviors.Spawn(error_context, &error), "behavior error is reported");
	Check(
		error.find("behavior boom") != std::string::npos,
		"behavior error message",
		error
	);

	// Other behaviors still run after an isolated Lua error.
	Check(behaviors.Tick(context, &error), "valid behavior after error", error);

	Check(
		behaviors.Register(
			"example:object/loop",
			"behaviors/loop_tick",
			&error
		),
		"register loop behavior",
		error
	);
	BehaviorContext loop_context = context;
	loop_context.type = "example:object/loop";
	error.clear();
	Check(!behaviors.Tick(loop_context, &error), "runaway tick is stopped");
	Check(
		error.find("instruction budget") != std::string::npos,
		"runaway tick reports the instruction budget",
		error
	);
	Check(behaviors.Tick(context, &error), "valid behavior after budget error", error);

	Check(
		engine.LoadString(
			"function loop_decision() while true do end end\n"
			"function ok_decision() return 7 end",
			"decision budget functions",
			&error
		),
		"load decision budget functions",
		error
	);
	error.clear();
	Check(
		!engine.CallDecision("loop_decision", {}, nullptr, &error),
		"runaway decision is stopped"
	);
	Check(
		error.find("instruction budget") != std::string::npos,
		"runaway decision reports the instruction budget",
		error
	);
	std::vector<DecisionValue> decision_results;
	Check(
		engine.CallDecision("ok_decision", {}, &decision_results, &error),
		"decision after budget error",
		error
	);
	Check(
		decision_results.size() == 1 && decision_results[0].AsInt() == 7,
		"decision after budget error returns"
	);

	// Sealed registry metadata can drive behavior registration and object
	// spawning. Types without a registry record are rejected by the factory.
	TypeRegistry registry;
	TypeRecord record;
	record.category = TypeCategory::Object;
	record.name = "example:object/registry";
	record.source_mod = "example";
	record.behavior = "behaviors/test_behavior";
	Check(registry.Register(record, &error), "register registry object", error);
	Check(registry.Seal(&error), "seal registry", error);
	BehaviorHost registry_behaviors(engine, host);
	Check(
		registry_behaviors.RegisterFromRegistry(registry, &error) == 1,
		"register behaviors from registry",
		error
	);
	Check(registry_behaviors.Has("example:object/registry"), "registry behavior lookup");
	ScriptedObjectStore registry_objects(registry_behaviors, 4);
	registry_objects.SetRegistry(&registry);
	Check(
		registry_objects.Spawn("example:object/registry", "Registry", 5, 6, 7, &error) != 0,
		"registry-backed spawn",
		error
	);
	Check(registry_objects.Count() == 1, "registry-backed object count");
	error.clear();
	Check(
		registry_objects.Spawn("example:object/beacon", "NoRegistry", 0, 0, 0, &error) == 0,
		"unregistered type is rejected"
	);
	Check(!error.empty(), "unregistered type error");

	engine.Shutdown();

	ScriptLimits timed_limits;
	timed_limits.instruction_budget = 1'000'000'000;
	timed_limits.wall_clock_budget_ms = 20;
	ScriptEngine timed(timed_limits);
	Check(timed.Initialize(&error), "initialize timed engine", error);
	Check(
		timed.LoadString(
			"function spin() while true do end end",
			"timed spin function",
			&error
		),
		"load timed spin function",
		error
	);
	error.clear();
	Check(!timed.CallDecision("spin", {}, nullptr, &error), "wall-clock spin is stopped");
	Check(
		error.find("wall-clock") != std::string::npos,
		"wall-clock spin reports the budget",
		error
	);
	timed.Shutdown();

	return failures == 0 ? 0 : 1;
}
