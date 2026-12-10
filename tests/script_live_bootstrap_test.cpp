#include "script/live_session.h"
#include "script/script_engine.h"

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

bool NumberIs(
	vangers::script::LiveScriptSession &session,
	const std::string &expression,
	double expected
) {
	std::string error;
	double value = 0;
	if (!session.Engine().EvaluateNumber(expression, &value, &error)) {
		Check(false, "evaluate " + expression, error);
		return false;
	}
	const bool ok = value == expected;
	if (!ok) {
		Check(false, expression, std::to_string(value) + " != " + std::to_string(expected));
	}
	return ok;
}

const vangers::script::LiveModuleInfo *
Find(const vangers::script::LiveScriptSession &session, const std::string &name) {
	for (const auto &module : session.Modules()) {
		if (module.name == name) {
			return &module;
		}
	}
	return nullptr;
}

void CheckStatus(
	const vangers::script::LiveScriptSession &session,
	const std::string &name,
	vangers::script::LiveModuleStatus status
) {
	const auto *module = Find(session, name);
	Check(module != nullptr, "module present: " + name);
	if (module == nullptr) {
		return;
	}
	Check(module->status == status, "module status: " + name, module->detail);
}

} // namespace

int main() {
	using namespace vangers::script;

	const std::string fixtures(TEST_SCRIPT_FIXTURES_DIR);
	std::string error;

	// Domain-gated plan: trade loads, combat is skipped, a broken module is
	// cached and does not stop the session or the remaining modules.
	LiveScriptSession session(fixtures + "/live_bootstrap", TEST_DATA_DIR);
	session.SetAllowedDomains({"trade"});
	Check(session.Initialize(&error), "initialize domain-gated session", error);
	if (!session.IsInitialized()) {
		return 1;
	}
	Check(session.ModError().empty(), "live mods load", session.ModError());
	Check(session.Data().FindItem("MOD_ITEM") != nullptr, "live mod item applied");
	Check(NumberIs(session, "vangers.save.get('live_mod_loaded')", 1), "live mod ran");

	Check(session.Modules().size() == 5, "module plan entry count");
	CheckStatus(session, "bootstrap/good", LiveModuleStatus::Loaded);
	CheckStatus(session, "bootstrap/broken", LiveModuleStatus::Failed);
	CheckStatus(session, "bootstrap/disabled", LiveModuleStatus::Disabled);
	CheckStatus(session, "bootstrap/trade", LiveModuleStatus::Loaded);
	CheckStatus(session, "bootstrap/combat", LiveModuleStatus::Skipped);

	const auto *broken = Find(session, "bootstrap/broken");
	Check(
		broken != nullptr && broken->detail.find("bootstrap broken module") != std::string::npos,
		"broken module error is reported",
		broken != nullptr ? broken->detail : std::string()
	);
	Check(
		session.FailedModules().count("bootstrap/broken") == 1, "broken module is cached as failed"
	);
	Check(
		session.FailedModules().count("bootstrap/disabled") == 0, "disabled module is not a failure"
	);
	Check(
		session.FailedModules().count("bootstrap/combat") == 0,
		"domain-skipped module is not a failure"
	);

	Check(NumberIs(session, "vangers.save.get('bootstrap_trade_loaded')", 1), "trade module ran");
	Check(NumberIs(session, "(bootstrap_combat_loaded or 0)", 0), "skipped module did not run");

	Check(session.Tick(1, &error), "tick initialized session", error);
	Check(NumberIs(session, "vangers.save.get('bootstrap_init')", 1), "init callback ran");
	Check(
		NumberIs(session, "vangers.save.get('bootstrap_good')", 1), "healthy module callback ran"
	);
	Check(session.Tick(2, &error), "tick again", error);
	Check(
		NumberIs(session, "vangers.save.get('bootstrap_good')", 2),
		"healthy module callback once per tick"
	);

	// Reload re-executes the loaded modules and keeps a single callback.
	Check(session.Reload(&error), "reload with failed module present", error);
	Check(session.Tick(3, &error), "tick after reload", error);
	Check(
		NumberIs(session, "vangers.save.get('bootstrap_good')", 3),
		"reload does not duplicate callbacks"
	);

	// No domain filter: every enabled module loads, including the broken one,
	// which stays isolated.
	{
		LiveScriptSession all(fixtures + "/live_bootstrap", "");
		Check(all.Initialize(&error), "initialize unrestricted session", error);
		Check(all.Modules().size() == 5, "unrestricted module count");
		CheckStatus(all, "bootstrap/good", LiveModuleStatus::Loaded);
		CheckStatus(all, "bootstrap/broken", LiveModuleStatus::Failed);
		CheckStatus(all, "bootstrap/disabled", LiveModuleStatus::Disabled);
		CheckStatus(all, "bootstrap/trade", LiveModuleStatus::Loaded);
		CheckStatus(all, "bootstrap/combat", LiveModuleStatus::Loaded);
		Check(NumberIs(all, "vangers.save.get('bootstrap_combat_loaded')", 1), "combat module ran");
		Check(all.Tick(1, &error), "tick unrestricted session", error);
	}

	// A script tree without a plan keeps the old live/init.lua behaviour.
	{
		LiveScriptSession legacy(fixtures, "");
		Check(legacy.Initialize(&error), "initialize session without module plan", error);
		Check(legacy.Modules().empty(), "missing plan loads no modules");
		Check(legacy.Tick(1, &error), "tick session without module plan", error);
		Check(NumberIs(legacy, "vangers.save.get('live_tick')", 1), "legacy init callback ran");
	}

	// The production plan must load cleanly against the real script tree; this
	// catches a module that only works under its headless test harness.
	{
		LiveScriptSession production(TEST_PROJECT_SCRIPTS_DIR, TEST_DATA_DIR);
		Check(production.Initialize(&error), "initialize production module plan", error);
		int failed_modules = 0;
		for (const auto &module : production.Modules()) {
			if (module.status == LiveModuleStatus::Failed) {
				++failed_modules;
				std::cerr << "production module failed: " << module.name << ": " << module.detail
						  << '\n';
			}
		}
		Check(failed_modules == 0, "production module plan has no load failures");
		Check(production.Modules().size() >= 40, "production module plan is populated");
		Check(production.Tick(1, &error), "tick production module plan", error);
	}

	// Structural plan errors fail initialization before any module runs.
	{
		LiveScriptSession bad(fixtures + "/live_bootstrap_bad", "");
		error.clear();
		Check(!bad.Initialize(&error), "invalid module plan fails initialization");
		Check(
			error.find("module name") != std::string::npos,
			"invalid module plan reports the entry",
			error
		);
		Check(!bad.IsInitialized(), "invalid plan leaves the session shut down");
	}
	{
		LiveScriptSession future(fixtures + "/live_bootstrap_api", "");
		error.clear();
		Check(!future.Initialize(&error), "newer module plan API fails initialization");
		Check(
			error.find("requires API 99") != std::string::npos,
			"newer module plan reports the API version",
			error
		);
	}

	session.Shutdown();
	return failures == 0 ? 0 : 1;
}
