#include "core/universe.h"
#include "script/live_session.h"
#include "script/script_engine.h"
#include "script/script_host.h"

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

class RecordingSink: public vangers::script::LiveCommandSink {
  public:
	bool Apply(const vangers::script::LiveCommand &command, std::string *error) override {
		commands.push_back(command);
		if (reject) {
			if (error != nullptr) {
				*error = "rejected by test sink";
			}
			return false;
		}
		return true;
	}

	std::vector<vangers::script::LiveCommand> commands;
	bool reject = false;
};

} // namespace

int main() {
	using namespace vangers::script;
	namespace core = vangers::core;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);

	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.InstallRequire(&error), "install require", error);

	Check(
		Load(
			engine,
			"vangers.api.require('core/commands')\n"
			"assert(type(vangers.commands) == 'table')\n"
			"assert(vangers.commands.DEFAULT_LIMIT == 64)\n"
			"local names = vangers.commands.names()\n"
			"assert(#names == 17, #names)\n"
			"assert(vangers.commands.is_known('add_item'))\n"
			"assert(vangers.commands.is_known('restock_item'))\n"
			"assert(vangers.commands.is_known('assort_item'))\n"
			"assert(vangers.commands.is_known('restock_mech'))\n"
			"assert(not vangers.commands.is_known('nope'))\n"
			"local fields, err = vangers.commands.validate('move', 1, -100, 200)\n"
			"assert(fields and fields.actor_id == 1 and fields.x == -100 and fields.y == 200)\n"
			"fields, err = vangers.commands.validate('add_item', 1, 'X', 0)\n"
			"assert(fields == nil and err:find('count'))",
			"commands module"
		),
		"commands module"
	);

	Check(
		Load(
			engine,
			"test_calls = {}\n"
			"local backend = {\n"
			"  add_item = function(actor_id, item, count)\n"
			"    test_calls[#test_calls + 1] = 'add_item:' .. actor_id .. ':' .. item .. ':' .. "
			"count\n"
			"    if item == 'REJECT' then return false, 'denied' end\n"
			"    return true\n"
			"  end,\n"
			"  move = function(actor_id, x, y)\n"
			"    test_calls[#test_calls + 1] = 'move:' .. actor_id .. ':' .. x .. ':' .. y\n"
			"    return true\n"
			"  end,\n"
			"  set_stage = function(actor_id, stage)\n"
			"    test_calls[#test_calls + 1] = 'set_stage:' .. actor_id .. ':' .. stage\n"
			"    return true\n"
			"  end,\n"
			"}\n"
			"local queue = vangers.commands.new(backend)\n"
			"assert(queue:size() == 0 and #queue == 0)\n"
			"assert(queue:add_item(1, 'RUBBOX', 2))\n"
			"assert(queue:move(2, -100, 200))\n"
			"assert(queue:set_stage(3, 15))\n"
			"assert(queue:size() == 3 and #queue == 3)\n"
			"local results = queue:flush()\n"
			"assert(#results == 3)\n"
			"assert(results[1].type == 'add_item' and results[1].applied)\n"
			"assert(results[1].item == 'RUBBOX' and results[1].count == 2)\n"
			"assert(results[2].type == 'move' and results[2].applied)\n"
			"assert(results[2].x == -100 and results[2].y == 200)\n"
			"assert(results[3].type == 'set_stage' and results[3].applied)\n"
			"assert(results[3].count == 15)\n"
			"assert(results[1].error == '')\n"
			"assert(#test_calls == 3)\n"
			"assert(test_calls[1] == 'add_item:1:RUBBOX:2')\n"
			"assert(test_calls[2] == 'move:2:-100:200')\n"
			"assert(test_calls[3] == 'set_stage:3:15')\n"
			"assert(queue:size() == 0 and #queue == 0)\n"
			"assert(#queue:results() == 3)",
			"commands queue order"
		),
		"commands queue order"
	);

	Check(
		Load(
			engine,
			"local queue = vangers.commands.new({})\n"
			"local ok, err = queue:add_item(0, 'X', 1)\n"
			"assert(not ok and err:find('actor_id'))\n"
			"ok, err = queue:add_item(1, '', 1)\n"
			"assert(not ok and err:find('item'))\n"
			"ok, err = queue:restock_item(1, '', 1)\n"
			"assert(not ok and err:find('item'))\n"
			"ok, err = queue:add_item(1, string.rep('x', 65), 1)\n"
			"assert(not ok and err:find('64'))\n"
			"ok, err = queue:add_item(1, 'A\\0B', 1)\n"
			"assert(not ok and err:find('NUL'))\n"
			"ok, err = queue:add_item(1, 'X', 0)\n"
			"assert(not ok and err:find('count'))\n"
			"ok, err = queue:add_item(1, 'X', 101)\n"
			"assert(not ok and err:find('count'))\n"
			"ok, err = queue:add_item(1, 'X', 1.0)\n"
			"assert(not ok and err:find('count'))\n"
			"ok, err = queue:set_stage(1, 16)\n"
			"assert(not ok and err:find('stage'))\n"
			"ok, err = queue:set_energy(1, -1)\n"
			"assert(not ok and err:find('resource'))\n"
			"ok, err = queue:set_oxygen(1, 1000001)\n"
			"assert(not ok and err:find('resource'))\n"
			"ok, err = queue:move(1, 1000001, 0)\n"
			"assert(not ok and err:find('x'))\n"
			"ok, err = queue:move(1, 0, -1000001)\n"
			"assert(not ok and err:find('y'))\n"
			"ok, err = queue:enter_town(1, '')\n"
			"assert(not ok and err:find('destination'))\n"
			"ok, err = queue:buy_mech(1, '')\n"
			"assert(not ok and err:find('mech'))\n"
			"ok, err = vangers.commands.push(queue, 'bogus', 1)\n"
			"assert(not ok and err:find('unknown command type'))\n"
			"ok, err = queue:add_item(1, 'X')\n"
			"assert(not ok and err:find('expects 3'))\n"
			"ok, err = queue:add_item(1, 'X', 1, 2)\n"
			"assert(not ok and err:find('expects 3'))\n"
			"assert(queue:size() == 0)",
			"commands validation"
		),
		"commands validation"
	);

	Check(
		Load(
			engine,
			"local queue = vangers.commands.new({}, { limit = 2 })\n"
			"assert(queue:add_item(1, 'A', 1))\n"
			"assert(queue:add_item(1, 'B', 1))\n"
			"local ok, err = queue:add_item(1, 'C', 1)\n"
			"assert(not ok and err:find('full'))\n"
			"assert(queue:size() == 2)\n"
			"assert(queue:clear())\n"
			"assert(queue:size() == 0)",
			"commands queue limit"
		),
		"commands queue limit"
	);

	Check(
		Load(
			engine,
			"local queue = vangers.commands.new({\n"
			"  add_item = function() return false, 'denied' end,\n"
			"})\n"
			"assert(queue:add_item(1, 'X', 1))\n"
			"local result = queue:flush()[1]\n"
			"assert(not result.applied and result.error == 'denied')\n"
			"queue:set_backend({})\n"
			"assert(queue:add_item(1, 'X', 1))\n"
			"result = queue:flush()[1]\n"
			"assert(not result.applied and result.error:find('does not implement'))\n"
			"queue:set_backend({ add_item = function() error('boom') end })\n"
			"assert(queue:add_item(1, 'X', 1))\n"
			"result = queue:flush()[1]\n"
			"assert(not result.applied and result.error:find('boom'))\n"
			"local no_backend = vangers.commands.new()\n"
			"assert(no_backend:add_item(1, 'X', 1))\n"
			"local results, err = no_backend:flush()\n"
			"assert(results == nil and err:find('not set'))\n"
			"assert(no_backend:size() == 1)\n"
			"no_backend:set_backend({ add_item = function() return true end })\n"
			"results = no_backend:flush()\n"
			"assert(#results == 1 and results[1].applied)\n"
			"assert(no_backend:size() == 0)",
			"commands backend results"
		),
		"commands backend results"
	);

	// Live integration: the same module targets vangers.world.command and the
	// host still performs its full actor/state validation at queue time.
	LiveScriptSession session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	Check(session.Initialize(&error), "initialize live session", error);

	core::ActorState alpha;
	alpha.id = 1;
	alpha.name = "Alpha";
	alpha.kind = "vanger";
	alpha.world = "TestWorld";
	alpha.town = "TestTown";
	alpha.has_unit = true;
	alpha.mech_type = 3;
	alpha.credits = 500;
	Check(alpha.inventory.Add("TEST_GUN", 2, &error), "alpha inventory", error);
	alpha.items.push_back(core::ItemInstance{"TEST_GUN", 7, 9});

	std::vector<core::ActorState> actors;
	actors.push_back(alpha);
	Check(session.SetActors(actors, &error), "set live actors", error);
	Check(session.Tick(1, &error), "tick 1", error);

	RecordingSink sink;
	session.SetCommandSink(&sink);
	Check(
		Load(
			session.Engine(),
			"vangers.api.require('core/commands')\n"
			"local queue = vangers.commands.new(vangers.world.command)\n"
			"assert(queue:add_item(1, 'TEST_GUN', 2))\n"
			"assert(queue:move(1, 10, 20))\n"
			"assert(queue:size() == 2)\n"
			"local results = queue:flush()\n"
			"assert(#results == 2)\n"
			"assert(results[1].applied and results[2].applied)\n"
			"assert(results[1].type == 'add_item' and results[1].actor_id == 1)\n"
			"assert(results[1].item == 'TEST_GUN' and results[1].count == 2)\n"
			"assert(results[2].type == 'move' and results[2].x == 10 and results[2].y == 20)\n"
			"assert(queue:add_item(99, 'TEST_GUN', 1))\n"
			"results = queue:flush()\n"
			"assert(#results == 1 and not results[1].applied)\n"
			"assert(results[1].error:find('unknown live actor id'))\n"
			"assert(queue:size() == 0)",
			"commands live backend"
		),
		"commands live backend"
	);

	Check(session.Tick(2, &error), "tick 2", error);
	Check(sink.commands.size() == 2, "live sink saw accepted commands");
	Check(session.CommandResults().size() == 2, "live command results");
	if (session.CommandResults().size() == 2) {
		Check(session.CommandResults()[0].applied, "live add applied");
		Check(
			session.CommandResults()[0].command.type == LiveCommandType::AddItem, "live add type"
		);
		Check(session.CommandResults()[1].applied, "live move applied");
		Check(session.CommandResults()[1].command.type == LiveCommandType::Move, "live move type");
	}
	Check(
		NumberIs(
			session.Engine(), "vangers.world.command.results()[1].type == 'add_item' and 1 or 0", 1
		),
		"live command results exposed"
	);
	Check(
		NumberIs(session.Engine(), "vangers.commands.DEFAULT_LIMIT", 64), "commands api persisted"
	);

	session.Shutdown();
	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
