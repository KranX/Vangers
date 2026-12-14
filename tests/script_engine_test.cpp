#include "script/script_engine.h"

#include "core/rng.h"
#include "core/trade_rules.h"

#include <cmath>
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

bool NearlyEqual(double left, double right) {
	return std::fabs(left - right) < 1e-9;
}

} // namespace

int main() {
	using namespace vangers::script;

	ScriptLimits limits;
	limits.memory_bytes = 16u * 1024u * 1024u;
	limits.instruction_budget = 500'000;
	limits.instruction_check_interval = 1'000;

	ScriptEngine engine(limits);
	std::string error;

	Check(engine.Initialize(&error), "initialize", error);
	Check(engine.IsInitialized(), "is initialized");

	Check(
		engine.LoadString(
			"assert(vangers ~= nil); "
			"assert(vangers.api.version == 2); "
			"assert(vangers.api.engine_version == '0.2.0'); "
			"assert(type(vangers.api.features) == 'table'); "
			"assert(vangers.api_version == nil and vangers.version == nil); "
			"assert(type(vangers.log) == 'function')",
			"host api",
			&error
		),
		"host api is installed",
		error
	);

	Check(
		engine.LoadString(
			"local ok, err = pcall(function() vangers.write_probe = 1 end); "
			"assert(not ok, 'vangers must be read-only'); "
			"assert(tostring(err):find('ctx_read_only') ~= nil, tostring(err)); "
			"assert(vangers.write_probe == nil)",
			"vangers read-only",
			&error
		),
		"vangers global rejects writes with ctx_read_only",
		error
	);

	Check(
		engine.LoadString(
			"assert(os == nil); "
			"assert(io == nil); "
			"assert(package == nil); "
			"assert(debug == nil); "
			"assert(dofile == nil); "
			"assert(loadfile == nil); "
			"assert(load == nil); "
			"assert(collectgarbage == nil); "
			"assert(math.random == nil); "
			"assert(math.randomseed == nil)",
			"sandbox",
			&error
		),
		"sandbox hides unsafe globals",
		error
	);

	Check(
		engine.LoadString("function script_smoke_add(a, b) return a + b end", "function", &error),
		"define function",
		error
	);

	double value = 0;
	Check(engine.EvaluateNumber("script_smoke_add(19, 23)", &value, &error), "evaluate add", error);
	Check(NearlyEqual(value, 42.0), "add result", std::to_string(value));

	Check(engine.EvaluateNumber("2 + 3 * 4", &value, &error), "evaluate expression", error);
	Check(NearlyEqual(value, 14.0), "expression result", std::to_string(value));

	Check(
		engine.LoadString(
			"function script_smoke_call() script_smoke_called = true end", "call", &error
		),
		"define void function",
		error
	);
	Check(engine.Call("script_smoke_call", &error), "call void function", error);
	Check(
		engine.EvaluateNumber("script_smoke_called and 1 or 0", &value, &error),
		"call side effect",
		error
	);
	Check(NearlyEqual(value, 1.0), "call side effect value", std::to_string(value));

	error.clear();
	Check(!engine.Call("script_smoke_missing", &error), "missing function fails");
	Check(!error.empty(), "missing function reports an error");

	error.clear();
	Check(!engine.LoadString("function broken( end", "syntax error", &error), "syntax error fails");
	Check(!error.empty(), "syntax error reports a message", error);

	error.clear();
	Check(
		!engine.LoadString("error('script boom')", "runtime error", &error), "runtime error fails"
	);
	Check(error.find("script boom") != std::string::npos, "runtime error is reported", error);

	error.clear();
	Check(
		!engine.LoadString("while true do end", "instruction budget", &error),
		"instruction budget stops an infinite loop"
	);
	Check(
		error.find("instruction budget") != std::string::npos,
		"instruction budget error is reported",
		error
	);

	// A failed chunk must not poison the VM.
	Check(
		engine.LoadString("function script_smoke_recovered() return 7 end", "recovery", &error),
		"engine recovers after errors",
		error
	);
	Check(
		engine.EvaluateNumber("script_smoke_recovered()", &value, &error),
		"evaluate recovered",
		error
	);
	Check(NearlyEqual(value, 7.0), "recovered result", std::to_string(value));

	Check(
		engine.LoadString(
			"script_event_hits = 0; "
			"vangers.events.on('script.smoke', function(ev) "
			"  script_event_hits = script_event_hits + ev.tick "
			"end)",
			"event subscription",
			&error
		),
		"subscribe to event",
		error
	);
	Check(engine.Emit("script.smoke", 5, &error), "emit event", error);
	Check(engine.Emit("script.smoke", 7, &error), "emit event again", error);
	Check(engine.EvaluateNumber("script_event_hits", &value, &error), "event payload", error);
	Check(NearlyEqual(value, 12.0), "event payload value", std::to_string(value));

	Check(engine.Emit("script.unregistered", 1, &error), "unregistered event is a no-op", error);

	Check(
		engine.LoadString("vangers.events.clear('script.smoke')", "event clear", &error),
		"clear event subscription",
		error
	);
	Check(engine.Emit("script.smoke", 100, &error), "emit after clear", error);
	Check(
		engine.EvaluateNumber("script_event_hits", &value, &error), "cleared event payload", error
	);
	Check(NearlyEqual(value, 12.0), "cleared event is ignored", std::to_string(value));

	Check(
		engine.LoadString(
			"vangers.events.on('script.error', function(ev) error('event boom') end)",
			"event error",
			&error
		),
		"subscribe failing event",
		error
	);
	error.clear();
	Check(!engine.Emit("script.error", 1, &error), "failing event reports an error");
	Check(error.find("event boom") != std::string::npos, "event error is reported", error);

	Check(
		engine.LoadString(
			"vangers.events.on('script.entity', function(ev) "
			"  script_entity_index = ev.entity.index; "
			"  script_entity_generation = ev.entity.generation "
			"end)",
			"entity event subscription",
			&error
		),
		"subscribe to entity event",
		error
	);
	Check(engine.Emit("script.entity", 1, EntityHandle{7, 3}, &error), "emit entity event", error);
	Check(
		engine.EvaluateNumber("script_entity_index", &value, &error), "entity event index", error
	);
	Check(NearlyEqual(value, 7.0), "entity event index value", std::to_string(value));
	Check(
		engine.EvaluateNumber("script_entity_generation", &value, &error),
		"entity event generation",
		error
	);
	Check(NearlyEqual(value, 3.0), "entity event generation value", std::to_string(value));

	Check(
		engine.LoadString(
			"script_timer_after = 0; "
			"script_timer_every = 0; "
			"vangers.timer.after(2, function() script_timer_after = script_timer_after + 1 end); "
			"script_timer_id = vangers.timer.every(3, function() "
			"  script_timer_every = script_timer_every + 1 "
			"end)",
			"timers",
			&error
		),
		"schedule timers",
		error
	);

	Check(engine.UpdateTimers(0, &error), "update timers 0", error);
	Check(engine.UpdateTimers(1, &error), "update timers 1", error);
	Check(
		engine.EvaluateNumber("script_timer_after", &value, &error), "timer not fired early", error
	);
	Check(NearlyEqual(value, 0.0), "timer waits for its tick", std::to_string(value));

	Check(engine.UpdateTimers(2, &error), "update timers 2", error);
	Check(
		engine.EvaluateNumber("script_timer_after", &value, &error), "one-shot timer fired", error
	);
	Check(NearlyEqual(value, 1.0), "one-shot timer value", std::to_string(value));
	Check(
		engine.EvaluateNumber("script_timer_every", &value, &error),
		"repeating timer not early",
		error
	);
	Check(NearlyEqual(value, 0.0), "repeating timer waits", std::to_string(value));

	Check(engine.UpdateTimers(3, &error), "update timers 3", error);
	Check(
		engine.EvaluateNumber("script_timer_every", &value, &error), "repeating timer fired", error
	);
	Check(NearlyEqual(value, 1.0), "repeating timer value", std::to_string(value));

	Check(engine.UpdateTimers(6, &error), "update timers 6", error);
	Check(
		engine.EvaluateNumber("script_timer_every", &value, &error), "repeating timer again", error
	);
	Check(NearlyEqual(value, 2.0), "repeating timer second value", std::to_string(value));

	Check(
		engine.LoadString("vangers.timer.cancel(script_timer_id)", "timer cancel", &error),
		"cancel repeating timer",
		error
	);
	Check(engine.UpdateTimers(9, &error), "update timers 9", error);
	Check(
		engine.EvaluateNumber("script_timer_every", &value, &error),
		"cancelled timer ignored",
		error
	);
	Check(NearlyEqual(value, 2.0), "cancelled timer value", std::to_string(value));
	Check(
		engine.EvaluateNumber("script_timer_after", &value, &error),
		"one-shot timer stays done",
		error
	);
	Check(NearlyEqual(value, 1.0), "one-shot timer remains one", std::to_string(value));

	Check(
		engine.LoadString(
			"vangers.timer.after(1, function() error('timer boom') end)", "timer error", &error
		),
		"schedule failing timer",
		error
	);
	error.clear();
	Check(!engine.UpdateTimers(10, &error), "failing timer reports an error");
	Check(error.find("timer boom") != std::string::npos, "timer error is reported", error);

	engine.ClearTimers();
	Check(engine.UpdateTimers(100, &error), "cleared timers are ignored", error);

	Check(
		engine.LoadString(
			"vangers.rng.seed('script', 42); "
			"script_rng_a = vangers.rng.int('script', 1000000); "
			"script_rng_b = vangers.rng.int('script', 1000000)",
			"rng",
			&error
		),
		"draw rng values",
		error
	);
	double rng_a = 0;
	double rng_b = 0;
	Check(engine.EvaluateNumber("script_rng_a", &rng_a, &error), "rng a", error);
	Check(engine.EvaluateNumber("script_rng_b", &rng_b, &error), "rng b", error);
	Check(rng_a >= 0 && rng_a < 1000000, "rng a in range", std::to_string(rng_a));
	Check(rng_b >= 0 && rng_b < 1000000, "rng b in range", std::to_string(rng_b));

	Check(
		engine.LoadString(
			"vangers.rng.seed('script', 42); "
			"script_rng_a2 = vangers.rng.int('script', 1000000); "
			"script_rng_b2 = vangers.rng.int('script', 1000000)",
			"rng repeat",
			&error
		),
		"repeat rng sequence",
		error
	);
	double rng_a2 = 0;
	double rng_b2 = 0;
	Check(engine.EvaluateNumber("script_rng_a2", &rng_a2, &error), "rng a2", error);
	Check(engine.EvaluateNumber("script_rng_b2", &rng_b2, &error), "rng b2", error);
	Check(NearlyEqual(rng_a, rng_a2), "rng repeat a", std::to_string(rng_a2));
	Check(NearlyEqual(rng_b, rng_b2), "rng repeat b", std::to_string(rng_b2));

	std::uint32_t rng_state = 42;
	const std::uint32_t expected_a = vangers::core::NextRandom(rng_state) % 1000000u;
	const std::uint32_t expected_b = vangers::core::NextRandom(rng_state) % 1000000u;
	Check(
		NearlyEqual(rng_a, expected_a),
		"core rng mapping a",
		std::to_string(rng_a) + " != " + std::to_string(expected_a)
	);
	Check(
		NearlyEqual(rng_b, expected_b),
		"core rng mapping b",
		std::to_string(rng_b) + " != " + std::to_string(expected_b)
	);

	// Legacy RND call-order mapping: the original shop price word consumes
	// RND(3) then RND(2). Both the flat and stream APIs must reproduce the
	// legacy sequence from the same seed.
	Check(
		engine.LoadString(
			"vangers.rng.legacy_set_state('shop.price', 42); "
			"script_legacy_high = vangers.rng.legacy_int('shop.price', 3); "
			"script_legacy_low = vangers.rng.legacy_int('shop.price', 2); "
			"script_legacy_word = script_legacy_high * 65536 + script_legacy_low; "
			"local stream = vangers.rng.legacy('shop.stream'); "
			"stream:set_state(42); "
			"script_legacy_stream_high = stream:int(3); "
			"script_legacy_stream_low = stream:int(2); "
			"vangers.rng.legacy_set_state('shop.zero', 0); "
			"script_legacy_zero_state = vangers.rng.legacy_get_state('shop.zero'); "
			"script_legacy_zero_draw = vangers.rng.legacy_int('shop.zero', 7)",
			"legacy rng",
			&error
		),
		"legacy rng API",
		error
	);

	double legacy_high = 0;
	double legacy_low = 0;
	double legacy_word = 0;
	double legacy_stream_high = 0;
	double legacy_stream_low = 0;
	double legacy_zero_state = 1;
	double legacy_zero_draw = 1;
	Check(engine.EvaluateNumber("script_legacy_high", &legacy_high, &error), "legacy high", error);
	Check(engine.EvaluateNumber("script_legacy_low", &legacy_low, &error), "legacy low", error);
	Check(engine.EvaluateNumber("script_legacy_word", &legacy_word, &error), "legacy word", error);
	Check(
		engine.EvaluateNumber("script_legacy_stream_high", &legacy_stream_high, &error),
		"legacy stream high",
		error
	);
	Check(
		engine.EvaluateNumber("script_legacy_stream_low", &legacy_stream_low, &error),
		"legacy stream low",
		error
	);
	Check(
		engine.EvaluateNumber("script_legacy_zero_state", &legacy_zero_state, &error),
		"legacy zero state",
		error
	);
	Check(
		engine.EvaluateNumber("script_legacy_zero_draw", &legacy_zero_draw, &error),
		"legacy zero draw",
		error
	);

	std::uint32_t legacy_state = 42;
	const std::uint32_t expected_high = vangers::core::LegacyRandom(legacy_state, 3);
	const std::uint32_t expected_low = vangers::core::LegacyRandom(legacy_state, 2);
	Check(NearlyEqual(legacy_high, expected_high), "legacy rng mapping high");
	Check(NearlyEqual(legacy_low, expected_low), "legacy rng mapping low");
	Check(
		NearlyEqual(legacy_word, vangers::core::MakePriceWord(expected_high, expected_low)),
		"legacy shop price word"
	);
	Check(NearlyEqual(legacy_stream_high, expected_high), "legacy stream mapping high");
	Check(NearlyEqual(legacy_stream_low, expected_low), "legacy stream mapping low");
	Check(NearlyEqual(legacy_zero_state, 0.0), "legacy set_state preserves zero");
	Check(NearlyEqual(legacy_zero_draw, 0.0), "legacy zero state stays zero");

	Check(
		engine.LoadString(
			"script_legacy_final = vangers.rng.legacy_get_state('shop.price')",
			"legacy final state",
			&error
		),
		"read legacy final state",
		error
	);
	Check(
		engine.EvaluateNumber("script_legacy_final", &value, &error),
		"legacy final state value",
		error
	);
	Check(
		NearlyEqual(value, static_cast<double>(legacy_state)),
		"legacy state after call order",
		std::to_string(value)
	);

	// Independent domain streams must not perturb each other even when their
	// draws are interleaved. This is the invariant the call-order mapping relies
	// on when several legacy systems run in the same tick.
	Check(
		engine.LoadString(
			"vangers.rng.legacy_set_state('interleave.price', 42); "
			"vangers.rng.legacy_set_state('interleave.stock', 7); "
			"interleave_price_high = vangers.rng.legacy_int('interleave.price', 3); "
			"interleave_stock = vangers.rng.legacy_int('interleave.stock', 5); "
			"interleave_price_low = vangers.rng.legacy_int('interleave.price', 2); "
			"interleave_stock_two = vangers.rng.legacy_int('interleave.stock', 3)",
			"legacy interleave",
			&error
		),
		"legacy interleaved streams",
		error
	);
	double interleave_price_high = 0;
	double interleave_price_low = 0;
	double interleave_stock = 0;
	double interleave_stock_two = 0;
	Check(
		engine.EvaluateNumber("interleave_price_high", &interleave_price_high, &error),
		"interleave price high",
		error
	);
	Check(
		engine.EvaluateNumber("interleave_price_low", &interleave_price_low, &error),
		"interleave price low",
		error
	);
	Check(
		engine.EvaluateNumber("interleave_stock", &interleave_stock, &error),
		"interleave stock",
		error
	);
	Check(
		engine.EvaluateNumber("interleave_stock_two", &interleave_stock_two, &error),
		"interleave stock two",
		error
	);

	std::uint32_t price_state = 42;
	std::uint32_t stock_state = 7;
	const std::uint32_t expected_price_high = vangers::core::LegacyRandom(price_state, 3);
	const std::uint32_t expected_price_low = vangers::core::LegacyRandom(price_state, 2);
	const std::uint32_t expected_stock = vangers::core::LegacyRandom(stock_state, 5);
	const std::uint32_t expected_stock_two = vangers::core::LegacyRandom(stock_state, 3);
	Check(NearlyEqual(interleave_price_high, expected_price_high), "interleave price high match");
	Check(NearlyEqual(interleave_price_low, expected_price_low), "interleave price low match");
	Check(NearlyEqual(interleave_stock, expected_stock), "interleave stock match");
	Check(NearlyEqual(interleave_stock_two, expected_stock_two), "interleave stock two match");

	error.clear();
	Check(
		!engine.LoadString("vangers.rng.legacy_int('shop.price', -1)", "legacy limit", &error),
		"legacy rng rejects a negative limit"
	);
	Check(error.find("limit") != std::string::npos, "legacy limit error is reported", error);
	error.clear();
	Check(
		!engine.LoadString(
			"vangers.rng.legacy_set_state('shop.price', -1)", "legacy state", &error
		),
		"legacy rng rejects a negative state"
	);
	Check(error.find("state") != std::string::npos, "legacy state error is reported", error);

	std::string rng_stream_state;
	Check(engine.SaveRandomStreams(&rng_stream_state, &error), "save rng streams", error);
	Check(!rng_stream_state.empty(), "rng stream state is not empty");
	double modern_before = 0;
	double legacy_before = 0;
	Check(
		engine.EvaluateNumber("vangers.rng.get_state('script')", &modern_before, &error),
		"modern state before rng save",
		error
	);
	Check(
		engine.EvaluateNumber("vangers.rng.legacy_get_state('shop.price')", &legacy_before, &error),
		"legacy state before rng save",
		error
	);

	ScriptEngine rng_restored;
	Check(rng_restored.Initialize(&error), "initialize rng-restored engine", error);
	Check(rng_restored.LoadRandomStreams(rng_stream_state, &error), "load rng streams", error);
	double modern_after = 0;
	double legacy_after = 0;
	Check(
		rng_restored.EvaluateNumber("vangers.rng.get_state('script')", &modern_after, &error),
		"modern state after rng load",
		error
	);
	Check(
		rng_restored.EvaluateNumber(
			"vangers.rng.legacy_get_state('shop.price')", &legacy_after, &error
		),
		"legacy state after rng load",
		error
	);
	Check(NearlyEqual(modern_before, modern_after), "modern rng state round-trips");
	Check(NearlyEqual(legacy_before, legacy_after), "legacy rng state round-trips");

	double next_before = 0;
	double next_after = 0;
	Check(
		engine.EvaluateNumber("vangers.rng.int('script', 1000000)", &next_before, &error),
		"modern next before",
		error
	);
	Check(
		rng_restored.EvaluateNumber("vangers.rng.int('script', 1000000)", &next_after, &error),
		"modern next after",
		error
	);
	Check(NearlyEqual(next_before, next_after), "modern rng sequence continues");
	Check(
		engine.EvaluateNumber(
			"vangers.rng.legacy_int('shop.price', 1000000)", &next_before, &error
		),
		"legacy next before",
		error
	);
	Check(
		rng_restored.EvaluateNumber(
			"vangers.rng.legacy_int('shop.price', 1000000)", &next_after, &error
		),
		"legacy next after",
		error
	);
	Check(NearlyEqual(next_before, next_after), "legacy rng sequence continues");

	error.clear();
	Check(!rng_restored.LoadRandomStreams("not rng state", &error), "malformed rng state fails");
	Check(!error.empty(), "malformed rng state error", error);
	rng_restored.Shutdown();

	Check(
		engine.EvaluateNumber("vangers.rng.float('script_float')", &value, &error),
		"rng float",
		error
	);
	Check(value >= 0.0 && value < 1.0, "rng float range", std::to_string(value));

	Check(
		engine.EvaluateNumber("vangers.rng.get_state('script')", &value, &error),
		"rng get state",
		error
	);
	Check(value > 0.0, "rng state is nonzero", std::to_string(value));

	Check(
		engine.LoadString(
			"local stream = vangers.rng.stream('script_stream'); "
			"stream:seed(42); "
			"script_stream_a = stream:int(1000); "
			"script_stream_b = stream:int(1000); "
			"vangers.rng.seed('script_stream', 42); "
			"script_stream_flat_a = vangers.rng.int('script_stream', 1000); "
			"script_stream_flat_b = vangers.rng.int('script_stream', 1000)",
			"rng stream object",
			&error
		),
		"rng stream API",
		error
	);
	double stream_a = 0;
	double stream_b = 0;
	double flat_a = 0;
	double flat_b = 0;
	Check(engine.EvaluateNumber("script_stream_a", &stream_a, &error), "stream a", error);
	Check(engine.EvaluateNumber("script_stream_b", &stream_b, &error), "stream b", error);
	Check(engine.EvaluateNumber("script_stream_flat_a", &flat_a, &error), "flat a", error);
	Check(engine.EvaluateNumber("script_stream_flat_b", &flat_b, &error), "flat b", error);
	Check(NearlyEqual(stream_a, flat_a), "stream and flat RNG agree (a)", std::to_string(flat_a));
	Check(NearlyEqual(stream_b, flat_b), "stream and flat RNG agree (b)", std::to_string(flat_b));

	error.clear();
	Check(
		!engine.LoadString("vangers.rng.int('script', 0)", "rng invalid", &error),
		"rng rejects a non-positive limit"
	);
	Check(error.find("limit") != std::string::npos, "rng limit error is reported", error);

	engine.ResetRandomStreams();
	Check(
		engine.EvaluateNumber("vangers.rng.int('script', 10)", &value, &error),
		"rng works after reset",
		error
	);

	const std::string fixture = std::string(TEST_SCRIPT_DIR) + "/reload.lua";
	Check(engine.LoadFile(fixture, &error), "load fixture", error);
	Check(
		engine.EvaluateNumber("script_fixture_reload_count()", &value, &error),
		"fixture count",
		error
	);
	Check(NearlyEqual(value, 1.0), "fixture first load", std::to_string(value));

	Check(engine.ReloadFile(fixture, &error), "reload fixture", error);
	Check(
		engine.EvaluateNumber("script_fixture_reload_count()", &value, &error),
		"fixture count after reload",
		error
	);
	Check(NearlyEqual(value, 2.0), "fixture reloaded", std::to_string(value));

	Check(
		engine.LoadString(
			"vangers.save.set('counter', 7); "
			"vangers.save.set('name', 'Vangers'); "
			"vangers.save.set('ratio', 1.5); "
			"vangers.save.set('table', {1, 2, flag = true, nested = {x = 3}})",
			"save state",
			&error
		),
		"populate save state",
		error
	);

	std::string saved_state;
	Check(engine.SaveState(&saved_state, &error), "save script state", error);
	Check(!saved_state.empty(), "script state is not empty");

	ScriptEngine restored;
	Check(restored.Initialize(&error), "initialize restored engine", error);
	Check(restored.LoadState(saved_state, &error), "load script state", error);
	Check(
		restored.LoadString(
			"assert(vangers.save.get('counter') == 7); "
			"assert(vangers.save.get('name') == 'Vangers'); "
			"assert(vangers.save.get('ratio') == 1.5); "
			"local t = vangers.save.get('table'); "
			"assert(t[1] == 1 and t[2] == 2 and t.flag == true and t.nested.x == 3); "
			"assert(vangers.save.get('missing') == nil)",
			"restored save state",
			&error
		),
		"restored save state is visible",
		error
	);

	std::string resaved_state;
	Check(restored.SaveState(&resaved_state, &error), "resave script state", error);
	Check(resaved_state == saved_state, "script state is byte-deterministic");

	error.clear();
	Check(!restored.LoadState("not a save", &error), "malformed save state fails");
	Check(!error.empty(), "malformed save state reports an error", error);

	Check(
		engine.LoadString("vangers.save.set('bad', function() end)", "bad save state", &error),
		"store unsupported save value",
		error
	);
	error.clear();
	Check(!engine.SaveState(&saved_state, &error), "functions cannot be saved");
	Check(error.find("supports only") != std::string::npos, "unsupported save error", error);
	Check(
		engine.LoadString("vangers.save.clear()", "clear save state", &error),
		"clear save state",
		error
	);
	Check(
		engine.EvaluateNumber("vangers.save.get('counter') == nil and 1 or 0", &value, &error),
		"save state cleared",
		error
	);
	Check(NearlyEqual(value, 1.0), "save state clear value", std::to_string(value));

	restored.Shutdown();

	Check(engine.Stats().calls > 0, "calls are counted");
	Check(engine.Stats().errors >= 4, "errors are counted", std::to_string(engine.Stats().errors));
	Check(engine.Stats().memory_used > 0, "memory is tracked");
	Check(engine.Stats().memory_peak >= engine.Stats().memory_used, "memory peak is tracked");

	engine.Shutdown();
	Check(!engine.IsInitialized(), "shutdown clears the state");

	return failures == 0 ? 0 : 1;
}
