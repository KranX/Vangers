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

	Check(
		Run(engine, "vangers.require('root')", "require root", &error),
		"require root module",
		error
	);
	Check(
		Run(
			engine,
			"assert(module_order == 'root;dep;', module_order)",
			"require order",
			&error
		),
		"root loads before its dependency",
		error
	);

	Check(
		Run(
			engine,
			"local before = module_order; vangers.require('root'); "
			"assert(module_order == before, 'require cache')",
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
			"module_order = ''; "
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
		Run(engine, "module_order = ''", "reset manifest order", &error),
		"reset manifest order",
		error
	);
	Check(host.LoadManifest("manifest.txt", &error), "load manifest", error);
	Check(
		Run(
			engine,
			"assert(module_order == 'manifest_dep;manifest_root;', module_order)",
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
		Run(engine, "assert(module_order == 'manifest_dep;manifest_root;', module_order)",
			"manifest reload order",
			&error),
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

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
