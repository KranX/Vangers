#include "script/script_engine.h"
#include "script/script_host.h"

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

bool Eval(
	vangers::script::ScriptEngine &engine,
	const std::string &expression,
	double *value,
	std::string *error
) {
	if (!engine.EvaluateNumber(expression, value, error)) {
		Check(false, "evaluate " + expression, *error);
		return false;
	}
	return true;
}

bool Run(
	vangers::script::ScriptEngine &engine,
	const std::string &chunk,
	const std::string &name,
	std::string *error
) {
	return engine.LoadString(chunk, name, error);
}

} // namespace

int main() {
	using namespace vangers::script;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.Load("core/diagnostics.lua", &error), "load diagnostics", error);

	double value = 0;
	Check(
		Eval(engine, "vangers.diagnostics.stats().memory_used", &value, &error),
		"stats memory",
		error
	);
	Check(value > 0, "stats report allocated memory", std::to_string(value));
	Check(
		Eval(engine, "vangers.diagnostics.stats().memory_limit", &value, &error),
		"stats memory limit",
		error
	);
	Check(value > 0, "stats report memory limit", std::to_string(value));
	Check(
		Eval(engine, "vangers.diagnostics.stats().instruction_budget", &value, &error),
		"stats instruction budget",
		error
	);
	Check(value > 0, "stats report instruction budget", std::to_string(value));
	Check(Eval(engine, "#vangers.diagnostics.report()", &value, &error), "empty report", error);
	Check(value == 0, "empty report size", std::to_string(value));

	Check(
		Run(engine,
			"local function work(n) local sum = 0 "
			"for i = 1, n do sum = sum + i end return sum end; "
			"diagnostics_sum = vangers.diagnostics.profile('work', work, 10000)",
			"profile work",
			&error),
		"profile work",
		error
	);
	Check(Eval(engine, "diagnostics_sum", &value, &error), "profile result", error);
	Check(value == 50005000.0, "profile result value", std::to_string(value));
	Check(
		Eval(engine, "vangers.diagnostics.profiles.work.calls", &value, &error),
		"profile calls",
		error
	);
	Check(value == 1.0, "profile calls value", std::to_string(value));
	Check(
		Eval(engine, "vangers.diagnostics.profiles.work.instructions", &value, &error),
		"profile instructions",
		error
	);
	Check(value > 0, "profile counted instructions", std::to_string(value));
	Check(Eval(engine, "#vangers.diagnostics.report()", &value, &error), "report size", error);
	Check(value == 1.0, "report has one row", std::to_string(value));
	Check(
		Run(engine,
			"assert(vangers.diagnostics.report()[1].name == 'work', 'report name')",
			"report name assert",
			&error),
		"report name is work",
		error
	);

	Check(
		Run(engine,
			"local ok = pcall(function() "
			"vangers.diagnostics.profile('bad', function() error('boom') end) end); "
			"assert(not ok, 'profile error must propagate')",
			"profile error",
			&error),
		"profile error propagates",
		error
	);
	Check(
		Run(engine,
			"local bad; for _, row in ipairs(vangers.diagnostics.report()) do "
			"if row.name == 'bad' then bad = row end end; "
			"assert(bad and bad.errors == 1, 'error counter')",
			"profile error counter",
			&error),
		"profile error counted",
		error
	);
	Check(
		Run(engine,
			"assert(vangers.diagnostics.report()[1].name == 'bad', 'sorted report')",
			"sorted report",
			&error),
		"sorted report starts with bad",
		error
	);

	Check(
		Run(engine,
			"vangers.diagnostics.counter('kills'); "
			"vangers.diagnostics.counter('kills', 2); "
			"vangers.diagnostics.metric('armor', 42); "
			"local snap = vangers.diagnostics.snapshot(); "
			"assert(snap.counters.kills == 3, 'counter') "
			"assert(snap.metrics.armor == 42, 'metric')",
			"counters and metrics",
			&error),
		"counters and metrics",
		error
	);
	Check(
		Run(engine,
			"vangers.diagnostics.reset(); "
			"assert(#vangers.diagnostics.report() == 0, 'reset profiles') "
			"assert(next(vangers.diagnostics.counters) == nil, 'reset counters') "
			"assert(next(vangers.diagnostics.metrics) == nil, 'reset metrics')",
			"reset diagnostics",
			&error),
		"reset diagnostics",
		error
	);
	Check(
		Run(engine,
			"vangers.diagnostics.trace('diagnostics test', 1); "
			"assert(vangers.diagnostics.console('return 2 + 3') == 5, 'console value'); "
			"local ok = pcall(vangers.diagnostics.console, 'error(\"console failure\")'); "
			"assert(not ok, 'console error must propagate')",
			"trace and console",
			&error),
		"trace and console do not fail",
		error
	);

	std::vector<std::string> warning_lines;
	engine.SetLogCallback(
		[&](std::string_view line) { warning_lines.emplace_back(line); }
	);
	Check(
		Run(engine,
			"assert(vangers.deprecated('old_shop', 'vangers.world.shop')) "
			"assert(not vangers.deprecated('old_shop', 'vangers.world.shop')) "
			"assert(vangers.diagnostics.deprecations.old_shop == 'vangers.world.shop') "
			"assert(vangers.deprecated('old_fx')) "
			"assert(not vangers.deprecated('old_fx')) "
			"assert(vangers.diagnostics.deprecations.old_fx == true) "
			"vangers.diagnostics.reset() "
			"assert(next(vangers.diagnostics.deprecations) == nil)",
			"deprecation policy",
			&error),
		"deprecation policy",
		error
	);
	Check(
		warning_lines.size() == 2,
		"deprecation logs once per name",
		std::to_string(warning_lines.size())
	);
	if (warning_lines.size() == 2) {
		Check(
			warning_lines[0] == "[deprecated]\told_shop\tuse\tvangers.world.shop",
			"deprecation warning includes replacement",
			warning_lines[0]
		);
		Check(
			warning_lines[1] == "[deprecated]\told_fx",
			"deprecation warning without replacement",
			warning_lines[1]
		);
	}
	engine.SetLogCallback({});

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
