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

	ScriptEngine catalog_engine;
	std::string error;
	Check(catalog_engine.Initialize(&error), "initialize catalog engine", error);
	ScriptHost catalog_host(catalog_engine, TEST_SCRIPTS_DIR);
	Check(catalog_host.InstallRequire(&error), "install catalog require", error);
	Check(
		Load(
			catalog_engine,
			"vangers.require('core/events')\n"
			"assert(vangers.events.is_known('trade.bought'))\n"
			"assert(not vangers.events.is_known('nope'))\n"
			"local ok, err = vangers.events.validate('trade.bought', {\n"
			"  type = 'buy', actor_id = 1, item = 'TEST_GUN', count = 1,\n"
			"  applied = true, error = '',\n"
			"})\n"
			"assert(ok, err)\n"
			"ok, err = vangers.events.validate('trade.bought', {\n"
			"  type = 'buy', actor_id = 1, item = 'TEST_GUN', count = 1,\n"
			"  applied = true,\n"
			"})\n"
			"assert(not ok and err:find('error'))\n"
			"ok, err = vangers.events.validate('trade.bought', {\n"
			"  type = 'buy', actor_id = 1, item = 'TEST_GUN', count = 1.5,\n"
			"  applied = true, error = '',\n"
			"})\n"
			"assert(not ok and err:find('count'))\n"
			"ok, err = vangers.events.validate('nope', {})\n"
			"assert(not ok and err:find('unknown event'))",
			"event catalog"
		),
		"event catalog"
	);
	catalog_engine.Shutdown();

	LiveScriptSession session(TEST_SCRIPTS_DIR, TEST_DATA_DIR);
	Check(session.Initialize(&error), "initialize live session", error);

	core::ActorState alpha;
	alpha.id = 1;
	alpha.name = "Alpha";
	alpha.kind = "vanger";
	alpha.world = "TestWorld";
	alpha.town = "TestTown";
	alpha.has_unit = true;
	std::vector<core::ActorState> actors;
	actors.push_back(alpha);
	Check(session.SetActors(actors, &error), "set live actors", error);
	Check(session.Tick(1, &error), "initial tick", error);

	RecordingSink sink;
	session.SetCommandSink(&sink);
	Check(
		Load(
			session.Engine(),
			"vangers.require('core/events')\n"
			"event_log = {}\n"
			"generic_count = 0\n"
			"trade_count = 0\n"
			"rejected_count = 0\n"
			"vangers.events.on('command.result', function(ev)\n"
			"  generic_count = generic_count + 1\n"
			"  event_log[#event_log + 1] = {\n"
			"    kind = ev.kind, type = ev.type, actor_id = ev.actor_id,\n"
			"    item = ev.item, count = ev.count, applied = ev.applied,\n"
			"  }\n"
			"end)\n"
			"vangers.events.on('trade.bought', function(ev)\n"
			"  trade_count = trade_count + 1\n"
			"  trade_item = ev.item\n"
			"  trade_count_value = ev.count\n"
			"end)\n"
			"vangers.events.on('command.rejected', function(ev)\n"
			"  rejected_count = rejected_count + 1\n"
			"  rejected_error = ev.error\n"
			"end)\n",
			"event subscriptions"
		),
		"event subscriptions"
	);

	LiveCommand add;
	add.type = LiveCommandType::AddItem;
	add.actor_id = 1;
	add.item = "TEST_GUN";
	add.count = 1;
	Check(session.SubmitLiveCommand(add, &error), "queue event add", error);
	LiveCommand buy;
	buy.type = LiveCommandType::Buy;
	buy.actor_id = 1;
	buy.item = "TEST_GUN";
	buy.count = 2;
	Check(session.SubmitLiveCommand(buy, &error), "queue event buy", error);
	Check(session.Tick(2, &error), "event tick", error);

	Check(NumberIs(session.Engine(), "generic_count", 2), "generic command events");
	Check(NumberIs(session.Engine(), "trade_count", 1), "trade bought event");
	Check(NumberIs(session.Engine(), "rejected_count", 0), "no rejected event yet");
	Check(
		NumberIs(session.Engine(), "event_log[1].type == 'add_item' and 1 or 0", 1),
		"event order add"
	);
	Check(
		NumberIs(session.Engine(), "event_log[2].type == 'buy' and 1 or 0", 1),
		"event order buy"
	);
	Check(NumberIs(session.Engine(), "event_log[2].count", 2), "event payload count");
	Check(
		NumberIs(session.Engine(), "event_log[2].applied and 1 or 0", 1),
		"event payload applied"
	);
	Check(
		NumberIs(session.Engine(), "trade_item == 'TEST_GUN' and 1 or 0", 1),
		"trade event item"
	);
	Check(NumberIs(session.Engine(), "trade_count_value", 2), "trade event count");

	sink.reject = true;
	LiveCommand sell;
	sell.type = LiveCommandType::Sell;
	sell.actor_id = 1;
	sell.item = "TEST_GUN";
	sell.count = 1;
	Check(session.SubmitLiveCommand(sell, &error), "queue rejected sell", error);
	Check(session.Tick(3, &error), "rejected event tick", error);
	Check(NumberIs(session.Engine(), "generic_count", 3), "rejected command result");
	Check(NumberIs(session.Engine(), "trade_count", 1), "rejected sell has no trade event");
	Check(NumberIs(session.Engine(), "rejected_count", 1), "command rejected event");
	Check(
		NumberIs(
			session.Engine(),
			"rejected_error:find('rejected by test sink') and 1 or 0",
			1
		),
		"rejected event error"
	);

	session.Shutdown();
	return failures == 0 ? 0 : 1;
}
