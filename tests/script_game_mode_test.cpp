#include "network_game_config.h"
#include "script/behavior_host.h"
#include "script/game_data.h"
#include "script/game_mode.h"
#include "script/live_session.h"
#include "script/scripted_runtime.h"

#include <filesystem>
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

} // namespace

int main() {
	using namespace vangers;
	using namespace vangers::script;

	GameData data;
	std::string error;
	Check(data.LoadDirectory(std::string(TEST_DATA_DIR) + "/game_data", &error), "load data", error);

	// Schema 2 built-in mods are compiled by ScriptHost, not by the legacy
	// content-pack TOML loader.
	std::vector<std::string> warnings;
	Check(
		data.LoadContentPacks(std::string(TEST_SCRIPTS_DIR) + "/mods", &warnings, &error),
		"scan shipped schema 2 mods",
		error
	);
	Check(
		data.FindGameMode("example:snake") == nullptr,
		"schema 2 built-in mods add no content-pack game modes"
	);
	Check(
		data.Types().Find(TypeCategory::Object, "turret:turret") == nullptr,
		"schema 2 built-in mods add no content-pack types"
	);

	// Full live-session startup validates that the shipped mods compile through
	// the schema 2 path and register their behavior types and modes.
	std::error_code ec;
	if (std::filesystem::is_regular_file(
			std::filesystem::path(TEST_BIN_DIR) / "worlds.prm", ec
		)) {
		LiveScriptSession live(TEST_SCRIPTS_DIR, TEST_BIN_DIR);
		live.SetExtTypesEnabled(true);
		error.clear();
		Check(live.Initialize(&error), "initialize live session", error);
		const GameModeDefinition *control_point =
			live.ModGameModes().Find("example:control_point");
		Check(control_point != nullptr, "schema 2 example control point mode is compiled");
		Check(
			control_point != nullptr && control_point->fields.size() == 1 &&
				control_point->fields[0].name == "hold_ms" &&
				control_point->fields[0].int_value == 30000,
			"schema 2 mode carries its setting default"
		);
		const ModHashSet aggregate = live.AggregateModHashes();
		Check(aggregate.mod_schema_hash != 0, "aggregate mod schema hash");
		Check(aggregate.behavior_hash != 0, "aggregate behavior hash");
		Check(live.ScriptedObjects() != nullptr, "schema 2 object runtime is available");
		Check(
			live.ScriptedObjects() != nullptr &&
				live.ScriptedObjects()->Behaviors().Has("turret:turret"),
			"schema 2 turret type is registered"
		);
	}

	return failures == 0 ? 0 : 1;
}
