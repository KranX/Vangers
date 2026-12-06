#include "script/game_data.h"
#include "script/headless_world.h"
#include "script/script_engine.h"
#include "script/script_host.h"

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

bool Eval(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	double *value,
	std::string *error
) {
	if (!engine.EvaluateNumber(expression, value, error)) {
		Check(false, "evaluate " + expression, *error);
		return false;
	}
	return true;
}

bool Run(
	vangers::script::ScriptEngine &engine,
	const std::string &chunk,
	const std::string &name,
	std::string *error
) {
	if (!engine.LoadString(chunk, name, error)) {
		Check(false, name, *error);
		return false;
	}
	return true;
}

} // namespace

int main() {
	using namespace vangers::script;

	GameData data;
	std::string error;
	Check(
		data.LoadDirectory(std::string(TEST_DATA_DIR) + "/game_data", &error),
		"load data",
		error
	);

	ScriptEngine engine;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(data.RegisterLua(engine, &error), "register data", error);

	HeadlessWorld world(data);
	Check(world.RegisterLua(engine, &error), "register simulation", error);

	const EntityHandle a = world.Spawn("a", "vanger", 100, 100, 100, 100, "TestWorld");
	const EntityHandle b = world.Spawn("b", "vanger", 103, 104, 100, 100, "TestWorld");
	const EntityHandle c = world.Spawn("c", "vanger", 100, 100, 100, 100, "Second");
	const EntityHandle d = world.Spawn("d", "vanger", 200, 200, 100, 100, "TestWorld");

	const std::string args_a = std::to_string(a.index) + ", " + std::to_string(a.generation);
	double value = 0;

	Check(
		Eval(
			engine,
			"#" + std::string("vangers.sim.neighbors(") + args_a + ", 10)",
			&value,
			&error
		),
		"neighbors radius",
		error
	);
	Check(value == 1.0, "only same-world in radius", std::to_string(value));

	Check(
		Run(
			engine,
			"local n = vangers.sim.neighbors(" + args_a + ", 10); "
			"assert(n[1].name == 'b', n[1].name); "
			"assert(n[1].distance == 5, n[1].distance); "
			"assert(n[1].index ~= " + std::to_string(a.index) + ", 'source included')",
			"neighbor fields",
			&error
		),
		"neighbor fields",
		error
	);

	Check(
		Eval(
			engine,
			"#" + std::string("vangers.sim.neighbors(") + args_a + ", 0)",
			&value,
			&error
		),
		"zero radius",
		error
	);
	Check(value == 0.0, "zero radius is empty", std::to_string(value));

	Check(
		Eval(
			engine,
			"#" + std::string("vangers.sim.neighbors(") + args_a + ", 200)",
			&value,
			&error
		),
		"wide radius",
		error
	);
	Check(value == 2.0, "wide radius includes b and d", std::to_string(value));
	Check(
		Run(
			engine,
			"local n = vangers.sim.neighbors(" + args_a + ", 200); "
			"assert(n[1].name == 'b' and n[2].name == 'd', n[1].name .. ',' .. n[2].name)",
			"neighbor order",
			&error
		),
		"neighbors sorted by distance",
		error
	);

	Check(
		Run(
			engine,
			"local n = vangers.sim.neighbors(999999, 0, 10); "
			"assert(n == nil, 'invalid handle must return nil')",
			"invalid neighbor source",
			&error
		),
		"invalid source returns nil",
		error
	);

	// Same position, different world: still not a neighbor.
	Check(
		Eval(
			engine,
			"#" + std::string("vangers.sim.neighbors(") + args_a + ", 1)",
			&value,
			&error
		),
		"world filter",
		error
	);
	Check(value == 0.0, "different world is filtered", std::to_string(value));

	Check(c.index != a.index && d.index != a.index, "fixture handles are distinct");
	Check(b.index != a.index, "fixture b is distinct");

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
