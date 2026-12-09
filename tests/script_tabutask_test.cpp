#include "script/live_session.h"
#include "script/script_engine.h"
#include "script/script_host.h"
#include "script/tabutask_host.h"
#include "core/tabutask_names.h"

#include <iostream>
#include <string>
#include <vector>

extern "C" {
#include <lua.h>
}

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

bool RegisterFunction(
	vangers::script::ScriptEngine &engine,
	vangers::script::TabutaskHost &host,
	vangers::script::TabutaskEventType event,
	const char *work,
	const char *function,
	std::string *error
) {
	lua_State *L = engine.LuaState();
	if (L == nullptr) {
		return false;
	}
	lua_getglobal(L, function);
	return host.Register(event, work, L, error);
}

bool RegisterCondition(
	vangers::script::ScriptEngine &engine,
	vangers::script::TabutaskHost &host,
	const char *work,
	const char *function,
	std::string *error
) {
	lua_State *L = engine.LuaState();
	if (L == nullptr) {
		return false;
	}
	lua_getglobal(L, function);
	return host.RegisterCondition(work, L, error);
}

vangers::script::TabutaskState MakeTask(int id, const char *work) {
	vangers::script::TabutaskState task;
	task.id = id;
	task.work = work;
	const std::string prefix = "base:tabutask/";
	if (task.work.rfind(prefix, 0) == 0) {
		task.work_name = task.work.substr(prefix.size());
	}
	task.target = "escave";
	task.target_id = 1;
	task.status = 1;
	task.cycle = 3;
	task.luck = 5;
	task.world = 0;
	task.real_counts = {0};
	task.required_counts = {2};
	return task;
}

} // namespace

