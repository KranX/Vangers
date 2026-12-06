#include "script/game_data.h"
#include "script/headless_world.h"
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

} // namespace

int main() {
	using namespace vangers::script;

	GameData data;
	std::string error;
	const std::string data_directory = std::string(TEST_DATA_DIR) + "/game_data";
	Check(data.LoadDirectory(data_directory, &error), "load data", error);

	ScriptEngine engine;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(data.RegisterLua(engine, &error), "register data", error);
	HeadlessWorld world(data);
	Check(world.RegisterLua(engine, &error), "register simulation", error);
	Check(
		engine.LoadString(
			"phase_log = ''\n"
			"entity_x_at_event = -1\n"
			"vangers.events.on('pre_tick', function(ev)\n"
			"  phase_log = phase_log .. 'pre:' .. ev.tick .. ';'\n"
			"  if ev.tick == 1 then\n"
			"    local target = vangers.sim.entities()[1]\n"
			"    assert(target)\n"
			"    assert(vangers.sim.move(target.index, target.generation, 42, 43))\n"
			"  end\n"
			"end)\n"
			"vangers.events.on('entity.tick', function(ev)\n"
			"  phase_log = phase_log .. 'entity:' .. ev.entity.index .. ';'\n"
			"  local entity = vangers.sim.get(ev.entity.index, ev.entity.generation)\n"
			"  if entity then entity_x_at_event = entity.x end\n"
			"end)\n"
			"vangers.events.on('world.tick', function(ev)\n"
			"  phase_log = phase_log .. 'world:' .. ev.tick .. ';'\n"
			"end)\n"
			"vangers.events.on('post_tick', function(ev)\n"
			"  phase_log = phase_log .. 'post:' .. ev.tick .. ';'\n"
			"end)\n",
			"phase events",
			&error
		),
		"load phase events",
		error
	);

	const EntityHandle entity = world.Spawn("Courier", "courier", 0, 0, 0, 0);
	Check(world.Alive(entity), "spawn courier");
	LuaGameplayHooks hooks(engine);
	Check(world.Tick(hooks, 1, &error), "tick 1", error);

	Check(
		NumberIs(
			engine,
			"phase_log == 'pre:1;entity:0;world:1;post:1;' and 1 or 0",
			1
		),
		"phase order"
	);
	Check(NumberIs(engine, "entity_x_at_event", 0), "entity event sees pre-command state");

	const HeadlessEntity *courier = world.Get(entity);
	Check(courier != nullptr, "courier exists");
	Check(courier != nullptr && courier->x == 42 && courier->y == 43, "post_tick commands applied");

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
