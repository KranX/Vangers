#include "script/script_host.h"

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

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);

	ScriptHost host(engine, std::string(TEST_SCRIPT_DIR) + "/host");
	Check(host.Loaded().empty(), "host starts empty");
	Check(host.Load("core/init.lua", &error), "load core script", error);
	Check(host.Loaded().size() == 1, "host tracks loaded scripts");

	double value = 0;
	Check(host.Tick(10, &error), "tick 10", error);
	Check(engine.EvaluateNumber("script_host_ticks", &value, &error), "ticks after 10", error);
	Check(NearlyEqual(value, 10.0), "tick event payload", std::to_string(value));

	Check(host.Tick(11, &error), "tick 11", error);
	Check(engine.EvaluateNumber("script_host_ticks", &value, &error), "ticks after 11", error);
	Check(NearlyEqual(value, 21.0), "tick events accumulate", std::to_string(value));

	Check(host.Emit("host.custom", 11, &error), "custom event", error);
	Check(
		engine.EvaluateNumber("script_host_custom", &value, &error), "custom event payload", error
	);
	Check(NearlyEqual(value, 1.0), "custom event fired", std::to_string(value));

	Check(host.ReloadAll(&error), "reload all", error);
	Check(host.Tick(12, &error), "tick after reload", error);
	Check(engine.EvaluateNumber("script_host_ticks", &value, &error), "ticks after reload", error);
	Check(
		NearlyEqual(value, 12.0),
		"reload resets state without duplicate callbacks",
		std::to_string(value)
	);

	Check(
		engine.EvaluateNumber("script_host_custom", &value, &error), "custom after reload", error
	);
	Check(NearlyEqual(value, 0.0), "reload resets module globals", std::to_string(value));

	error.clear();
	Check(!host.Load("../escape.lua", &error), "path traversal is rejected");
	Check(!error.empty(), "path traversal reports an error", error);

	error.clear();
	Check(!host.Load("missing.lua", &error), "missing script fails");
	Check(!error.empty(), "missing script reports an error", error);

	Check(host.Loaded().size() == 1, "failed loads do not change the list");

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
