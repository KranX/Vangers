#include "script/game_data.h"
#include "script/headless_save.h"
#include "script/headless_world.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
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

std::uint32_t ReadU32(const std::string &data, std::size_t *offset) {
	std::uint32_t value = 0;
	for (int i = 0; i < 4; ++i) {
		value |= static_cast<std::uint32_t>(
					 static_cast<unsigned char>(data[*offset + static_cast<std::size_t>(i)])
				 )
				 << (8 * i);
	}
	*offset += 4;
	return value;
}

std::string WithVersion(const std::string &bundle, std::uint32_t version) {
	std::string copy = bundle;
	for (int i = 0; i < 4; ++i) {
		copy[4 + static_cast<std::size_t>(i)] = static_cast<char>((version >> (8 * i)) & 0xFFu);
	}
	return copy;
}

std::string WithMagic(const std::string &bundle, const char *magic) {
	std::string copy = bundle;
	for (int i = 0; i < 4; ++i) {
		copy[static_cast<std::size_t>(i)] = magic[i];
	}
	return copy;
}

// Legacy v1 bundles may stop after the RNG section; runtime and replay
// metadata were added later.
std::string StripOptionalSections(const std::string &bundle) {
	std::size_t offset = 8;
	for (int section = 0; section < 3; ++section) {
		const std::uint32_t size = ReadU32(bundle, &offset);
		offset += size;
	}
	return bundle.substr(0, offset);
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

std::string ReadFixture(const std::string &name) {
	const std::filesystem::path path =
		std::filesystem::path(TEST_DATA_DIR) / "compat" / name;
	std::ifstream input(path, std::ios::binary);
	std::ostringstream buffer;
	buffer << input.rdbuf();
	return buffer.str();
}

bool MakeSession(
	vangers::script::GameData &data,
	vangers::script::ScriptEngine &engine,
	vangers::script::HeadlessWorld &world,
	vangers::script::ScriptHost *&host,
	vangers::script::LuaGameplayHooks *&hooks,
	std::string *error
) {
	Check(engine.Initialize(error), "initialize engine", *error);
	Check(data.RegisterLua(engine, error), "register data", *error);
	Check(world.RegisterLua(engine, error), "register simulation", *error);
	host = new vangers::script::ScriptHost(engine, TEST_SCRIPTS_DIR);
	Check(host->Load("headless/auto_rng.lua", error), "load auto rng script", *error);
	Check(host->Load("headless/runtime_timer.lua", error), "load runtime timer script", *error);
	hooks = new vangers::script::LuaGameplayHooks(engine);
	return failures == 0;
}

} // namespace

