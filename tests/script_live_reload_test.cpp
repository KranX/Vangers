#include "script/live_session.h"
#include "script/script_engine.h"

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

double Number(vangers::script::LiveScriptSession &session, const std::string &expression) {
	std::string error;
	double value = 0;
	if (!session.Engine().EvaluateNumber(expression, &value, &error)) {
		Check(false, "evaluate " + expression, error);
		return -1.0;
	}
	return value;
}

} // namespace

int main() {
	using namespace vangers::script;

	LiveScriptSession session(TEST_RELOAD_SCRIPTS_DIR, "");
	std::string error;
	Check(session.Initialize(&error), "initialize live session", error);
	Check(Number(session, "live_reload_count") == 1.0, "initial script load");

	Check(session.Tick(1, &error), "tick without reload", error);
	Check(Number(session, "live_reload_count") == 1.0, "no reload on normal tick");

	Check(
		session.Engine().LoadString(
			"assert(vangers.game.reload() == true, 'reload request')",
			"request reload",
			&error
		),
		"request reload",
		error
	);
	Check(Number(session, "live_reload_count") == 1.0, "reload is deferred");
	Check(session.Tick(2, &error), "tick applies reload", error);
	Check(Number(session, "live_reload_count") == 2.0, "script re-executed on tick");

	Check(session.Reload(&error), "direct reload", error);
	Check(Number(session, "live_reload_count") == 3.0, "direct reload re-executes");

	LiveScriptSession idle;
	Check(!idle.Reload(&error), "reload before initialize fails");
	Check(!error.empty(), "uninitialized reload reports an error", error);

	session.Shutdown();
	return failures == 0 ? 0 : 1;
}
