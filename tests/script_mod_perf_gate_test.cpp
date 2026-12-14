#include "script/game_data.h"
#include "script/lua_runtime.h"
#include "script/mod_behavior.h"
#include "script/mod_schema_lua.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iomanip>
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
	const std::size_t index =
		static_cast<std::size_t>(fraction * static_cast<double>(values.size() - 1));
	return values[index];
}

double MsSince(std::chrono::steady_clock::time_point start) {
	return std::chrono::duration<double, std::milli>(
			   std::chrono::steady_clock::now() - start
	)
		.count();
}

double MeasureSchemaInit(const std::filesystem::path &main_lua) {
	std::vector<double> samples;
	samples.reserve(80);
	for (int iteration = 0; iteration < 80; ++iteration) {
		const auto started = std::chrono::steady_clock::now();
		vangers::script::CompiledModSchema schema;
		std::string error;
		const bool ok = vangers::script::RunModSchemaSandbox(
			main_lua,
			"live",
			"1.0.0",
			2,
			{"net.objects"},
			&schema,
			&error,
			true
		);
		if (!ok || schema.object_types.empty()) {
			Check(false, "mod:init sandbox", error);
			break;
		}
		samples.push_back(MsSince(started));
	}
	const double p99 = Percentile(samples, 0.99);
	std::cout << "mod:init (" << samples.size() << " runs): p50="
			  << Percentile(samples, 0.50) << "ms p99=" << p99 << "ms\n";
	Check(p99 <= 50.0, "mod:init p99 <= 50ms", std::to_string(p99) + "ms");
	return p99;
}

double MeasureBehaviorStart(
	const std::filesystem::path &main_lua,
	const vangers::script::CompiledModSchema &schema
) {
	std::vector<double> samples;
	samples.reserve(80);
	for (int iteration = 0; iteration < 80; ++iteration) {
		const auto started = std::chrono::steady_clock::now();
		vangers::script::CompiledModBehavior behavior;
		std::string error;
		const bool ok = vangers::script::RunModBehaviorSandbox(
			main_lua, schema, &behavior, &error
		);
		if (!ok || !behavior.has_start || behavior.object_types.empty()) {
			Check(false, "mod:start sandbox", error);
			break;
		}
		samples.push_back(MsSince(started));
	}
	const double p99 = Percentile(samples, 0.99);
	std::cout << "mod:start (" << samples.size() << " runs): p50="
			  << Percentile(samples, 0.50) << "ms p99=" << p99 << "ms\n";
	Check(p99 <= 50.0, "mod:start p99 <= 50ms", std::to_string(p99) + "ms");
	return p99;
}

double MeasureLoadRegression(const std::filesystem::path &fixtures) {
	std::vector<double> samples;
	samples.reserve(12);
	for (int iteration = 0; iteration < 12; ++iteration) {
		const auto started = std::chrono::steady_clock::now();
		vangers::script::ScriptEngine engine;
		std::string error;
		if (!engine.Initialize(&error)) {
			Check(false, "initialize load engine", error);
			break;
		}
		vangers::script::ScriptHost host(engine, fixtures.string());
		const bool loaded = host.LoadMods("modules/mods_schema2_live", &error);
		engine.Shutdown();
		if (!loaded) {
			Check(false, "load schema2 mod", error);
			break;
		}
		samples.push_back(MsSince(started));
	}
	const double p99 = Percentile(samples, 0.99);
	std::cout << "mod load (" << samples.size() << " runs): p50="
			  << Percentile(samples, 0.50) << "ms p99=" << p99 << "ms\n";
	Check(p99 <= 500.0, "mod load p99 <= 500ms", std::to_string(p99) + "ms");
	return p99;
}

double MeasureCallbacks(const std::filesystem::path &fixtures) {
	using namespace vangers::script;
	std::string error;
	GameData data;
	if (!data.LoadDirectory((fixtures / "game_data").string(), &error)) {
		Check(false, "load callback game data", error);
		return 0.0;
	}
	if (!data.SealTypes(&error)) {
		Check(false, "seal callback types", error);
		return 0.0;
	}
	ScriptEngine engine;
	if (!engine.Initialize(&error)) {
		Check(false, "initialize callback engine", error);
		return 0.0;
	}
	ScriptHost host(engine, fixtures.string());
	if (!host.LoadMods("modules/mods_schema2_live", &error)) {
		Check(false, "load callback mod", error);
		engine.Shutdown();
		return 0.0;
	}
	LuaObjectRuntime runtime(engine, host, data);
	runtime.Behaviors().SetLogCallback(
		[](std::string_view, std::string_view) {}
	);
	if (!runtime.Initialize(&error)) {
		Check(false, "initialize callback runtime", error);
		engine.Shutdown();
		return 0.0;
	}
	const std::uint32_t id = runtime.Spawn("live:object/turret", "Perf", 0, 0, 0, &error);
	if (id == 0) {
		Check(false, "spawn callback object", error);
		engine.Shutdown();
		return 0.0;
	}

	std::vector<double> samples;
	samples.reserve(140);
	for (int iteration = 0; iteration < 140; ++iteration) {
		const auto started = std::chrono::steady_clock::now();
		if (!runtime.Tick(static_cast<std::uint64_t>(iteration + 1), &error)) {
			Check(false, "callback tick", error);
			break;
		}
		if (iteration >= 20) {
			samples.push_back(MsSince(started));
		}
	}
	runtime.Stop();
	engine.Shutdown();
	const double p99 = Percentile(samples, 0.99);
	std::cout << "mod callbacks (" << samples.size()
			  << " ticks): p50=" << Percentile(samples, 0.50)
			  << "ms p99=" << p99 << "ms\n";
	Check(p99 <= 10.0, "mod callbacks p99 <= 10ms", std::to_string(p99) + "ms");
	return p99;
}

} // namespace

int main() {
	using namespace vangers::script;
	const std::filesystem::path fixtures(TEST_FIXTURES_DIR);
	const std::filesystem::path main_lua =
		fixtures / "modules" / "mods_schema2_live" / "live" / "main.lua";

	CompiledModSchema schema;
	std::string error;
	if (!RunModSchemaSandbox(
			main_lua, "live", "1.0.0", 2, {"net.objects"}, &schema, &error, true
		)) {
		Check(false, "compile schema for gates", error);
		return 1;
	}
	MeasureSchemaInit(main_lua);
	MeasureBehaviorStart(main_lua, schema);
	MeasureLoadRegression(fixtures);
	MeasureCallbacks(fixtures);
	return failures == 0 ? 0 : 1;
}
