#include "network_mod_manifest.h"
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

bool HasModule(const vangers::script::ScriptHost &host, const std::string &name) {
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
		Run(engine,
			"assert(type(vangers.api.require) == 'function', 'require api')",
			"require api",
			&error),
		"require is installed",
		error
	);

	// Each module runs in its own environment. Writes stay local unless they
	// target the shared `vangers` table, and the chunk result is the require
	// value.
	Check(
		Run(engine,
			"vangers.module_trace = ''; "
			"local root = vangers.api.require('root'); "
			"assert(vangers.module_trace == 'root;dep;', vangers.module_trace); "
			"assert(type(root) == 'table' and root.name == 'root', 'module value'); "
			"assert(root.local_value == 'root-local', 'module state'); "
			"assert(root_only == nil, 'module global leaked to host'); "
			"assert(dep_only == nil, 'dependency global leaked to host')",
			"require root",
			&error),
		"require root module is isolated",
		error
	);

	Check(
		Run(engine,
			"local first = vangers.api.require('root'); "
			"local second = vangers.api.require('root'); "
			"assert(first == second, 'module value must be cached'); "
			"assert(vangers.module_trace == 'root;dep;', 'require must be cached')",
			"require cache",
			&error),
		"require is cached",
		error
	);

	Check(
		Run(engine,
			"local ok, err = pcall(vangers.api.require, 'missing_module'); "
			"assert(not ok, 'missing module must fail'); "
			"assert(tostring(err):find('missing_module') ~= nil, tostring(err))",
			"require missing",
			&error),
		"missing module fails",
		error
	);

	Check(
		Run(engine,
			"vangers.module_trace = ''; "
			"local ok, err = pcall(vangers.api.require, 'cycle_a'); "
			"assert(not ok, 'cycle must fail'); "
			"assert(tostring(err):find('module cycle') ~= nil, tostring(err))",
			"require cycle",
			&error),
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
		Run(engine,
			"assert(vangers.module_trace == 'manifest_dep;manifest_root;', "
			"vangers.module_trace)",
			"manifest order",
			&error),
		"manifest loads dependencies first",
		error
	);
	Check(host.LoadManifest("manifest.txt", &error), "reload manifest is cached", error);
	Check(
		Run(engine,
			"assert(vangers.module_trace == 'manifest_dep;manifest_root;', "
			"'manifest reload must be cached')",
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
		error.find("unknown dependency") != std::string::npos, "missing dependency message", error
	);

	Check(!host.LoadManifest("manifest_cycle.txt", &error), "manifest cycle fails");
	Check(error.find("module cycle") != std::string::npos, "manifest cycle message", error);

	Check(!host.LoadManifest("manifest_absent.txt", &error), "absent manifest fails");
	Check(
		error.find("cannot open manifest") != std::string::npos, "absent manifest message", error
	);

	Check(host.LoadManifest("manifest_api.txt", &error), "compatible API manifest", error);
	Check(!host.LoadManifest("manifest_api_bad.txt", &error), "newer API manifest fails");
	Check(error.find("requires API 3") != std::string::npos, "newer API manifest message", error);

	error.clear();
	Check(!host.RequireModule("broken", &error), "broken module fails");
	Check(!error.empty(), "broken module error", error);
	const std::string first_broken_error = error;
	error.clear();
	Check(!host.RequireModule("broken", &error), "broken module stays failed");
	Check(error == first_broken_error, "broken module error is cached");
	Check(host.FailedModules().count("broken") == 1, "failed module registry");
	Check(host.EnableModule("broken", &error), "enable broken module", error);
	Check(host.FailedModules().count("broken") == 0, "failure mark cleared");
	Check(!host.RequireModule("broken", &error), "broken module retry fails");
	Check(host.FailedModules().count("broken") == 1, "retry failure is cached");

	Check(host.RequireModule("disable_me", &error), "load disable_me", error);
	Check(
		Run(engine,
			"local module = vangers.api.require('disable_me'); "
			"assert(module.count == 1, 'fresh module state')",
			"disable_me value",
			&error),
		"loaded module exposes its value",
		error
	);
	Check(host.DisableModule("disable_me", &error), "disable loaded module", error);
	Check(!HasModule(host, "disable_me"), "disabled module leaves the registry");
	error.clear();
	Check(!host.RequireModule("disable_me", &error), "disabled module is rejected");
	Check(error.find("disabled") != std::string::npos, "disabled module message", error);
	Check(host.EnableModule("disable_me", &error), "enable module", error);
	Check(host.RequireModule("disable_me", &error), "module loads after enable", error);
	Check(
		Run(engine,
			"local module = vangers.api.require('disable_me'); "
			"assert(module.count == 1, 'module must start from a fresh environment')",
			"disable_me reload value",
			&error),
		"re-enabled module has a fresh environment",
		error
	);

	// Safe disable removes only the target module's callbacks and timers.
	Check(host.RequireModule("runtime_a", &error), "load runtime_a", error);
	Check(host.RequireModule("runtime_b", &error), "load runtime_b", error);
	Check(engine.Emit("module_ping", 0, &error), "emit module ping", error);
	Check(engine.UpdateTimers(5, &error), "run module timers", error);
	Check(
		Run(engine,
			"local probe = vangers.module_probe; "
			"assert(probe.runtime_a_events == 1 and probe.runtime_b_events == 1, "
			"'event counters'); "
			"assert(probe.runtime_a_timers == 1 and probe.runtime_b_timers == 1, "
			"'timer counters')",
			"runtime module counters",
			&error),
		"both modules run",
		error
	);

	Check(host.DisableModule("runtime_a", &error), "disable loaded runtime module", error);
	Check(!HasModule(host, "runtime_a"), "runtime module removed from registry");
	Check(engine.Emit("module_ping", 5, &error), "emit after disable", error);
	Check(engine.UpdateTimers(10, &error), "tick after disable", error);
	Check(
		Run(engine,
			"local probe = vangers.module_probe; "
			"assert(probe.runtime_a_events == 1, 'disabled event callback ran'); "
			"assert(probe.runtime_a_timers == 1, 'disabled timer ran'); "
			"assert(probe.runtime_b_events == 2, 'other module event stopped'); "
			"assert(probe.runtime_b_timers == 2, 'other module timer stopped')",
			"disabled module counters",
			&error),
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
		Run(engine,
			"local probe = vangers.module_probe; "
			"assert(probe.runtime_a_events == 1, 'fresh event counter'); "
			"assert(probe.runtime_a_timers == 1, 'fresh timer counter'); "
			"assert(probe.runtime_b_events == 3, 'healthy module event'); "
			"assert(probe.runtime_b_timers == 3, 'healthy module timer')",
			"re-enabled module counters",
			&error),
		"re-enabled module joins without duplicating others",
		error
	);
	Check(host.RequireModule("runtime_b", &error), "healthy module stays cached", error);

	// A chunk that registers callbacks and then fails must not leave them
	// behind, otherwise a broken mod would keep firing after being disabled.
	error.clear();
	Check(!host.RequireModule("partial_failure", &error), "partially loaded module fails");
	Check(host.FailedModules().count("partial_failure") == 1, "partial failure is cached");
	error.clear();
	Check(engine.Emit("partial_ping", 15, &error), "failed module subscription removed", error);
	Check(engine.UpdateTimers(20, &error), "failed module timer removed", error);

	Check(host.ReloadAll(&error), "reload all modules", error);
	Check(engine.Emit("module_ping", 20, &error), "emit after reload", error);
	Check(
		Run(engine,
			"local probe = vangers.module_probe; "
			"assert(probe.runtime_a_events == 1 and probe.runtime_b_events == 1, "
			"'reload must not duplicate callbacks')",
			"reload counters",
			&error),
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
		Run(engine,
			"assert(vangers.mod_probe.good == 1, 'good mod probe'); "
			"assert(vangers.mod_probe.dependent == 1, 'dependent mod probe'); "
			"local mod = vangers.api.require('good'); "
			"assert(type(mod) == 'table' and mod.name == 'good', 'mod value')",
			"mod probes",
			&error),
		"mods load once with dependency values",
		error
	);
	error.clear();
	Check(!host.LoadMods("mods_valid", &error), "duplicate mod directory fails");
	Check(error.find("duplicate mod") != std::string::npos, "duplicate mod message", error);

	Check(!host.LoadMods("mods_future", &error), "future API mod fails");
	Check(error.find("requires API 99") != std::string::npos, "future API mod message", error);
	Check(!host.LoadMods("mods_missing", &error), "missing entry mod fails");
	Check(error.find("missing entry") != std::string::npos, "missing entry message", error);
	Check(!host.LoadMods("mods_traversal", &error), "traversal mod fails");
	Check(error.find("escape") != std::string::npos, "traversal mod message", error);
	Check(!host.LoadMods("mods_cycle", &error), "mod dependency cycle fails");
	Check(error.find("dependency cycle") != std::string::npos, "mod cycle message", error);
	Check(!host.LoadMods("mods_absent", &error), "absent mod directory fails");

	// Schema 2 manifests use the target format: no `entry`, `main.lua` and
	// `content/` are discovered by convention, and dependencies carry version
	// constraints.
	{
		ScriptEngine schema2_engine;
		Check(schema2_engine.Initialize(&error), "initialize schema2 engine", error);
		ScriptHost schema2_host(schema2_engine, TEST_MODULE_DIR);
		error.clear();
		Check(schema2_host.LoadMods("mods_schema2", &error), "load schema2 mods", error);
		Check(schema2_host.Mods().size() == 3, "schema2 mod count");
		Check(schema2_host.Packages().size() == 3, "schema2 package count");
		Check(
			schema2_host.ManifestParseCount() == 3,
			"schema2 manifests are parsed once"
		);
		for (const ModPackage &package : schema2_host.Packages()) {
			Check(package.status == ModPackageStatus::Loaded, "schema2 package loaded");
			Check(package.info.schema == 2, "schema2 package schema");
			Check(!package.manifest.empty(), "schema2 package manifest path");
			Check(package.package_hash != 0, "schema2 package hash");
			Check(package.manifest_hash != 0, "schema2 manifest hash");
			Check(package.behavior_hash != 0, "schema2 behavior hash");
		}
		Check(HasModule(schema2_host, "alpha"), "schema2 main.lua loaded");
		Check(HasModule(schema2_host, "beta"), "schema2 dependency loaded");
		const auto alpha = std::find_if(
			schema2_host.Mods().begin(),
			schema2_host.Mods().end(),
			[](const ScriptModInfo &mod) { return mod.name == "alpha"; }
		);
		Check(alpha != schema2_host.Mods().end(), "schema2 alpha registered");
		if (alpha != schema2_host.Mods().end()) {
			Check(alpha->schema == 2, "schema2 alpha schema");
			Check(alpha->version == "1.0.0", "schema2 alpha version");
			Check(alpha->api_version == 2, "schema2 alpha api");
			Check(
				alpha->entry == "mods_schema2/alpha/main.lua",
				"schema2 alpha entry",
				alpha->entry
			);
			Check(!alpha->has_content, "schema2 alpha has no content");
			Check(
				std::find(alpha->requires.begin(), alpha->requires.end(), "net.objects") !=
					alpha->requires.end(),
				"schema2 alpha capability"
			);
		}
		const auto content_only = std::find_if(
			schema2_host.Mods().begin(),
			schema2_host.Mods().end(),
			[](const ScriptModInfo &mod) { return mod.name == "content_only"; }
		);
		Check(content_only != schema2_host.Mods().end(), "content-only mod registered");
		if (content_only != schema2_host.Mods().end()) {
			Check(content_only->entry.empty(), "content-only mod has no entry");
			Check(content_only->has_content, "content-only mod has content");
		}
		const auto alpha_package = std::find_if(
			schema2_host.Packages().begin(),
			schema2_host.Packages().end(),
			[](const ModPackage &package) { return package.info.name == "alpha"; }
		);
		Check(alpha_package != schema2_host.Packages().end(), "schema2 alpha package");
		if (alpha_package != schema2_host.Packages().end()) {
			Check(alpha_package->mod_schema.has_value(), "schema2 alpha compiled schema");
			Check(alpha_package->behavior.has_value(), "schema2 alpha behavior");
			Check(!alpha_package->chunk.empty(), "schema2 alpha chunk");
			Check(alpha_package->module == "alpha", "schema2 alpha module");
			if (alpha_package->mod_schema.has_value()) {
				Check(
					alpha_package->mod_schema->object_types.size() == 1,
					"schema2 alpha object count"
				);
			}
		}
		TypeRegistry schema_types;
		GameModeRegistry schema_modes;
		error.clear();
		Check(
			schema2_host.CompileModSchemas(&schema_types, &schema_modes, &error),
			"schema2 compiles into registries",
			error
		);
		Check(
			schema_types.Find(TypeCategory::Object, "alpha:object/marker") != nullptr,
			"schema2 object type registered"
		);
		const ModHashSet aggregate = schema2_host.AggregateHashes();
		Check(aggregate.manifest_hash != 0, "schema2 aggregate manifest hash");
		Check(aggregate.mod_schema_hash != 0, "schema2 aggregate schema hash");
		Check(aggregate.behavior_hash != 0, "schema2 aggregate behavior hash");

		vangers::network::NetworkModManifest wire_manifest;
		for (const ModPackage &package : schema2_host.Packages()) {
			if (package.status != ModPackageStatus::Loaded) {
				continue;
			}
			vangers::network::NetworkModEntry entry;
			entry.name = package.info.name;
			entry.version = package.info.version;
			entry.package_hash = package.package_hash;
			entry.flags = package.info.trusted ? 1 : 0;
			entry.requires = package.info.requires;
			for (const ModDependency &dependency : package.info.dependency_specs) {
				entry.dependencies.push_back(
					vangers::network::NetworkModDependency{
						dependency.name, dependency.op, dependency.version
					}
				);
			}
			wire_manifest.entries.push_back(std::move(entry));
		}
		vangers::network::FinalizeNetworkModManifest(&wire_manifest);
		Check(
			wire_manifest.hash == aggregate.manifest_hash,
			"network manifest hash matches aggregate manifest hash",
			std::to_string(wire_manifest.hash) + " != " +
				std::to_string(aggregate.manifest_hash)
		);
		Check(
			schema2_engine.LoadString(
				"assert(vangers.api.version == 2); "
				"assert(vangers.api.engine_version == '0.2.0'); "
				"assert(type(vangers.api.features) == 'table'); "
				"assert(vangers.api.features.net == true); "
				"assert(type(vangers.mods.alpha) == 'table'); "
				"assert(type(vangers.mods.alpha.init) == 'function'); "
				"assert(vangers.mods.alpha.vangers_hidden() == true); "
				"local ok = pcall(function() vangers.mods.alpha = {} end); "
				"assert(not ok, 'vangers.mods must be read-only')",
				"schema2 api and mods",
				&error
			),
			"schema2 publishes api and mods",
			error
		);
		Check(schema2_host.InstallRequire(&error), "schema2 install require", error);
		Check(
			schema2_engine.LoadString(
				"assert(type(vangers.api.require) == 'function')",
				"schema2 api require",
				&error
			),
			"schema2 api.require is installed",
			error
		);
		error.clear();
		Check(!schema2_host.LoadMods("mods_schema2", &error), "schema2 duplicate load fails");
		Check(error.find("duplicate mod") != std::string::npos, "schema2 duplicate message", error);
		schema2_engine.Shutdown();
	}

	{
		ScriptEngine ext_engine;
		Check(ext_engine.Initialize(&error), "initialize ext types engine", error);
		ScriptHost ext_host(ext_engine, TEST_MODULE_DIR);
		ext_host.SetExtTypesEnabled(false);
		error.clear();
		Check(!ext_host.LoadMods("mods_schema2", &error), "ext types disabled schema fails");
		Check(
			error.find("mod_schema_ext_objects_disabled") != std::string::npos,
			"ext types disabled message",
			error
		);
		error.clear();
		Check(
			ext_host.LoadMods("mods_schema2_content_only", &error),
			"content-only mod loads with ext types disabled",
			error
		);
		ext_engine.Shutdown();
	}

	{
		ScriptEngine conflict_engine;
		Check(conflict_engine.Initialize(&error), "initialize conflict engine", error);
		ScriptHost conflict_host(conflict_engine, TEST_MODULE_DIR);
		error.clear();
		Check(
			!conflict_host.LoadMods("mods_schema2_conflict", &error),
			"schema2 version conflict fails"
		);
		Check(
			error.find("manifest_version_conflict") != std::string::npos,
			"schema2 version conflict message",
			error
		);
		conflict_engine.Shutdown();
	}

	{
		ScriptEngine missing_engine;
		Check(missing_engine.Initialize(&error), "initialize missing dependency engine", error);
		ScriptHost missing_host(missing_engine, TEST_MODULE_DIR);
		error.clear();
		Check(
			!missing_host.LoadMods("mods_schema2_missing", &error),
			"schema2 missing dependency fails"
		);
		Check(
			error.find("manifest_dependency_missing") != std::string::npos,
			"schema2 missing dependency message",
			error
		);
		Check(!missing_host.Packages().empty(), "missing dependency keeps packages");
		for (const ModPackage &package : missing_host.Packages()) {
			Check(package.status == ModPackageStatus::Failed, "missing dependency package failed");
			Check(!package.errors.empty(), "missing dependency package error");
		}
		missing_engine.Shutdown();
	}

	{
		ScriptEngine cycle_engine;
		Check(cycle_engine.Initialize(&error), "initialize schema2 cycle engine", error);
		ScriptHost cycle_host(cycle_engine, TEST_MODULE_DIR);
		error.clear();
		Check(
			!cycle_host.LoadMods("mods_schema2_cycle", &error),
			"schema2 dependency cycle fails"
		);
		Check(
			error.find("manifest_dependency_cycle") != std::string::npos,
			"schema2 dependency cycle message",
			error
		);
		cycle_engine.Shutdown();
	}

	{
		ScriptEngine missing_manifest_engine;
		Check(
			missing_manifest_engine.Initialize(&error),
			"initialize missing manifest engine",
			error
		);
		ScriptHost missing_manifest_host(missing_manifest_engine, TEST_MODULE_DIR);
		missing_manifest_host.SetStrictManifests(true);
		error.clear();
		Check(
			!missing_manifest_host.LoadMods("mods_schema2_missing_manifest", &error),
			"strict mode rejects a missing manifest"
		);
		Check(
			error.find("manifest_missing") != std::string::npos,
			"missing manifest message",
			error
		);
		missing_manifest_engine.Shutdown();
	}

	{
		ScriptEngine dependency_failed_engine;
		Check(
			dependency_failed_engine.Initialize(&error),
			"initialize dependency failed engine",
			error
		);
		ScriptHost dependency_failed_host(dependency_failed_engine, TEST_MODULE_DIR);
		error.clear();
		Check(
			!dependency_failed_host.LoadMods("mods_schema2_dependency_failed", &error),
			"dependency load failure fails the load"
		);
		Check(
			error.find("manifest_dependency_failed") != std::string::npos,
			"dependency failed message",
			error
		);
		Check(
			error.find("alpha") != std::string::npos,
			"dependency failed names the failed dependency",
			error
		);
		dependency_failed_engine.Shutdown();
	}

	{
		ScriptEngine legacy_engine;
		Check(legacy_engine.Initialize(&error), "initialize legacy file engine", error);
		ScriptHost legacy_host(legacy_engine, TEST_MODULE_DIR);
		error.clear();
		Check(
			!legacy_host.LoadMods("mods_schema2_legacy", &error),
			"schema2 legacy TOML fails"
		);
		Check(
			error.find("manifest_legacy_mod_schema_file") != std::string::npos,
			"schema2 legacy TOML message",
			error
		);
		legacy_engine.Shutdown();
	}

	{
		ScriptEngine empty_engine;
		Check(empty_engine.Initialize(&error), "initialize empty mod engine", error);
		ScriptHost empty_host(empty_engine, TEST_MODULE_DIR);
		error.clear();
		Check(!empty_host.LoadMods("mods_schema2_empty", &error), "schema2 empty mod fails");
		Check(
			error.find("manifest_empty_mod") != std::string::npos,
			"schema2 empty mod message",
			error
		);
		empty_engine.Shutdown();
	}

	{
		ScriptEngine module_engine;
		Check(module_engine.Initialize(&error), "initialize bad module engine", error);
		ScriptHost module_host(module_engine, TEST_MODULE_DIR);
		error.clear();
		Check(
			!module_host.LoadMods("mods_schema2_bad_module", &error),
			"schema2 non-table main.lua fails"
		);
		Check(
			error.find("manifest_bad_module") != std::string::npos,
			"schema2 non-table main.lua message",
			error
		);
		module_engine.Shutdown();
	}

	{
		ScriptEngine capability_engine;
		Check(capability_engine.Initialize(&error), "initialize capability engine", error);
		ScriptHost capability_host(capability_engine, TEST_MODULE_DIR);
		error.clear();
		Check(
			!capability_host.LoadMods("mods_schema2_no_content_cap", &error),
			"schema2 content without capability fails"
		);
		Check(
			error.find("manifest_content_capability") != std::string::npos,
			"schema2 content capability message",
			error
		);
		capability_engine.Shutdown();
	}

	// A runtime module error is cached but does not stop healthy mods.
	{
		ScriptEngine broken_engine;
		Check(broken_engine.Initialize(&error), "initialize broken mod engine", error);
		ScriptHost broken_host(broken_engine, TEST_MODULE_DIR);
		error.clear();
		Check(!broken_host.LoadMods("mods_broken", &error), "broken mod directory fails");
		Check(broken_host.FailedModules().count("broken") == 1, "broken mod is cached");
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
		Check(error.find("not trusted") != std::string::npos, "untrusted mod message", error);
		Check(trust_host.LoadMods("mods_trusted", &error), "trusted mod loads", error);
		Check(trust_host.Mods().size() == 1, "trusted mod registered");
		Check(trust_host.Mods()[0].trusted, "trusted flag recorded");
		trust_engine.Shutdown();
	}

	engine.Shutdown();
	return failures == 0 ? 0 : 1;
}
