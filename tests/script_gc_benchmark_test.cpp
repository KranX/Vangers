#include "script/script_engine.h"

extern "C" {
#include <lua.h>
}

#include <algorithm>
#include <chrono>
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

} // namespace

int main() {
	using namespace vangers::script;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize benchmark engine", error);

	const std::size_t baseline = engine.Stats().memory_used;
	Check(baseline > 0, "baseline memory is reported", std::to_string(baseline));

	Check(
		engine.LoadString(
			"chunks = {} "
			"for i = 1, 200 do "
			"  chunks[i] = { id = i, name = string.rep('x', 64), values = {} } "
			"  for j = 1, 64 do chunks[i].values[j] = i * j end "
			"end",
			"allocate benchmark state",
			&error
		),
		"allocate benchmark memory",
		error
	);

	const std::size_t loaded = engine.Stats().memory_used;
	Check(loaded > baseline, "allocation grows memory", std::to_string(loaded));

	std::vector<double> gc_ms;
	gc_ms.reserve(30);
	for (int i = 0; i < 30; ++i) {
		const auto start = std::chrono::steady_clock::now();
		lua_gc(engine.LuaState(), LUA_GCCOLLECT, 0);
		const auto end = std::chrono::steady_clock::now();
		gc_ms.push_back(
			std::chrono::duration<double, std::milli>(end - start).count()
		);
	}

	Check(
		engine.LoadString("chunks = nil", "release", &error),
		"release benchmark memory",
		error
	);
	lua_gc(engine.LuaState(), LUA_GCCOLLECT, 0);
	const std::size_t released = engine.Stats().memory_used;
	Check(released < loaded, "released state lowers memory", std::to_string(released));

	const double p50 = Percentile(gc_ms, 0.50);
	const double p99 = Percentile(gc_ms, 0.99);
	const double max_ms = Percentile(gc_ms, 1.0);
	const ScriptStats stats = engine.Stats();

	std::cout << "Lua GC: p50=" << p50 << "ms p99=" << p99 << "ms max=" << max_ms
			  << "ms used=" << released << "B peak=" << stats.memory_peak << "B\n";

	Check(p99 < 50.0, "GC p99 budget", std::to_string(p99) + "ms");
	Check(stats.memory_peak < 64u * 1024u * 1024u, "memory peak budget",
		std::to_string(stats.memory_peak));
	Check(released < stats.memory_peak, "released memory below peak");

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
