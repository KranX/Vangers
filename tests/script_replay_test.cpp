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

void RunTicks(
	vangers::script::HeadlessWorld &world,
	vangers::script::LuaGameplayHooks &hooks,
	std::uint64_t from,
	std::uint64_t to,
	std::string *error
) {
	for (std::uint64_t tick = from; tick <= to; ++tick) {
		Check(world.Tick(hooks, tick, error), "tick " + std::to_string(tick), *error);
	}
}

} // namespace

int main() {
	using namespace vangers::script;

	GameData data;
	std::string error;
	const std::string data_directory = std::string(TEST_DATA_DIR) + "/game_data";
	Check(data.LoadDirectory(data_directory, &error), "load data", error);

	auto make_session = [&](ScriptEngine &engine,
							HeadlessWorld &world,
							ScriptHost *&host,
							LuaGameplayHooks *&hooks) {
		Check(engine.Initialize(&error), "initialize engine", error);
		Check(data.RegisterLua(engine, &error), "register data", error);
		Check(world.RegisterLua(engine, &error), "register simulation", error);
		host = new ScriptHost(engine, TEST_SCRIPTS_DIR);
		Check(host->Load("headless/replay.lua", &error), "load replay script", error);
		hooks = new LuaGameplayHooks(engine);
	};

	ScriptEngine engine_a;
	HeadlessWorld world_a(data);
	ScriptHost *host_a = nullptr;
	LuaGameplayHooks *hooks_a = nullptr;
	make_session(engine_a, world_a, host_a, hooks_a);
	const EntityHandle courier_a = world_a.Spawn("Courier", "courier", 0, 0, 10, 0);
	Check(world_a.Alive(courier_a), "courier a spawned");
	RunTicks(world_a, *hooks_a, 1, 5, &error);

	std::string save_a;
	std::string script_a;
	Check(world_a.Save(&save_a, &error), "save world a", error);
	Check(engine_a.SaveState(&script_a, &error), "save script a", error);

	// A second fresh session with the same script and handles must match the
	// first one byte for byte.
	ScriptEngine engine_b;
	HeadlessWorld world_b(data);
	ScriptHost *host_b = nullptr;
	LuaGameplayHooks *hooks_b = nullptr;
	make_session(engine_b, world_b, host_b, hooks_b);
	const EntityHandle courier_b = world_b.Spawn("Courier", "courier", 0, 0, 10, 0);
	Check(world_b.Alive(courier_b), "courier b spawned");
	RunTicks(world_b, *hooks_b, 1, 5, &error);
	std::string save_b;
	std::string script_b;
	Check(world_b.Save(&save_b, &error), "save world b", error);
	Check(engine_b.SaveState(&script_b, &error), "save script b", error);
	Check(save_a == save_b, "rng replay world is deterministic");
	Check(script_a == script_b, "rng replay script is deterministic");

	// Restore the RNG state and world, then continue. The restored session must
	// produce the same draw order and order commands as the continuous run.
	ScriptEngine engine_c;
	Check(engine_c.Initialize(&error), "initialize restored engine", error);
	Check(engine_c.LoadState(script_a, &error), "load restored script", error);
	Check(data.RegisterLua(engine_c, &error), "register restored data", error);
	HeadlessWorld world_c(data);
	Check(world_c.Load(save_a, &error), "load restored world", error);
	Check(world_c.RegisterLua(engine_c, &error), "register restored simulation", error);
	ScriptHost host_c(engine_c, TEST_SCRIPTS_DIR);
	Check(host_c.Load("headless/replay.lua", &error), "load restored replay", error);
	LuaGameplayHooks hooks_c(engine_c);

	RunTicks(world_b, *hooks_b, 6, 10, &error);
	RunTicks(world_c, hooks_c, 6, 10, &error);

	std::string save_b_end;
	std::string save_c_end;
	std::string script_b_end;
	std::string script_c_end;
	Check(world_b.Save(&save_b_end, &error), "save world b end", error);
	Check(world_c.Save(&save_c_end, &error), "save world c end", error);
	Check(engine_b.SaveState(&script_b_end, &error), "save script b end", error);
	Check(engine_c.SaveState(&script_c_end, &error), "save script c end", error);
	Check(save_b_end == save_c_end, "restored world continues deterministically");
	Check(script_b_end == script_c_end, "restored RNG state continues deterministically");

	const HeadlessEntity *courier_c = world_c.Get(courier_a);
	Check(courier_c != nullptr, "restored courier exists");
	double rng_last = 0;
	Check(
		engine_c.EvaluateNumber("vangers.save.get('rng.last')", &rng_last, &error),
		"restored rng last",
		error
	);
	Check(rng_last > 0, "restored rng produced a value");
	double rng_ticks = 0;
	Check(
		engine_c.EvaluateNumber("vangers.save.get('rng.ticks')", &rng_ticks, &error),
		"restored rng ticks",
		error
	);
	Check(rng_ticks == 10, "restored rng tick count", std::to_string(rng_ticks));

	delete hooks_a;
	delete host_a;
	delete hooks_b;
	delete host_b;
	engine_c.Shutdown();
	engine_a.Shutdown();
	engine_b.Shutdown();
	return failures == 0 ? 0 : 1;
}
