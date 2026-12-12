#include "script/script_engine.h"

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

bool Load(
	vangers::script::ScriptEngine &engine,
	const std::string &chunk,
	const std::string &name
) {
	std::string error;
	const bool loaded = engine.LoadString(chunk, name, &error);
	Check(loaded, name, error);
	return loaded;
}

bool NumberIs(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	double expected
) {
	std::string error;
	double value = 0;
	if (!engine.EvaluateNumber(expression, &value, &error)) {
		Check(false, "evaluate " + expression, error);
		return false;
	}
	return value == expected;
}

const char *kRegisterRuntime =
	"runtime_once = 0\n"
	"runtime_every = 0\n"
	"runtime_sub = 0\n"
	"assert(vangers.timer.after(10, function() runtime_once = runtime_once + 1 end, "
	"'persist_once') > 0)\n"
	"assert(vangers.timer.every(4, function() runtime_every = runtime_every + 1 end, "
	"'persist_every') > 0)\n"
	"vangers.events.on('world.tick', function() runtime_sub = runtime_sub + 1 end, "
	"'persist_sub')\n";

} // namespace

int main() {
	using namespace vangers::script;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(Load(engine, kRegisterRuntime, "register runtime"), "register runtime");

	Check(engine.UpdateTimers(5, &error), "advance to tick 5", error);
	Check(NumberIs(engine, "runtime_once", 0), "one-shot waits");
	Check(NumberIs(engine, "runtime_every", 1), "repeating timer fired");

	std::string saved;
	Check(engine.SaveRuntimeState(&saved, &error), "save runtime state", error);
	Check(saved.rfind("VTS1", 0) == 0, "runtime state magic");
	Check(saved.size() > 16, "runtime state has named records");

	ScriptEngine restored;
	Check(restored.Initialize(&error), "initialize restored engine", error);
	Check(Load(restored, kRegisterRuntime, "register restored runtime"), "register restored");
	Check(restored.LoadRuntimeState(saved, &error), "load runtime state", error);

	Check(restored.UpdateTimers(8, &error), "restored tick 8", error);
	Check(NumberIs(restored, "runtime_once", 0), "restored one-shot waits");
	Check(NumberIs(restored, "runtime_every", 0), "restored repeating waits");
	Check(restored.UpdateTimers(9, &error), "restored tick 9", error);
	Check(NumberIs(restored, "runtime_every", 1), "restored repeating fires on remaining");
	Check(restored.UpdateTimers(10, &error), "restored tick 10", error);
	Check(NumberIs(restored, "runtime_once", 1), "restored one-shot fires on remaining");
	Check(restored.UpdateTimers(13, &error), "restored tick 13", error);
	Check(NumberIs(restored, "runtime_every", 2), "restored interval continues");
	Check(restored.Emit("world.tick", 13, &error), "restored subscription emits", error);
	Check(NumberIs(restored, "runtime_sub", 1), "restored subscription callback");

	Check(
		Load(
			restored,
			"local ok = pcall(function()\n"
			"  vangers.timer.after(1, function() end, 'persist_every')\n"
			"end)\n"
			"assert(not ok, 'duplicate timer name must fail')",
			"duplicate timer name"
		),
		"duplicate timer name"
	);
	Check(
		Load(
			restored,
			"local ok = pcall(function()\n"
			"  vangers.events.on('world.tick', function() end, 'persist_sub')\n"
			"end)\n"
			"assert(not ok, 'duplicate subscription name must fail')",
			"duplicate subscription name"
		),
		"duplicate subscription name"
	);
	Check(
		Load(
			restored,
			"local ok = pcall(function()\n"
			"  vangers.timer.after(1, function() end, '')\n"
			"end)\n"
			"assert(not ok, 'empty timer name must fail')\n"
			"ok = pcall(function()\n"
			"  vangers.events.on('world.tick', function() end, string.rep('x', 65))\n"
			"end)\n"
			"assert(not ok, 'long subscription name must fail')",
			"runtime names"
		),
		"runtime names"
	);

	error.clear();
	Check(!restored.LoadRuntimeState("bad", &error), "bad runtime state fails");
	Check(!error.empty(), "bad runtime state error", error);

	error.clear();
	Check(
		!restored.LoadRuntimeState(saved.substr(0, saved.size() - 1), &error),
		"truncated runtime state fails"
	);
	Check(!error.empty(), "truncated runtime state error", error);

	std::string future = saved;
	future[4] = 2;
	error.clear();
	Check(!restored.LoadRuntimeState(future, &error), "future runtime state fails");
	Check(!error.empty(), "future runtime state error", error);

	ScriptEngine late;
	Check(late.Initialize(&error), "initialize late engine", error);
	Check(late.LoadRuntimeState(saved, &error), "load runtime before scripts", error);
	Check(Load(late, kRegisterRuntime, "register late runtime"), "register late runtime");
	Check(late.UpdateTimers(9, &error), "late tick 9", error);
	Check(NumberIs(late, "runtime_every", 1), "late repeating timer applied");
	Check(late.UpdateTimers(10, &error), "late tick 10", error);
	Check(NumberIs(late, "runtime_once", 1), "late one-shot timer applied");
	late.Shutdown();

	ScriptEngine empty;
	Check(empty.Initialize(&error), "initialize empty engine", error);
	Check(Load(empty, "vangers.timer.after(1, function() end)", "unnamed timer"), "unnamed timer");
	std::string empty_state;
	Check(empty.SaveRuntimeState(&empty_state, &error), "save unnamed runtime", error);
	Check(
		empty_state.size() == 24,
		"unnamed runtime has header only",
		std::to_string(empty_state.size())
	);
	Check(empty.LoadRuntimeState(empty_state, &error), "load unnamed runtime", error);

	restored.Shutdown();
	empty.Shutdown();
	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
