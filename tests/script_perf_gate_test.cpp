#include "script/script_engine.h"
#include "script/script_host.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

extern "C" {
#include <lua.h>
}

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

double Percentile(std::vector<double> values, double fraction) {
	if (values.empty()) {
		return 0.0;
	}
	std::sort(values.begin(), values.end());
	const std::size_t index = static_cast<std::size_t>(
		fraction * static_cast<double>(values.size() - 1)
	);
	return values[index];
}

bool RunUiHookGate() {
	using namespace vangers::script;

	ScriptEngine engine;
	std::string error;
	if (!engine.Initialize(&error)) {
		Check(false, "initialize ui perf engine", error);
		return false;
	}
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	if (!host.Load("ui/state.lua", &error)) {
		Check(false, "load ui perf state", error);
		return false;
	}
	if (!engine.LoadString(
			"perf_ui = vangers.ui.new('main_menu'); "
			"perf_ui = assert(vangers.ui.apply(perf_ui, 'open', { screen = 'new_game' })); "
			"perf_ui = assert(vangers.ui.apply(perf_ui, 'open', { screen = 'game' }))",
			"ui perf setup",
			&error
		)) {
		Check(false, "setup ui perf", error);
		return false;
	}

	std::vector<double> frame_ms;
	frame_ms.reserve(120);
	if (!engine.LoadString(
			R"lua(
function perf_ui_frame()
	for i = 1, 60 do
		perf_ui = assert(vangers.ui.apply(perf_ui, "focus", { index = i }))
		perf_ui = assert(vangers.ui.apply(perf_ui, "scroll", { delta = (i % 3) - 1 }))
	end
end
)lua",
			"ui frame function",
			&error
		)) {
		Check(false, "define ui frame function", error);
		return false;
	}
	// Warm the allocator and Lua stack before measuring; the gate is about
	// steady-state frame cost, not first-touch page faults.
	for (int warmup = 0; warmup < 10; ++warmup) {
		lua_gc(engine.LuaState(), LUA_GCSTEP, 1);
		if (!engine.Call("perf_ui_frame", &error)) {
			Check(false, "ui frame warmup", error);
			return false;
		}
	}
	for (int frame = 0; frame < 120; ++frame) {
		const auto started = std::chrono::steady_clock::now();
		lua_gc(engine.LuaState(), LUA_GCSTEP, 1);
		const bool ok = engine.Call("perf_ui_frame", &error);
		if (!ok) {
			Check(false, "ui frame hook", error);
			return false;
		}
		const auto finished = std::chrono::steady_clock::now();
		frame_ms.push_back(
			std::chrono::duration<double, std::milli>(finished - started).count()
		);
	}
	engine.Shutdown();

	const double p50 = Percentile(frame_ms, 0.50);
	const double p99 = Percentile(frame_ms, 0.99);
	std::cout << "ui frame hooks (120 actions): p50=" << p50 << "ms p99=" << p99
			  << "ms\n";
	Check(p99 <= 1.0, "GATE-05 UI frame hook p99", std::to_string(p99) + "ms");
	return true;
}

} // namespace

int main() {
	bool ok = true;
	ok = RunUiHookGate() && ok;
	return failures == 0 && ok ? 0 : 1;
}
