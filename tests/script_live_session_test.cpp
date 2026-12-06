#include "core/universe.h"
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
	namespace core = vangers::core;

	LiveScriptSession session(TEST_SCRIPTS_DIR);
	std::string error;
	Check(session.Initialize(&error), "initialize live session", error);

	core::ActorState alpha;
	alpha.id = 1;
	alpha.name = "Alpha";
	alpha.kind = "vanger";
	alpha.world = "TestWorld";
	alpha.town = "TestTown";
	alpha.x = 10;
	alpha.y = 20;
	alpha.armor = 100;
	alpha.credits = 500;
	Check(alpha.inventory.Add("TEST_GUN", 2, &error), "alpha inventory", error);

	core::ActorState beta;
	beta.id = 2;
	beta.name = "Beta";
	beta.kind = "vanger";
	beta.world = "Second";
	beta.x = 1;
	beta.y = 2;

	std::vector<core::ActorState> actors;
	actors.push_back(alpha);
	actors.push_back(beta);
	Check(session.SetActors(actors, &error), "set live actors", error);
	Check(session.Tick(10, &error), "tick 10", error);
	Check(session.Actors().size() == 2, "two live actors");

	ScriptEngine &engine = session.Engine();
	Check(NumberIs(engine, "vangers.save.get('live_actors')", 2), "live actor count");
	Check(NumberIs(engine, "vangers.save.get('live_tick')", 10), "live tick");
	Check(NumberIs(engine, "vangers.save.get('game_tick')", 10), "game tick");
	Check(NumberIs(engine, "vangers.save.get('seen_Alpha')", 1), "alpha tick count");
	Check(NumberIs(engine, "vangers.save.get('seen_Beta')", 1), "beta tick count");
	Check(NumberIs(engine, "vangers.game.get(1).inventory.TEST_GUN", 2), "live inventory snapshot");
	Check(NumberIs(engine, "vangers.game.get(1).world == 'TestWorld' and 1 or 0", 1), "world");
	Check(NumberIs(engine, "vangers.game.get(1).town == 'TestTown' and 1 or 0", 1), "town");

	actors.clear();
	actors.push_back(alpha);
	Check(session.SetActors(actors, &error), "remove beta", error);
	Check(session.Tick(11, &error), "tick 11", error);
	Check(NumberIs(engine, "vangers.save.get('live_actors')", 1), "actor count after remove");
	Check(NumberIs(engine, "vangers.save.get('seen_Alpha')", 2), "alpha tick count after remove");
	Check(NumberIs(engine, "vangers.save.get('seen_Beta')", 1), "beta stopped ticking");
	Check(
		engine.LoadString("assert(vangers.game.get(2) == nil)", "removed actor", &error),
		"removed actor is nil",
		error
	);

	error.clear();
	actors.push_back(alpha);
	Check(!session.SetActors(actors, &error), "duplicate actor ids fail");
	Check(!error.empty(), "duplicate actor error", error);

	LiveScriptSession uninitialized;
	error.clear();
	Check(!uninitialized.Tick(1, &error), "uninitialized session tick fails");
	Check(!error.empty(), "uninitialized tick error", error);

	session.Shutdown();
	Check(!session.IsInitialized(), "session shutdown");
	return failures == 0 ? 0 : 1;
}
