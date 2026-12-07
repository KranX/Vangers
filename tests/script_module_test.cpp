#include "script/script_engine.h"
#include "script/script_host.h"

#include <algorithm>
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

bool Run(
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

bool HasModule(
	const vangers::script::ScriptHost &host,
	const std::string &name
) {
	const std::vector<std::string> &modules = host.LoadedModules();
	return std::find(modules.begin(), modules.end(), name) != modules.end();
}

} // namespace

int main() {
	using namespace vangers::script;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);

	ScriptHost host(engine, TEST_MODULE_DIR);
	Check(host.InstallRequire(&error), "install require", error);
	Check(
		Run(
			engine,
			"assert(type(vangers.require) == 'function', 'require api')",
			"require api",
			&error
		),
		"require is installed",
		error
	);

	// Each module runs in its own environment. Writes stay local unless they
	// target the shared `vangers` table, and the chunk result is the require
	// value.
	Check(
		Run(
			engine,
			"vangers.module_trace = ''; "
			"local root = vangers.require('root'); "
			"assert(vangers.module_trace == 'root;dep;', vangers.module_trace); "
			"assert(type(root) == 'table' and root.name == 'root', 'module value'); "
			"assert(root.local_value == 'root-local', 'module state'); "
			"assert(root_only == nil, 'module global leaked to host'); "
			"assert(dep_only == nil, 'dependency global leaked to host')",
			"require root",
			&error
		),
		"require root module is isolated",
		error
	);

	Check(
		Run(
			engine,
			"local first = vangers.require('root'); "
			"local second = vangers.require('root'); "
			"assert(first == second, 'module value must be cached'); "
			"assert(vangers.module_trace == 'root;dep;', 'require must be cached')",
			"require cache",
			&error
		),
		"require is cached",
		error
	);

	Check(
		Run(
			engine,
			"local ok, err = pcall(vangers.require, 'missing_module'); "
			"assert(not ok, 'missing module must fail'); "
			"assert(tostring(err):find('missing_module') ~= nil, tostring(err))",
			"require missing",
			&error
		),
		"missing module fails",
		error
	);

	Check(
		Run(
			engine,
			"vangers.module_trace = ''; "
			"local ok, err = pcall(vangers.require, 'cycle_a'); "
			"assert(not ok, 'cycle must fail'); "
			"assert(tostring(err):find('module cycle') ~= nil, tostring(err))",
			"require cycle",
			&error
		),
		"module cycle is reported",
		error
	);

	// Manifest: dependency order wins over file order, and the second load is
	// a no-op because modules are cached.
	Check(
		Run(engine, "vangers.module_trace = ''", "reset manifest order", &error),
		"reset manifest order",
		error
	);
	Check(host.LoadManifest("manifest.txt", &error), "load manifest", error);
	Check(
		Run(
			engine,
			"assert(vangers.module_trace == 'manifest_dep;manifest_root;', "
			"vangers.module_trace)",
			"manifest order",
			&error
		),
		"manifest loads dependencies first",
		error
	);
	Check(
		host.LoadManifest("manifest.txt", &error),
		"reload manifest is cached",
		error
	);
	Check(
		Run(
			engine,
			"assert(vangers.module_trace == 'manifest_dep;manifest_root;', "
			"'manifest reload must be cached')",
			"manifest reload order",
			&error
		),
		"manifest reload does not re-execute",
		error
	);

	const std::vector<std::string> &modules = host.LoadedModules();
	Check(
		std::find(modules.begin(), modules.end(), "manifest_dep") != modules.end(),
		"manifest dep registered"
	);
	Check(
		std::find(modules.begin(), modules.end(), "manifest_root") != modules.end(),
		"manifest root registered"
	);
	Check(
		std::find(modules.begin(), modules.end(), "manifest_dep") <
			std::find(modules.begin(), modules.end(), "manifest_root"),
		"manifest dep loaded before root"
	);

	Check(!host.LoadManifest("manifest_missing.txt", &error), "missing dependency fails");
	Check(
		error.find("unknown dependency") != std::string::npos,
		"missing dependency message",
		error
	);

	Check(!host.LoadManifest("manifest_cycle.txt", &error), "manifest cycle fails");
	Check(
		error.find("module cycle") != std::string::npos,
		"manifest cycle message",
		error
	);

	Check(!host.LoadManifest("manifest_absent.txt", &error), "absent manifest fails");
	Check(
		error.find("cannot open manifest") != std::string::npos,
		"absent manifest message",
		error
	);

	Check(host.LoadManifest("manifest_api.txt", &error), "compatible API manifest", error);
	Check(!host.LoadManifest("manifest_api_bad.txt", &error), "newer API manifest fails");
	Check(
		error.find("requires API 2") != std::string::npos,
		"newer API manifest message",
		error
	);

	error.clear();
	Check(!host.RequireModule("broken", &error), "broken module fails");
	Check(!error.empty(), "broken module error", error);
	const std::string first_broken_error = error;
	error.clear();
	Check(!host.RequireModule("broken", &error), "broken module stays failed");
	Check(error == first_broken_error, "broken module error is cached");
	Check(
		host.FailedModules().count("broken") == 1,
		"failed module registry"
	);
	Check(host.EnableModule("broken", &error), "enable broken module", error);
	Check(host.FailedModules().count("broken") == 0, "failure mark cleared");
	Check(!host.RequireModule("broken", &error), "broken module retry fails");
	Check(host.FailedModules().count("broken") == 1, "retry failure is cached");

	Check(host.RequireModule("disable_me", &error), "load disable_me", error);
	Check(
		Run(
			engine,
			"local module = vangers.require('disable_me'); "
			"assert(module.count == 1, 'fresh module state')",
			"disable_me value",
			&error
		),
		"loaded module exposes its value",
		error
	);
	Check(host.DisableModule("disable_me", &error), "disable loaded module", error);
	Check(!HasModule(host, "disable_me"), "disabled module leaves the registry");
	error.clear();
	Check(!host.RequireModule("disable_me", &error), "disabled module is rejected");
	Check(
		error.find("disabled") != std::string::npos,
		"disabled module message",
		error
	);
	Check(host.EnableModule("disable_me", &error), "enable module", error);
	Check(host.RequireModule("disable_me", &error), "module loads after enable", error);
	Check(
		Run(
			engine,
			"local module = vangers.require('disable_me'); "
			"assert(module.count == 1, 'module must start from a fresh environment')",
			"disable_me reload value",
			&error
		),
		"re-enabled module has a fresh environment",
		error
	);

	// Safe disable removes only the target module's callbacks and timers.
	Check(host.RequireModule("runtime_a", &error), "load runtime_a", error);
	Check(host.RequireModule("runtime_b", &error), "load runtime_b", error);
	Check(engine.Emit("module_ping", 0, &error), "emit module ping", error);
	Check(engine.UpdateTimers(5, &error), "run module timers", error);
	Check(
		Run(
			engine,
			"local probe = vangers.module_probe; "
			"assert(probe.runtime_a_events == 1 and probe.runtime_b_events == 1, "
			"'event counters'); "
			"assert(probe.runtime_a_timers == 1 and probe.runtime_b_timers == 1, "
			"'timer counters')",
			"runtime module counters",
			&error
		),
		"both modules run",
		error
	);

	Check(host.DisableModule("runtime_a", &error), "disable loaded runtime module", error);
	Check(!HasModule(host, "runtime_a"), "runtime module removed from registry");
	Check(engine.Emit("module_ping", 5, &error), "emit after disable", error);
	Check(engine.UpdateTimers(10, &error), "tick after disable", error);
	Check(
		Run(
			engine,
			"local probe = vangers.module_probe; "
			"assert(probe.runtime_a_events == 1, 'disabled event callback ran'); "
			"assert(probe.runtime_a_timers == 1, 'disabled timer ran'); "
			"assert(probe.runtime_b_events == 2, 'other module event stopped'); "
			"assert(probe.runtime_b_timers == 2, 'other module timer stopped')",
			"disabled module counters",
			&error
		),
		"disable isolates the failing module",
		error
	);
	error.clear();
	Check(!host.RequireModule("runtime_a", &error), "disabled runtime module rejected");
	Check(host.EnableModule("runtime_a", &error), "re-enable runtime module", error);
	Check(host.RequireModule("runtime_a", &error), "runtime module reloads", error);
	Check(engine.Emit("module_ping", 10, &error), "emit after re-enable", error);
	Check(engine.UpdateTimers(15, &error), "tick after re-enable", error);
	Check(
		Run(
			engine,
			"local probe = vangers.module_probe; "
			"assert(probe.runtime_a_events == 1, 'fresh event counter'); "
			"assert(probe.runtime_a_timers == 1, 'fresh timer counter'); "
			"assert(probe.runtime_b_events == 3, 'healthy module event'); "
			"assert(probe.runtime_b_timers == 3, 'healthy module timer')",
			"re-enabled module counters",
			&error
		),
		"re-enabled module joins without duplicating others",
		error
	);
	Check(host.RequireModule("runtime_b", &error), "healthy module stays cached", error);

	// A chunk that registers callbacks and then fails must not leave them
	// behind, otherwise a broken mod would keep firing after being disabled.
	error.clear();
	Check(
		!host.RequireModule("partial_failure", &error),
		"partially loaded module fails"
	);
	Check(
		host.FailedModules().count("partial_failure") == 1,
		"partial failure is cached"
	);
	error.clear();
	Check(
		engine.Emit("partial_ping", 15, &error),
		"failed module subscription removed",
		error
	);
	Check(
		engine.UpdateTimers(20, &error),
		"failed module timer removed",
		error
	);

	Check(host.ReloadAll(&error), "reload all modules", error);
	Check(engine.Emit("module_ping", 20, &error), "emit after reload", error);
	Check(
		Run(
			engine,
			"local probe = vangers.module_probe; "
			"assert(probe.runtime_a_events == 1 and probe.runtime_b_events == 1, "
			"'reload must not duplicate callbacks')",
			"reload counters",
			&error
		),
		"reload keeps module isolation",
		error
	);

	// TOML mod directory: manifests are validated before anything executes,
	// enabled mods load in dependency order and disabled mods are skipped.
	Check(host.LoadMods("mods_valid", &error), "load mod directory", error);
	Check(host.Mods().size() == 3, "mod manifest count");
	Check(HasModule(host, "good"), "enabled mod loaded");
	Check(HasModule(host, "dependent"), "dependent mod loaded");
	Check(!HasModule(host, "disabled"), "disabled mod skipped");
	Check(
		Run(
			engine,
			"assert(vangers.mod_probe.good == 1, 'good mod probe'); "
			"assert(vangers.mod_probe.dependent == 1, 'dependent mod probe'); "
			"local mod = vangers.require('good'); "
			"assert(type(mod) == 'table' and mod.name == 'good', 'mod value')",
			"mod probes",
			&error
		),
		"mods load once with dependency values",
		error
	);
	error.clear();
	Check(!host.LoadMods("mods_valid", &error), "duplicate mod directory fails");
	Check(
		error.find("duplicate mod") != std::string::npos,
		"duplicate mod message",
		error
	);

	Check(!host.LoadMods("mods_future", &error), "future API mod fails");
	Check(
		error.find("requires API 99") != std::string::npos,
		"future API mod message",
		error
	);
	Check(!host.LoadMods("mods_missing", &error), "missing entry mod fails");
	Check(
		error.find("missing entry") != std::string::npos,
		"missing entry message",
		error
	);
	Check(!host.LoadMods("mods_traversal", &error), "traversal mod fails");
	Check(
		error.find("escape") != std::string::npos,
		"traversal mod message",
		error
	);
	Check(!host.LoadMods("mods_cycle", &error), "mod dependency cycle fails");
	Check(
		error.find("dependency cycle") != std::string::npos,
		"mod cycle message",
		error
	);
	Check(!host.LoadMods("mods_absent", &error), "absent mod directory fails");

	// A runtime module error is cached but does not stop healthy mods.
	{
		ScriptEngine broken_engine;
		Check(broken_engine.Initialize(&error), "initialize broken mod engine", error);
		ScriptHost broken_host(broken_engine, TEST_MODULE_DIR);
		error.clear();
		Check(!broken_host.LoadMods("mods_broken", &error), "broken mod directory fails");
		Check(
			broken_host.FailedModules().count("broken") == 1,
			"broken mod is cached"
		);
		Check(HasModule(broken_host, "good"), "broken mod does not block healthy mod");
		Check(
			broken_engine.LoadString(
				"assert(vangers.mod_probe.broken_dir_good == 1, 'healthy mod probe')",
				"broken dir probe",
				&error
			),
			"healthy mod ran",
			error
		);
		broken_engine.Shutdown();
	}

	// Optional trust policy: enabled mods must opt in with `trusted = true`.
	{
		ScriptEngine trust_engine;
		Check(trust_engine.Initialize(&error), "initialize trust engine", error);
		ScriptHost trust_host(trust_engine, TEST_MODULE_DIR);
		trust_host.SetRequireTrustedMods(true);
		Check(trust_host.RequireTrustedMods(), "trust policy enabled");
		error.clear();
		Check(!trust_host.LoadMods("mods_untrusted", &error), "untrusted mod rejected");
		Check(
			error.find("not trusted") != std::string::npos,
			"untrusted mod message",
			error
		);
		Check(trust_host.LoadMods("mods_trusted", &error), "trusted mod loads", error);
		Check(trust_host.Mods().size() == 1, "trusted mod registered");
		Check(trust_host.Mods()[0].trusted, "trusted flag recorded");
		trust_engine.Shutdown();
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
