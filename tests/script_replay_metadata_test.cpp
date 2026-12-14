#include "script/script_engine.h"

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

} // namespace

int main() {
	using namespace vangers::script;

	const std::string fixture_a = std::string(TEST_SCRIPT_DIR) + "/metadata_a.lua";
	const std::string fixture_b = std::string(TEST_SCRIPT_DIR) + "/metadata_b.lua";

	std::string error;
	ScriptEngine engine_a;
	Check(engine_a.Initialize(&error), "initialize engine a", error);
	Check(engine_a.LoadFile(fixture_a, &error), "load fixture a", error);
	const ReplayMetadata metadata_a = engine_a.CurrentReplayMetadata();
	Check(metadata_a.api_version == ScriptEngine::kApiVersion, "metadata api version");
	Check(metadata_a.source_hash != 0, "metadata source hash");
	Check(metadata_a.tick == 0, "metadata initial tick");

	ScriptEngine engine_b;
	Check(engine_b.Initialize(&error), "initialize engine b", error);
	Check(engine_b.LoadFile(fixture_a, &error), "load fixture a again", error);
	Check(
		engine_b.CurrentReplayMetadata().source_hash == metadata_a.source_hash,
		"same source has the same hash"
	);
	Check(engine_b.LoadFile(fixture_a, &error), "reload fixture a", error);
	Check(
		engine_b.CurrentReplayMetadata().source_hash == metadata_a.source_hash,
		"reload keeps the same hash"
	);

	ScriptEngine engine_c;
	Check(engine_c.Initialize(&error), "initialize engine c", error);
	Check(engine_c.LoadFile(fixture_b, &error), "load fixture b", error);
	Check(
		engine_c.CurrentReplayMetadata().source_hash != metadata_a.source_hash,
		"different source changes the hash"
	);
	Check(engine_c.LoadFile(fixture_a, &error), "load fixture a with b", error);
	const std::uint64_t combined_hash = engine_c.CurrentReplayMetadata().source_hash;
	Check(combined_hash != metadata_a.source_hash, "combined source hash differs from a");
	Check(
		engine_c.CurrentReplayMetadata().source_hash == combined_hash,
		"combined hash is stable between reads"
	);

	Check(engine_a.UpdateTimers(5, &error), "advance metadata tick", error);
	std::string metadata;
	Check(engine_a.SaveReplayMetadata(&metadata, &error), "save replay metadata", error);
	Check(metadata.rfind("VRM1", 0) == 0, "replay metadata magic");

	ScriptEngine engine_d;
	Check(engine_d.Initialize(&error), "initialize engine d", error);
	ReplayMetadata parsed;
	Check(engine_d.LoadReplayMetadata(metadata, &parsed, &error), "load replay metadata", error);
	Check(parsed.format_version == 2, "parsed format version");
	Check(parsed.api_version == metadata_a.api_version, "parsed api version");
	Check(parsed.source_hash == metadata_a.source_hash, "parsed source hash");
	Check(parsed.tick == 5, "parsed tick");
	Check(parsed.engine_version == "0.2.0", "parsed engine version");

	std::string legacy = metadata.substr(0, 28);
	legacy[4] = 1;
	legacy[5] = 0;
	legacy[6] = 0;
	legacy[7] = 0;
	Check(engine_d.LoadReplayMetadata(legacy, &parsed, &error), "legacy metadata loads", error);
	Check(parsed.format_version == 1, "legacy format version");
	Check(parsed.engine_version.empty(), "legacy engine version is empty");

	// Golden VRM1 v1 fixture (28 bytes, no engine version).
	{
		const std::filesystem::path path =
			std::filesystem::path(TEST_SCRIPT_DIR) / "compat" / "vrm1_v1.bin";
		std::ifstream input(path, std::ios::binary);
		std::ostringstream buffer;
		buffer << input.rdbuf();
		const std::string golden = buffer.str();
		Check(golden.size() == 28, "vrm1 v1 golden size");
		error.clear();
		ReplayMetadata golden_metadata;
		Check(
			engine_d.LoadReplayMetadata(golden, &golden_metadata, &error),
			"load vrm1 v1 golden",
			error
		);
		Check(golden_metadata.format_version == 1, "vrm1 v1 golden format version");
		Check(golden_metadata.api_version == 2, "vrm1 v1 golden api version");
		Check(
			golden_metadata.source_hash == 0x0123456789abcdefull,
			"vrm1 v1 golden source hash"
		);
		Check(golden_metadata.tick == 4242, "vrm1 v1 golden tick");
		Check(golden_metadata.engine_version.empty(), "vrm1 v1 golden engine version");
	}

	error.clear();
	Check(!engine_d.LoadReplayMetadata("bad", &parsed, &error), "short metadata fails");
	Check(!error.empty(), "short metadata error", error);

	std::string future = metadata;
	future[4] = 3;
	future[5] = 0;
	future[6] = 0;
	future[7] = 0;
	error.clear();
	Check(!engine_d.LoadReplayMetadata(future, &parsed, &error), "future metadata fails");
	Check(!error.empty(), "future metadata error", error);

	error.clear();
	Check(
		!engine_d.LoadReplayMetadata(metadata.substr(0, metadata.size() - 1), &parsed, &error),
		"truncated metadata fails"
	);
	Check(!error.empty(), "truncated metadata error", error);

	std::string wrong_magic = metadata;
	wrong_magic[0] = 'X';
	error.clear();
	Check(!engine_d.LoadReplayMetadata(wrong_magic, &parsed, &error), "wrong magic fails");
	Check(!error.empty(), "wrong magic error", error);

	engine_d.Shutdown();
	engine_c.Shutdown();
	engine_b.Shutdown();
	engine_a.Shutdown();
	return failures == 0 ? 0 : 1;
}