int main() {
	using namespace vangers::script;

	Check(
		std::string(vangers::core::TabutaskWorkName(3)) == "deliver",
		"base work name lookup"
	);
	Check(vangers::core::TabutaskWorkId("deliver") == 3, "base work id lookup");
	Check(
		std::string(vangers::core::TabutaskTargetName(13)) == "vangers",
		"base target name lookup"
	);
	Check(vangers::core::TabutaskTargetId("shield") == 17, "base target id lookup");

	std::string error;
	ScriptEngine engine;
	Check(engine.Initialize(&error), "initialize engine", error);
	ScriptHost script_host(engine, TEST_SCRIPTS_DIR);
	TabutaskHost host(engine);

	Check(
		engine.LoadString(
			"tabutask_log = {}\n"
			"function on_activate(task)\n"
			"  tabutask_log[#tabutask_log + 1] = 'activate:' .. task.id .. ':' ..\n"
			"    task.work .. ':' .. task.target .. ':' .. task.status .. ':' ..\n"
			"    task.cycle .. ':' .. task.luck .. ':' .. tostring(task.resolution)\n"
			"end\n"
			"function on_resolve(task)\n"
			"  tabutask_log[#tabutask_log + 1] = 'resolve:' .. task.id .. ':' ..\n"
			"    tostring(task.resolution) .. ':' .. task.resolution_value\n"
			"end\n"
			"function on_resolve_error(task) error('hook boom') end\n"
			"function condition_true(task) return task.real[1] >= task.required[1] end\n"
			"function condition_false(task) return false end\n"
			"function condition_nil(task) return nil end\n"
			"function condition_error(task) error('condition boom') end\n"
			"function condition_loop(task) while true do end end\n"
			"function condition_nonbool(task) return 'yes' end\n",
			"tabutask hooks",
			&error
		),
		"load tabutask hooks",
		error
	);

	error.clear();
	Check(
		!RegisterFunction(
			engine,
			host,
			TabutaskEventType::Activate,
			"base:tabutask/missing",
			"on_activate",
			&error
		),
		"unknown work is rejected"
	);
	Check(
		error.find("unknown tabutask work") != std::string::npos,
		"unknown work error",
		error
	);

	error.clear();
	Check(
		!RegisterCondition(engine, host, "kill", "missing_function", &error),
		"missing Lua function is rejected"
	);

	Check(
		RegisterFunction(
			engine,
			host,
			TabutaskEventType::Activate,
			"base:tabutask/kill",
			"on_activate",
			&error
		),
		"register activate hook",
		error
	);
	Check(
		RegisterFunction(
			engine,
			host,
			TabutaskEventType::Resolve,
			"base:tabutask/kill",
			"on_resolve",
			&error
		),
		"register resolve hook",
		error
	);
	Check(host.HandlerCount() == 2, "handler count");

	TabutaskState kill = MakeTask(3, "base:tabutask/kill");
	TabutaskEvent activate;
	activate.type = TabutaskEventType::Activate;
	activate.task = kill;
	Check(host.Notify(activate, &error), "activate notification", error);

	TabutaskEvent resolve;
	resolve.type = TabutaskEventType::Resolve;
	resolve.task = kill;
	resolve.resolution = 1;
	Check(host.Notify(resolve, &error), "resolve notification", error);

	Check(
		engine.LoadString(
			"assert(#tabutask_log == 2, 'log length ' .. #tabutask_log)\n"
			"assert(tabutask_log[1] ==\n"
			"  'activate:3:base:tabutask/kill:escave:1:3:5:nil', tabutask_log[1])\n"
			"assert(tabutask_log[2] == 'resolve:3:good:1', tabutask_log[2])\n",
			"tabutask log",
			&error
		),
		"notifications receive the context",
		error
	);

	// Handler errors do not stop later handlers.
	Check(
		RegisterFunction(
			engine,
			host,
			TabutaskEventType::Resolve,
			"base:tabutask/kill",
			"on_resolve_error",
			&error
		),
		"register failing resolve hook",
		error
	);
	error.clear();
	Check(!host.Notify(resolve, &error), "failing resolve hook is reported");
	Check(error.find("hook boom") != std::string::npos, "resolve hook error", error);
	Check(
		engine.LoadString(
			"assert(tabutask_log[#tabutask_log] == 'resolve:3:good:1', "
			"tabutask_log[#tabutask_log])",
			"resolve after error",
			&error
		),
		"later resolve handler still runs",
		error
	);

	// Conditions: true completes, errors are isolated, non-booleans are
	// rejected and the per-tick call cap is enforced.
	Check(
		RegisterCondition(engine, host, "base:tabutask/deliver", "condition_true", &error),
		"register true condition",
		error
	);
	TabutaskState deliver = MakeTask(7, "base:tabutask/deliver");
	deliver.real_counts = {4};
	std::vector<int> complete;
	Check(
		host.EvaluateConditions({deliver}, &complete, &error),
		"evaluate true condition",
		error
	);
	Check(
		complete.size() == 1 && complete[0] == 7,
		"condition completes the task"
	);

	complete.clear();
	Check(
		host.EvaluateConditions({kill}, &complete, &error),
		"unmatched condition is skipped",
		error
	);
	Check(complete.empty(), "unmatched task is not completed");

	host.Clear();
	Check(host.HandlerCount() == 0 && host.ConditionCount() == 0, "clear handlers");

	Check(
		RegisterCondition(engine, host, "deliver", "condition_error", &error),
		"register failing condition",
		error
	);
	Check(
		RegisterCondition(engine, host, "deliver", "condition_nil", &error),
		"register nil condition",
		error
	);
	complete.clear();
	error.clear();
	Check(
		!host.EvaluateConditions({deliver}, &complete, &error),
		"failing condition is reported"
	);
	Check(
		error.find("condition boom") != std::string::npos,
		"condition error text",
		error
	);
	Check(complete.empty(), "failing condition does not complete");

	host.Clear();
	Check(
		RegisterCondition(engine, host, "deliver", "condition_nonbool", &error),
		"register non-boolean condition",
		error
	);
	complete.clear();
	error.clear();
	Check(
		!host.EvaluateConditions({deliver}, &complete, &error),
		"non-boolean condition is reported"
	);
	Check(
		error.find("must return a boolean") != std::string::npos,
		"non-boolean condition error",
		error
	);

	host.Clear();
	Check(
		RegisterCondition(engine, host, "deliver", "condition_loop", &error),
		"register looping condition",
		error
	);
	complete.clear();
	error.clear();
	Check(
		!host.EvaluateConditions({deliver}, &complete, &error),
		"runaway condition is stopped"
	);
	Check(
		error.find("instruction budget") != std::string::npos,
		"runaway condition budget error",
		error
	);

	host.Clear();
	for (int index = 0; index < 40; ++index) {
		Check(
			RegisterCondition(engine, host, "deliver", "condition_false", &error),
			"register bounded condition",
			error
		);
	}
	complete.clear();
	Check(
		host.EvaluateConditions({deliver}, &complete, &error),
		"evaluate bounded conditions",
		error
	);
	Check(complete.empty(), "bounded conditions do not complete");
	Check(host.DroppedConditionCalls() == 8, "condition call cap");

	engine.Shutdown();

	{
		LiveScriptSession base_session(TEST_SCRIPTS_DIR, "");
		Check(base_session.Initialize(&error), "initialize ext-off session", error);
		error.clear();
		Check(
			!base_session.Engine().LoadString(
				"vangers.tabutask.on('activate', 'base:tabutask/kill', function() end)",
				"ext off tabutask hook",
				&error
			),
			"ext off rejects tabutask hooks"
		);
		Check(
			error.find("--ext-types=on") != std::string::npos,
			"ext off hook error",
			error
		);
		base_session.Shutdown();
	}

	// Live session: registration through the Lua API, active snapshots,
	// condition completions, event dispatch and reload cleanup.
	LiveScriptSession session(TEST_SCRIPTS_DIR, "");
	session.SetExtTypesEnabled(true);
	Check(session.Initialize(&error), "initialize live session", error);
	Check(
		session.Engine().LoadString(
			"tabutask_seen = 0\n"
			"tabutask_log = {}\n"
			"vangers.tabutask.on('resolve', 'base:tabutask/kill', function(task)\n"
			"  tabutask_seen = tabutask_seen + task.resolution_value\n"
			"  tabutask_log[#tabutask_log + 1] = task.work .. ':' ..\n"
			"    tostring(task.resolution)\n"
			"end)\n"
			"vangers.tabutask.condition('base:tabutask/deliver', function(task)\n"
			"  return task.real[1] >= task.required[1]\n"
			"end)\n"
			"function tabutask_probe()\n"
			"  local list = vangers.tabutask.active()\n"
			"  return #list, list[1] and list[1].work or '',\n"
			"    list[1] and list[1].target or ''\n"
			"end\n",
			"live tabutask hooks",
			&error
		),
		"register live tabutask hooks",
		error
	);
	Check(session.TabutaskHandlerCount() == 1, "live hook count");
	Check(session.TabutaskConditionCount() == 1, "live condition count");
	Check(session.TabutaskHooksActive(), "live hooks active");

	session.SetTabutasks({deliver});
	Check(session.Tick(1, &error), "live tabutask tick", error);
	Check(
		session.CompletedTabutasks().size() == 1 &&
			session.CompletedTabutasks()[0] == 7,
		"live condition completion"
	);
	Check(
		session.Engine().LoadString(
			"local count, work, target = tabutask_probe()\n"
			"assert(count == 1, count)\n"
			"assert(work == 'base:tabutask/deliver', work)\n"
			"assert(target == 'escave', target)\n",
			"live tabutask snapshot",
			&error
		),
		"active snapshot is exposed",
		error
	);

	TabutaskEvent live_event;
	live_event.type = TabutaskEventType::Resolve;
	live_event.task = kill;
	live_event.resolution = 1;
	Check(
		session.DispatchTabutaskEvents({live_event}, &error),
		"dispatch live tabutask event",
		error
	);
	double seen = 0;
	Check(
		session.Engine().EvaluateNumber("tabutask_seen", &seen, &error) && seen == 1,
		"live resolve handler ran"
	);

	// Shadow mode never returns completions.
	session.SetCommandApplicationEnabled(false);
	session.SetTabutasks({deliver});
	Check(session.Tick(2, &error), "shadow tabutask tick", error);
	Check(
		session.CompletedTabutasks().empty(),
		"shadow mode suppresses completions"
	);
	session.SetCommandApplicationEnabled(true);

	Check(
		session.Engine().LoadString(
			"local ok = pcall(function()\n"
			"  vangers.tabutask.on('bogus', 'base:tabutask/kill', function() end)\n"
			"end)\n"
			"assert(not ok, 'unknown event must fail')\n"
			"local ok2 = pcall(function()\n"
			"  vangers.tabutask.condition('base:tabutask/missing', function() end)\n"
			"end)\n"
			"assert(not ok2, 'unknown work must fail')\n",
			"live tabutask validation",
			&error
		),
		"live tabutask API validates names",
		error
	);

	// Hot reload clears registered hooks until the source modules register
	// again.
	session.RequestReload();
	Check(session.Tick(3, &error), "reload tabutask tick", error);
	Check(session.TabutaskHandlerCount() == 0, "reload clears hooks");
	Check(session.TabutaskConditionCount() == 0, "reload clears conditions");

	session.Shutdown();

	return failures == 0 ? 0 : 1;
}
