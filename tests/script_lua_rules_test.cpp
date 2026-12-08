#include "script/game_data.h"
#include "script/script_engine.h"
#include "script/script_host.h"

#include <algorithm>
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

bool Load(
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

double Number(vangers::script::ScriptEngine &engine, const std::string &expression) {
	std::string error;
	double value = 0;
	if (!engine.EvaluateNumber(expression, &value, &error)) {
		Check(false, "evaluate " + expression, error);
		return -1;
	}
	return value;
}

} // namespace

int main() {
	using namespace vangers::script;

	GameData data;
	std::string error;
	const std::string data_directory = std::string(TEST_DATA_DIR) + "/game_data";
	data.SetExtTypesEnabled(true);
	Check(data.LoadDirectory(data_directory, &error), "load data", error);

	ScriptEngine engine;
	Check(engine.Initialize(&error), "initialize engine", error);
	Check(data.RegisterLua(engine, &error), "register data", error);
	Check(data.SealTypes(&error), "seal types", error);

	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("tests/harness.lua", &error), "load Lua harness", error);

	const std::filesystem::path test_dir = std::filesystem::path(TEST_SCRIPTS_DIR) / "tests";
	std::vector<std::filesystem::path> test_files;
	std::error_code ec;
	for (const auto &entry : std::filesystem::directory_iterator(test_dir, ec)) {
		if (!entry.is_regular_file() || entry.path().extension() != ".lua") {
			continue;
		}
		if (entry.path().filename() == "harness.lua") {
			continue;
		}
		test_files.push_back(entry.path());
	}
	if (ec) {
		Check(false, "list Lua tests", ec.message());
	}
	std::sort(test_files.begin(), test_files.end());
	Check(!test_files.empty(), "Lua test files exist");

	for (const std::filesystem::path &path : test_files) {
		const std::string relative =
			"tests/" + path.filename().generic_string();
		Check(host.Load(relative, &error), "load " + relative, error);
	}

	Check(Load(engine, "run_tests()", "run Lua tests", &error), "run Lua tests", error);
	const double total = Number(engine, "vangers_test_total");
	const double failed = Number(engine, "vangers_test_failed");
	Check(total >= 40, "Lua test count", std::to_string(total));
	Check(failed == 0, "Lua test failures", std::to_string(failed));

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