int main() {
	using namespace vangers::script;

	GameData data;
	std::string error;
	const std::string data_directory = std::string(TEST_DATA_DIR) + "/game_data";
	Check(data.LoadDirectory(data_directory, &error), "load data", error);

	// Golden headless world versions 1..4 remain loadable.
	for (int version = 1; version <= 4; ++version) {
		const std::string name = "headless_world_v" + std::to_string(version) + ".txt";
		const std::string fixture = ReadFixture(name);
		Check(!fixture.empty(), "read " + name);
		HeadlessWorld golden_world(data);
		std::string golden_error;
		Check(
			golden_world.Load(fixture, &golden_error),
			"load golden " + name,
			golden_error
		);
		const HeadlessEntity *actor = golden_world.Get(ObjectHandle{5, 1});
		Check(actor != nullptr, "golden " + name + " actor exists");
		if (actor != nullptr) {
			Check(actor->name == "Courier", "golden " + name + " actor name");
			Check(actor->x == 10 && actor->y == 20, "golden " + name + " actor position");
			Check(!actor->world.empty(), "golden " + name + " actor world");
			if (version == 4) {
				Check(actor->world == "TestWorld", "golden v4 keeps world");
			}
		}
	}

	// Golden VHLS v1 bundle without the optional runtime/metadata sections.
	{
		const std::string fixture = ReadFixture("vhls_v1.bin");
		Check(fixture.compare(0, 4, "VHLS") == 0, "vhls v1 golden magic");
		ScriptEngine golden_engine;
		HeadlessWorld golden_world(data);
		std::string golden_error;
		Check(golden_engine.Initialize(&golden_error), "initialize vhls golden engine", golden_error);
		Check(
			LoadHeadlessState(golden_world, golden_engine, fixture, &golden_error),
			"load vhls v1 golden",
			golden_error
		);
		const HeadlessEntity *actor = golden_world.Get(ObjectHandle{5, 1});
		Check(actor != nullptr && actor->name == "Courier", "vhls v1 golden actor");
		double legacy_value = 0;
		Check(
			golden_engine.EvaluateNumber(
				"vangers.save.get('legacy_value')", &legacy_value, &golden_error
			),
			"vhls v1 golden script value",
			golden_error
		);
		Check(legacy_value == 7.0, "vhls v1 golden script value is 7");
		golden_engine.Shutdown();
	}

	ScriptEngine engine_a;
	HeadlessWorld world_a(data);
	ScriptHost *host_a = nullptr;
	LuaGameplayHooks *hooks_a = nullptr;
	MakeSession(data, engine_a, world_a, host_a, hooks_a, &error);
	const ObjectHandle courier_a = world_a.Spawn("Courier", "courier", 0, 0, 10, 0);
	RunTicks(world_a, *hooks_a, 1, 5, &error);

	std::string bundle_a;
	Check(SaveHeadlessState(world_a, engine_a, &bundle_a, &error), "save bundle a", error);
	Check(bundle_a.find("VRM1") != std::string::npos, "bundle includes replay metadata");
	std::size_t bundle_offset = 4;
	Check(ReadU32(bundle_a, &bundle_offset) == 2, "bundle uses version 2");

	std::string metadata_blob;
	Check(engine_a.SaveReplayMetadata(&metadata_blob, &error), "save replay metadata", error);
	std::size_t metadata_offset = 4;
	Check(ReadU32(metadata_blob, &metadata_offset) == 2, "replay metadata uses version 2");
	ReplayMetadata metadata;
	Check(
		engine_a.LoadReplayMetadata(metadata_blob, &metadata, &error),
		"load replay metadata",
		error
	);
	Check(metadata.format_version == 2, "replay metadata format version");
	Check(metadata.engine_version == "0.2.0", "replay metadata engine version");

	std::string legacy_metadata = metadata_blob.substr(0, 28);
	std::size_t legacy_version_offset = 4;
	for (int i = 0; i < 4; ++i) {
		legacy_metadata[legacy_version_offset + static_cast<std::size_t>(i)] =
			static_cast<char>((i == 0 ? 1 : 0) & 0xFF);
	}
	Check(
		engine_a.LoadReplayMetadata(legacy_metadata, &metadata, &error),
		"legacy replay metadata loads",
		error
	);
	Check(metadata.format_version == 1, "legacy metadata format version");
	Check(metadata.engine_version.empty(), "legacy metadata has no engine version");

	ScriptEngine engine_b;
	HeadlessWorld world_b(data);
	ScriptHost *host_b = nullptr;
	LuaGameplayHooks *hooks_b = nullptr;
	MakeSession(data, engine_b, world_b, host_b, hooks_b, &error);
	const ObjectHandle courier_b = world_b.Spawn("Courier", "courier", 0, 0, 10, 0);
	RunTicks(world_b, *hooks_b, 1, 5, &error);

	std::string bundle_b;
	Check(SaveHeadlessState(world_b, engine_b, &bundle_b, &error), "save bundle b", error);
	Check(bundle_a == bundle_b, "headless bundle is deterministic");

	// Restore the world, script registry and RNG streams from the bundle.
	ScriptEngine engine_c;
	HeadlessWorld world_c(data);
	Check(engine_c.Initialize(&error), "initialize restored engine", error);
	Check(LoadHeadlessState(world_c, engine_c, bundle_a, &error), "load restored bundle", error);
	Check(data.RegisterLua(engine_c, &error), "register restored data", error);
	Check(world_c.RegisterLua(engine_c, &error), "register restored simulation", error);
	ScriptHost host_c(engine_c, TEST_SCRIPTS_DIR);
	Check(host_c.Load("headless/auto_rng.lua", &error), "load restored script", error);
	Check(host_c.Load("headless/runtime_timer.lua", &error), "load restored timer script", error);
	LuaGameplayHooks hooks_c(engine_c);

	RunTicks(world_b, *hooks_b, 6, 10, &error);
	RunTicks(world_c, hooks_c, 6, 10, &error);

	std::string bundle_b_end;
	std::string bundle_c_end;
	Check(SaveHeadlessState(world_b, engine_b, &bundle_b_end, &error), "save bundle b end", error);
	Check(SaveHeadlessState(world_c, engine_c, &bundle_c_end, &error), "save bundle c end", error);
	Check(
		bundle_b_end == bundle_c_end, "restored bundle continues rng and world deterministically"
	);

	const HeadlessEntity *courier_c = world_c.Get(courier_a);
	Check(courier_c != nullptr, "restored courier exists");
	Check(courier_a == courier_b, "fresh sessions use the same handle");
	double ticks = 0;
	Check(
		engine_c.EvaluateNumber("vangers.save.get('auto.ticks')", &ticks, &error),
		"restored tick count",
		error
	);
	Check(ticks == 10.0, "restored script ran ten ticks", std::to_string(ticks));
	double runtime_timer = 0;
	Check(
		engine_c.EvaluateNumber("vangers.save.get('runtime.timer')", &runtime_timer, &error),
		"restored runtime timer count",
		error
	);
	Check(runtime_timer == 1.0, "restored named timer fired once", std::to_string(runtime_timer));

	// The restored bundle must not silently accept truncated or foreign data.
	error.clear();
	Check(
		!LoadHeadlessState(world_c, engine_c, bundle_a.substr(0, bundle_a.size() - 1), &error),
		"truncated bundle fails"
	);
	Check(!error.empty(), "truncated bundle error", error);
	error.clear();
	Check(!LoadHeadlessState(world_c, engine_c, "not a bundle", &error), "bad bundle fails");
	Check(!error.empty(), "bad bundle error", error);

	// Old v1 bundles without the optional runtime/replay sections still load.
	error.clear();
	const std::string legacy_bundle = StripOptionalSections(bundle_a);
	Check(legacy_bundle.size() < bundle_a.size(), "legacy bundle omits optional sections");
	Check(
		LoadHeadlessState(world_c, engine_c, legacy_bundle, &error), "legacy v1 bundle loads", error
	);
	Check(
		LoadHeadlessState(world_c, engine_c, WithVersion(bundle_a, 1), &error),
		"version 1 bundle layout loads",
		error
	);

	error.clear();
	Check(
		!LoadHeadlessState(world_c, engine_c, WithVersion(bundle_a, 3), &error),
		"future bundle version fails"
	);
	Check(error.find("unsupported version") != std::string::npos, "future version error", error);
	error.clear();
	Check(
		!LoadHeadlessState(world_c, engine_c, WithMagic(bundle_a, "XHLS"), &error),
		"unknown magic fails"
	);
	Check(error.find("unknown magic") != std::string::npos, "unknown magic error", error);

	delete hooks_a;
	delete host_a;
	delete hooks_b;
	delete host_b;
	return failures == 0 ? 0 : 1;
}
