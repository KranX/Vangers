#include "script/game_data.h"
#include "script/gameplay_hooks.h"
#include "script/headless_world.h"
#include "script/live_session.h"
#include "script/script_engine.h"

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

bool NumberIs(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	double expected,
	const std::string &name
) {
	double value = 0;
	std::string error;
	if (!engine.EvaluateNumber(expression, &value, &error)) {
		Check(false, name, error);
		return false;
	}
	Check(value == expected, name, std::to_string(value) + " != " + std::to_string(expected));
	return value == expected;
}

const char *kParityScript = R"lua(
(function()
local function actor_key(a)
	return table.concat({
		tostring(a.id),
		a.name,
		a.kind,
		a.world,
		a.town,
		tostring(a.x),
		tostring(a.y),
		tostring(a.angle),
		tostring(a.armor),
		tostring(a.credits),
		tostring(a.mech_type),
		tostring(a.has_unit and 1 or 0),
		a.mech,
	}, "|")
end

local rows = {}
for _, actor in ipairs(vangers.world.list()) do
	rows[#rows + 1] = actor_key(actor)
end
table.sort(rows)
local digest = table.concat(rows, ";")
local total = 0
for i = 1, #digest do
	total = (total * 33 + digest:byte(i)) % 1000000007
end

local actor = vangers.world.get(0)
local missing = vangers.world.get(99)
local near = vangers.world.find({ near = { x = 10, y = 20, radius = 5 } })
local neighbors = vangers.world.neighbors(0, 10)
local hash = vangers.world.state_hash()
local reload = vangers.world.reload()

return total
	+ #rows * 1000000
	+ #near * 10000
	+ #neighbors * 100
	+ (actor and actor.name == "Alpha" and 1 or 0) * 10
	+ (missing == nil and 1 or 0)
	+ (#hash == 16 and 1 or 0) * 10000000
	+ (type(reload) == "boolean" and 1 or 0) * 100000000
end)()
)lua";

} // namespace

int main() {
	using namespace vangers::script;

	GameData data;
	std::string error;
	Check(data.LoadDirectory(std::string(TEST_DATA_DIR), &error), "load data", error);

	HeadlessWorld headless(data);
	ScriptEngine headless_engine;
	Check(headless_engine.Initialize(&error), "initialize headless engine", error);
	Check(data.RegisterLua(headless_engine, &error), "register headless data", error);
	Check(headless.RegisterLua(headless_engine, &error), "register headless world", error);

	headless.Spawn("Alpha", "vanger", 10, 20, 100, 500, "TestWorld");
	headless.Spawn("Player", "player", 13, 24, 80, 600, "TestWorld");
	headless.Spawn("Beta", "npc", 100, 200, 50, 10, "Second");
	LuaGameplayHooks headless_hooks(headless_engine);
	Check(headless.Tick(headless_hooks, 7, &error), "tick headless", error);
	headless.SetNowMs(1234);

	LiveScriptSession live(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	Check(live.Initialize(&error), "initialize live session", error);

	std::vector<vangers::core::ActorState> actors;
	vangers::core::ActorState alpha;
	alpha.id = 0;
	alpha.name = "Alpha";
	alpha.kind = "vanger";
	alpha.world = "TestWorld";
	alpha.x = 10;
	alpha.y = 20;
	alpha.armor = 100;
	alpha.credits = 500;
	actors.push_back(alpha);

	vangers::core::ActorState player;
	player.id = 1;
	player.name = "Player";
	player.kind = "player";
	player.world = "TestWorld";
	player.x = 13;
	player.y = 24;
	player.armor = 80;
	player.credits = 600;
	actors.push_back(player);

	vangers::core::ActorState beta;
	beta.id = 2;
	beta.name = "Beta";
	beta.kind = "npc";
	beta.world = "Second";
	beta.x = 100;
	beta.y = 200;
	beta.armor = 50;
	beta.credits = 10;
	actors.push_back(beta);

	Check(live.SetActors(std::move(actors), &error), "set live actors", error);
	live.SetNowMs(1234);
	Check(live.Tick(7, &error), "tick live", error);

	ScriptEngine &live_engine = live.Engine();
	const char *checks[] = {
		"#vangers.world.list()",
		"#vangers.world.list_actors()",
		"#vangers.world.list_players()",
		"#vangers.world.find({ actor_kind = 'vanger' })",
		"#vangers.world.find({ world_id = 'TestWorld' })",
		"#vangers.world.find({ near = { x = 10, y = 20, radius = 5 } })",
		"#vangers.world.neighbors(0, 10)",
		"vangers.world.tick()",
		"vangers.world.time_ms()",
		"type(vangers.world.state_hash()) == 'string' and #vangers.world.state_hash() == 16 and 1 or 0",
		"type(vangers.world.reload()) == 'boolean' and 1 or 0",
		"vangers.world.get(0).name == 'Alpha' and 1 or 0",
		"vangers.world.get(99) == nil and 1 or 0",
		"vangers.world.local_player().name == 'Player' and 1 or 0",
	};
	const double expected[] = {3, 3, 1, 1, 2, 2, 1, 7, 1234, 1, 1, 1, 1, 1};

	double headless_digest = 0;
	double live_digest = 0;
	Check(
		headless_engine.EvaluateNumber(kParityScript, &headless_digest, &error),
		"headless parity digest",
		error
	);
	error.clear();
	Check(
		live_engine.EvaluateNumber(kParityScript, &live_digest, &error), "live parity digest", error
	);
	Check(
		headless_digest == live_digest,
		"live and headless world parity",
		std::to_string(headless_digest) + " != " + std::to_string(live_digest)
	);

	for (std::size_t i = 0; i < sizeof(checks) / sizeof(checks[0]); ++i) {
		NumberIs(headless_engine, checks[i], expected[i], std::string("headless ") + checks[i]);
		NumberIs(live_engine, checks[i], expected[i], std::string("live ") + checks[i]);
	}

	// The handle fields stay headless-only; the shared fields keep the same
	// id-based shape in both bindings.
	NumberIs(
		headless_engine,
		"vangers.world.get(0).index == 0 and vangers.world.get(0).generation > 0 and 1 or 0",
		1,
		"headless keeps handle fields"
	);
	NumberIs(
		live_engine,
		"vangers.world.get(0).index == nil and vangers.world.get(0).generation == nil and 1 or 0",
		1,
		"live has no handle fields"
	);

	live.Shutdown();
	headless_engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
