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

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("rules/effects.lua", &error), "load effects", error);

	Check(
		Run(
			engine,
			"local requests = vangers.rules.effects.collect_destroy_requests("
			"{ deform = true, water_particles = true, crater = true }, "
			"{ x = 3, y = 4 }) "
			"assert(#requests == 3, 'request count') "
			"for i = 1, #requests do "
			"  local request = requests[i] "
			"  local id, err = vangers.fx.request(request.kind, request.name, request) "
			"  assert(id == i, err) "
			"end "
			"local pending = vangers.fx.pending() "
			"assert(#pending == 3, 'pending count') "
			"assert(pending[1].kind == 'deform' and pending[1].x == 3, 'deform request') "
			"assert(pending[2].name == 'water_particles', 'water request') "
			"assert(pending[3].kind == 'crater', 'crater request') "
			"pending[1].name = 'mutated' "
			"assert(vangers.fx.pending()[1].name == 'destroy_deform', 'copy isolation')",
			"fx requests from plans",
			&error
		),
		"effect requests from plans",
		error
	);
	Check(engine.EffectRequests().size() == 3, "C++ effect request count");
	if (engine.EffectRequests().size() == 3) {
		Check(engine.EffectRequests()[0].kind == "deform", "C++ deform kind");
		Check(engine.EffectRequests()[0].x == 3, "C++ deform x");
		Check(engine.EffectRequests()[1].name == "water_particles", "C++ water name");
	}

	Check(
		Run(
			engine,
			"local id, err = vangers.fx.request('bad', 'explosion') "
			"assert(id == nil and type(err) == 'string', 'bad kind') "
			"id, err = vangers.fx.request('effect', '') "
			"assert(id == nil and type(err) == 'string', 'empty name') "
			"id, err = vangers.fx.request('effect', string.rep('x', 65)) "
			"assert(id == nil and type(err) == 'string', 'long name') "
			"id, err = vangers.fx.request('effect', 'explosion', { placement = 'side' }) "
			"assert(id == nil and type(err) == 'string', 'placement') "
			"id, err = vangers.fx.request('effect', 'explosion', { x = 1000001 }) "
			"assert(id == nil and type(err) == 'string', 'coordinate') "
			"id, err = vangers.fx.request('effect', 'explosion', { power = -1 }) "
			"assert(id == nil and type(err) == 'string', 'power')",
			"fx validation",
			&error
		),
		"effect request validation",
		error
	);
	Check(engine.EffectRequests().size() == 3, "validation leaves queue unchanged");

	Check(
		Run(
			engine,
			"vangers.fx.clear() "
			"assert(#vangers.fx.pending() == 0, 'clear') "
			"for i = 1, 64 do "
			"  assert(vangers.fx.request('effect', 'explosion', { power = i })) "
			"end "
			"local id, err = vangers.fx.request('effect', 'explosion') "
			"assert(id == nil and type(err) == 'string', 'queue cap') "
			"vangers.fx.clear()",
			"fx queue cap",
			&error
		),
		"effect queue cap",
		error
	);

	Check(
		Run(
			engine,
			"local id = vangers.audio.request('explosion_cruster', 128) "
			"assert(id == 1) "
			"id = vangers.audio.request('collision') "
			"assert(id == 2) "
			"local pending = vangers.audio.pending() "
			"assert(#pending == 2, 'audio pending') "
			"assert(pending[1].name == 'explosion_cruster' and pending[1].distance == 128) "
			"assert(pending[2].distance == 0, 'default distance') "
			"local bad, err = vangers.audio.request('collision', -1) "
			"assert(bad == nil and type(err) == 'string', 'negative distance') "
			"bad, err = vangers.audio.request('') "
			"assert(bad == nil and type(err) == 'string', 'empty name') "
			"vangers.audio.clear() "
			"assert(#vangers.audio.pending() == 0)",
			"audio requests",
			&error
		),
		"audio request queue",
		error
	);
	Check(engine.AudioRequests().empty(), "C++ audio queue cleared");

	Check(
		Run(
			engine,
			"for i = 1, 32 do "
			"  assert(vangers.audio.request('collision', i)) "
			"end "
			"local id, err = vangers.audio.request('collision') "
			"assert(id == nil and type(err) == 'string', 'audio cap') "
			"vangers.audio.clear()",
			"audio queue cap",
			&error
		),
		"audio queue cap",
		error
	);
	Check(engine.AudioRequests().empty(), "audio queue empty after cap test");

	engine.ClearEffectRequests();
	engine.ClearAudioRequests();
	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
