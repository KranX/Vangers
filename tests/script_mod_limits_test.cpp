#include "script/behavior_host.h"
#include "script/mod_behavior.h"
#include "script/mod_hash.h"
#include "script/mod_limits.h"
#include "script/mod_schema_lua.h"
#include "script/script_engine.h"
#include "script/script_host.h"

extern "C" {
#include <lua.h>
}

#include <algorithm>
#include <filesystem>
#include <fstream>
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

void WriteFile(const std::filesystem::path &path, const std::string &content) {
	std::error_code ec;
	std::filesystem::create_directories(path.parent_path(), ec);
	std::ofstream output(path, std::ios::binary | std::ios::trunc);
	output << content;
}

std::string ModManifest(const std::string &name) {
	return "schema = 2\nname = \"" + name + "\"\nversion = \"1.0.0\"\napi = 2\n";
}

bool Contains(const std::string &text, const std::string &needle) {
	return text.find(needle) != std::string::npos;
}

const vangers::script::ModPackage *FindPackage(
	const vangers::script::ScriptHost &host,
	const std::string &name
) {
	for (const auto &package : host.Packages()) {
		if (package.info.name == name) {
			return &package;
		}
	}
	return nullptr;
}

void TestPackagePathValidation() {
	using namespace vangers::script;
	std::string error;
	Check(ValidateModPackageRelativePath("main.lua", &error), "simple package path");
	Check(
		ValidateModPackageRelativePath("content/items.toml", &error),
		"nested package path"
	);
	const std::string max_path = std::string(236, 'a') + ".txt";
	Check(max_path.size() == kMaxModRelativePathBytes, "max path fixture length");
	Check(ValidateModPackageRelativePath(max_path, &error), "240 byte package path");
	Check(
		!ValidateModPackageRelativePath(std::string(237, 'a') + ".txt", &error) &&
			Contains(error, "limit_exceeded"),
		"241 byte package path is rejected",
		error
	);
	Check(
		!ValidateModPackageRelativePath("../evil.lua", &error) &&
			Contains(error, "unsafe_path"),
		"parent traversal is rejected",
		error
	);
	Check(
		!ValidateModPackageRelativePath("dir\\file.lua", &error),
		"backslash package path is rejected",
		error
	);
	Check(
		!ValidateModPackageRelativePath("C:/evil.lua", &error),
		"drive letter package path is rejected",
		error
	);
	Check(
		!ValidateModPackageRelativePath("content/../evil.lua", &error),
		"embedded traversal is rejected",
		error
	);
	Check(
		!ValidateModPackageRelativePath("content/\xE2\x84\xAA.toml", &error),
		"non-ASCII package path is rejected",
		error
	);
	Check(!ValidateModPackageRelativePath("a:b.toml", &error), "colon path is rejected", error);
}

void TestPackageTreeLimits() {
	using namespace vangers::script;
	const std::filesystem::path root =
		std::filesystem::temp_directory_path() / "vangers_mod_limits_packages";
	std::error_code ec;
	std::filesystem::remove_all(root, ec);
	std::filesystem::create_directories(root, ec);

	{
		const auto mod = root / "valid";
		WriteFile(mod / "mod.toml", ModManifest("valid"));
		WriteFile(mod / "main.lua", "return {}\n");
		WriteFile(mod / "content" / "items.toml", "");
		std::string error;
		Check(ValidateModPackageTree(mod, &error), "valid package tree", error);
	}
	{
		const auto mod = root / "many";
		std::filesystem::create_directories(mod, ec);
		for (std::size_t index = 0; index <= kMaxModFiles; ++index) {
			WriteFile(mod / ("f" + std::to_string(index) + ".txt"), "");
		}
		std::string error;
		Check(
			!ValidateModPackageTree(mod, &error) && Contains(error, "limit_exceeded") &&
				Contains(error, "1024"),
			"more than 1024 files is rejected",
			error
		);
	}
	{
		const auto mod = root / "big_file";
		std::filesystem::create_directories(mod, ec);
		const auto file = mod / "blob.bin";
		WriteFile(file, "");
		std::filesystem::resize_file(file, kMaxModFileBytes + 1, ec);
		std::string error;
		Check(
			!ValidateModPackageTree(mod, &error) && Contains(error, "limit_exceeded") &&
				Contains(error, "16 MiB"),
			"file larger than 16 MiB is rejected",
			error
		);
	}
	{
		const auto mod = root / "big_total";
		std::filesystem::create_directories(mod, ec);
		for (int index = 0; index < 4; ++index) {
			const auto file = mod / ("chunk" + std::to_string(index) + ".bin");
			WriteFile(file, "");
			std::filesystem::resize_file(file, kMaxModFileBytes, ec);
		}
		WriteFile(mod / "chunk4.bin", "x");
		std::string error;
		Check(
			!ValidateModPackageTree(mod, &error) && Contains(error, "limit_exceeded") &&
				Contains(error, "64 MiB"),
			"mod larger than 64 MiB is rejected",
			error
		);
		std::string hash_error;
		Check(
			ComputeModPackageHash(mod, &hash_error) == 0 &&
				Contains(hash_error, "limit_exceeded"),
			"package hash enforces package limits",
			hash_error
		);
	}
	{
		const auto mod = root / "symlink";
		std::filesystem::create_directories(mod, ec);
		WriteFile(mod / "target.lua", "x");
		std::error_code symlink_ec;
		std::filesystem::create_symlink(
			mod / "target.lua",
			mod / "link.lua",
			symlink_ec
		);
		if (!symlink_ec) {
			std::string error;
			Check(
				!ValidateModPackageTree(mod, &error) && Contains(error, "unsafe_path"),
				"symlink inside package is rejected",
				error
			);
		}
	}
	{
		// 129 mod manifests must fail before any package is parsed.
		const auto root_mods = root / "too_many";
		const auto mods = root_mods / "mods";
		std::filesystem::create_directories(mods, ec);
		for (int index = 0; index <= static_cast<int>(kMaxEnabledMods); ++index) {
			WriteFile(mods / ("m" + std::to_string(index)) / "mod.toml", "");
		}
		ScriptEngine engine;
		std::string error;
		Check(engine.Initialize(&error), "initialize mod-count engine", error);
		ScriptHost host(engine, root_mods.generic_string());
		error.clear();
		Check(
			!host.LoadMods("mods", &error) && Contains(error, "limit_exceeded") &&
				Contains(error, "too many enabled mods"),
			"more than 128 enabled mods is rejected",
			error
		);
		engine.Shutdown();
	}

	std::filesystem::remove_all(root, ec);
}

void TestSandboxBudgets() {
	using namespace vangers::script;
	const std::filesystem::path root =
		std::filesystem::temp_directory_path() / "vangers_mod_limits_sandbox";
	std::error_code ec;
	std::filesystem::remove_all(root, ec);
	std::filesystem::create_directories(root, ec);

	const std::string schema_prefix = "local mod = ...\n";
	const std::string schema_suffix = "return mod\n";
	const auto schema_loop = root / "schema_loop.lua";
	WriteFile(
		schema_loop,
		schema_prefix +
			"function mod:init()\n"
			"  while true do end\n"
			"end\n" +
			schema_suffix
	);
	CompiledModSchema schema;
	std::string error;
	Check(
		!RunModSchemaSandbox(
			schema_loop,
			"loop",
			"1.0.0",
			2,
			{},
			&schema,
			&error,
			true
		) &&
			Contains(error, "script_budget") && Contains(error, "instruction budget"),
		"mod:init instruction budget",
		error
	);

	const auto schema_top_loop = root / "schema_top_loop.lua";
	WriteFile(schema_top_loop, "while true do end\nreturn {}\n");
	error.clear();
	Check(
		!RunModSchemaSandbox(
			schema_top_loop,
			"loop",
			"1.0.0",
			2,
			{},
			&schema,
			&error,
			true
		) &&
			Contains(error, "script_budget"),
		"top-level schema chunk instruction budget",
		error
	);

	const auto schema_memory = root / "schema_memory.lua";
	WriteFile(
		schema_memory,
		schema_prefix +
			"function mod:init()\n"
			"  local huge = string.rep('x', 128 * 1024 * 1024)\n"
			"end\n" +
			schema_suffix
	);
	error.clear();
	Check(
		!RunModSchemaSandbox(
			schema_memory,
			"memory",
			"1.0.0",
			2,
			{},
			&schema,
			&error,
			true
		),
		"schema sandbox memory allocator limit",
		error
	);

	CompiledModSchema behavior_schema;
	behavior_schema.schema = 2;
	behavior_schema.name = "loop";
	behavior_schema.version = "1.0.0";
	behavior_schema.api = 2;
	ObjectTypeSchema object;
	object.name = "loop:thing";
	object.visible_to = ObjectVisibility::Everyone;
	behavior_schema.object_types.push_back(object);

	const auto behavior_loop = root / "behavior_loop.lua";
	WriteFile(
		behavior_loop,
		schema_prefix +
			"function mod:start()\n"
			"  while true do end\n"
			"end\n" +
			schema_suffix
	);
	CompiledModBehavior behavior;
	error.clear();
	Check(
		!RunModBehaviorSandbox(behavior_loop, behavior_schema, &behavior, &error) &&
			Contains(error, "script_budget") && Contains(error, "instruction budget"),
		"mod:start instruction budget",
		error
	);

	const auto behavior_top_loop = root / "behavior_top_loop.lua";
	WriteFile(behavior_top_loop, "while true do end\nreturn {}\n");
	error.clear();
	Check(
		!RunModBehaviorSandbox(behavior_top_loop, behavior_schema, &behavior, &error) &&
			Contains(error, "script_budget"),
		"top-level behavior chunk instruction budget",
		error
	);

	std::filesystem::remove_all(root, ec);
}

void TestEngineBudgetsAndModuleLimits() {
	using namespace vangers::script;
	const std::filesystem::path root =
		std::filesystem::temp_directory_path() / "vangers_mod_limits_engine";
	std::error_code ec;
	std::filesystem::remove_all(root, ec);
	std::filesystem::create_directories(root, ec);

	{
		ScriptEngine engine;
		std::string error;
		Check(engine.Initialize(&error), "initialize budget engine", error);
		Check(
			engine.LoadString("function spin() while true do end end", "spin", &error),
			"load spin",
			error
		);
		lua_State *L = engine.LuaState();
		lua_getglobal(L, "spin");
		error.clear();
		Check(
			!engine.CallWithBudget(0, 0, 5000, &error) && Contains(error, "script_budget") &&
				Contains(error, "instruction budget"),
			"explicit phase instruction budget",
			error
		);
		Check(
			engine.LoadString("function fast() return 7 end", "fast", &error),
			"load fast",
			error
		);
		lua_getglobal(L, "fast");
		error.clear();
		Check(engine.CallWithBudget(0, 0, 5000, &error), "bounded phase succeeds", error);
		lua_getglobal(L, "fast");
		Check(engine.CallWithBudget(0, 0, &error), "default budget succeeds", error);
		engine.Shutdown();
	}

	struct LimitCase {
		const char *suffix;
		const char *body;
		const char *needle;
	};
	WriteFile(root / "scripts" / "placeholder.lua", "");
	const LimitCase cases[] = {
		{"subscriptions",
		 "for i = 1, 257 do vangers.events.on('limit.ev', function() end) end\n",
		 "event subscriptions"},
		{"timers",
		 "for i = 1, 129 do vangers.timer.after(1, function() end) end\n",
		 "timers"},
		{"rng",
		 "for i = 1, 65 do vangers.rng.int('limit_' .. i, 10) end\n",
		 "rng streams"},
		{"save",
		 "for i = 1, 1025 do vangers.save.set('limit_' .. i, i) end\n",
		 "save keys"},
	};
	for (const LimitCase &limit : cases) {
		const std::string module = std::string("limit_") + limit.suffix;
		WriteFile(root / "scripts" / (module + ".lua"), limit.body);
		WriteFile(root / "manifest.txt", module + " scripts/" + module + ".lua\n");
		ScriptEngine engine;
		std::string error;
		Check(engine.Initialize(&error), "initialize limit engine", error);
		ScriptHost host(engine, root.generic_string());
		error.clear();
		Check(
			!host.LoadManifest("manifest.txt", &error) && Contains(error, "limit_exceeded") &&
				Contains(error, limit.needle),
			std::string("module limit: ") + limit.suffix,
			error
		);
		engine.Shutdown();
	}

	std::filesystem::remove_all(root, ec);
}

void TestBehaviorPhaseBudgets() {
	using namespace vangers::script;
	const std::filesystem::path root =
		std::filesystem::temp_directory_path() / "vangers_mod_limits_behavior";
	std::error_code ec;
	std::filesystem::remove_all(root, ec);
	std::filesystem::create_directories(root, ec);

	struct ModSpec {
		const char *name;
		const char *body;
	};
	const ModSpec mods[] = {
		{"objloop",
		 "local mod = ...\n"
		 "function mod:init(schema)\n"
		 "  schema:add_object_type('objloop:loop', { visible_to = 'everyone' })\n"
		 "end\n"
		 "function mod:start(ctx)\n"
		 "  local t = mod:register_object_type('objloop:loop')\n"
		 "  t:on_tick(function(c, o, dt) while true do end end)\n"
		 "end\n"
		 "return mod\n"},
		{"modestart",
		 "local mod = ...\n"
		 "function mod:init(schema)\n"
		 "  schema:add_multiplayer_mode('modestart:mode', {})\n"
		 "end\n"
		 "function mod:start(ctx)\n"
		 "  local mode = mod:register_multiplayer_mode('modestart:mode')\n"
		 "  mode:on_start(function(c) while true do end end)\n"
		 "end\n"
		 "return mod\n"},
		{"modetick",
		 "local mod = ...\n"
		 "function mod:init(schema)\n"
		 "  schema:add_multiplayer_mode('modetick:mode', {})\n"
		 "end\n"
		 "function mod:start(ctx)\n"
		 "  local mode = mod:register_multiplayer_mode('modetick:mode')\n"
		 "  mode:on_start(function(c) end)\n"
		 "  mode:on_tick(function(c, dt) while true do end end)\n"
		 "end\n"
		 "return mod\n"},
		{"modefinish",
		 "local mod = ...\n"
		 "function mod:init(schema)\n"
		 "  schema:add_multiplayer_mode('modefinish:mode', {})\n"
		 "end\n"
		 "function mod:start(ctx)\n"
		 "  local mode = mod:register_multiplayer_mode('modefinish:mode')\n"
		 "  mode:on_start(function(c) end)\n"
		 "  mode:on_finish(function(c, reason) while true do end end)\n"
		 "end\n"
		 "return mod\n"},
	};
	for (const ModSpec &spec : mods) {
		const auto dir = root / "mods" / spec.name;
		WriteFile(dir / "mod.toml", ModManifest(spec.name));
		WriteFile(dir / "main.lua", spec.body);
	}

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize behavior budget engine", error);
	ScriptHost host(engine, root.generic_string());
	Check(host.LoadMods("mods", &error), "load behavior budget mods", error);

	const auto *object_package = FindPackage(host, "objloop");
	Check(object_package != nullptr, "find object loop package");
	if (object_package != nullptr) {
		LiveBehaviorHost live(engine, host);
		error.clear();
		Check(
			live.RegisterMod(
				"objloop",
				*object_package->mod_schema,
				*object_package->behavior,
				&error
			),
			"register object loop mod",
			error
		);
		BehaviorContext context;
		context.id = 1;
		context.type = "objloop:object/loop";
		context.dt_ms = 16;
		error.clear();
		Check(
			!live.Tick(context, &error) && Contains(error, "script_budget") &&
				Contains(error, "instruction budget"),
			"object callback instruction budget",
			error
		);
		Check(live.Tick(context, &error), "disabled callback is skipped", error);
	}

	const auto *start_package = FindPackage(host, "modestart");
	Check(start_package != nullptr, "find mode start package");
	if (start_package != nullptr) {
		LiveBehaviorHost live(engine, host);
		error.clear();
		Check(
			live.RegisterMod(
				"modestart",
				*start_package->mod_schema,
				*start_package->behavior,
				&error
			),
			"register mode start loop mod",
			error
		);
		Check(
			!live.StartMode("modestart:mode", &error) && Contains(error, "script_budget"),
			"mode on_start instruction budget",
			error
		);
	}

	const auto *tick_package = FindPackage(host, "modetick");
	Check(tick_package != nullptr, "find mode tick package");
	if (tick_package != nullptr) {
		LiveBehaviorHost live(engine, host);
		error.clear();
		Check(
			live.RegisterMod(
				"modetick",
				*tick_package->mod_schema,
				*tick_package->behavior,
				&error
			),
			"register mode tick loop mod",
			error
		);
		Check(live.StartMode("modetick:mode", &error), "start tick loop mode", error);
		error.clear();
		Check(
			!live.TickMode("modetick:mode", 16, &error) &&
				Contains(error, "script_budget"),
			"mode on_tick instruction budget",
			error
		);
	}

	const auto *finish_package = FindPackage(host, "modefinish");
	Check(finish_package != nullptr, "find mode finish package");
	if (finish_package != nullptr) {
		LiveBehaviorHost live(engine, host);
		error.clear();
		Check(
			live.RegisterMod(
				"modefinish",
				*finish_package->mod_schema,
				*finish_package->behavior,
				&error
			),
			"register mode finish loop mod",
			error
		);
		Check(live.StartMode("modefinish:mode", &error), "start finish loop mode", error);
		error.clear();
		Check(
			!live.FinishMode("modefinish:mode", "done", &error) &&
				Contains(error, "script_budget"),
			"mode on_finish instruction budget",
			error
		);
	}

	engine.Shutdown();
	std::filesystem::remove_all(root, ec);
}

void TestBehaviorRuntimeLimits() {
	using namespace vangers::script;
	const std::filesystem::path root =
		std::filesystem::temp_directory_path() / "vangers_mod_limits_runtime";
	std::error_code ec;
	std::filesystem::remove_all(root, ec);
	std::filesystem::create_directories(root, ec);
	const auto dir = root / "mods" / "rlimit";
	WriteFile(
		dir / "mod.toml",
		"schema = 2\n"
		"name = \"rlimit\"\n"
		"version = \"1.0.0\"\n"
		"api = 2\n"
		"requires = [\"net.objects\"]\n"
	);
	WriteFile(
		dir / "main.lua",
		"local mod = ...\n"
		"function mod:init(schema)\n"
		"  schema:add_object_type('rlimit:thing', { visible_to = 'everyone' })\n"
		"end\n"
		"function mod:start(ctx)\n"
		"  local thing = mod:register_object_type('rlimit:thing')\n"
		"  local _, team_error = ctx.net.objects.create(thing, { team = 32 })\n"
		"  mod.team_error = type(team_error) == 'table' and team_error.code or team_error\n"
		"  local last_error\n"
		"  for i = 1, 1025 do\n"
		"    local created, creation_error = ctx.net.objects.create(thing, {})\n"
		"    if created == nil then\n"
		"      last_error = creation_error\n"
		"      break\n"
		"    end\n"
		"  end\n"
		"  mod.create_error = type(last_error) == 'table' and last_error.code or last_error\n"
		"  mod.find_count = #ctx.net.objects.find({ limit = 5000 })\n"
		"end\n"
		"return mod\n"
	);

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize runtime limits engine", error);
	ScriptHost host(engine, root.generic_string());
	Check(host.LoadMods("mods", &error), "load runtime limits mod", error);
	const auto *package = FindPackage(host, "rlimit");
	Check(package != nullptr, "find runtime limits package");
	if (package != nullptr) {
		LiveBehaviorHost live(engine, host);
		error.clear();
		Check(
			live.RegisterMod(
				"rlimit",
				*package->mod_schema,
				*package->behavior,
				&error
			),
			"register runtime limits mod",
			error
		);
		lua_State *L = engine.LuaState();
		Check(host.PushModuleValue("rlimit"), "push runtime limits module");
		lua_getfield(L, -1, "team_error");
		const std::string team_error =
			lua_isstring(L, -1) ? lua_tostring(L, -1) : std::string();
		lua_pop(L, 1);
		lua_getfield(L, -1, "create_error");
		const std::string create_error =
			lua_isstring(L, -1) ? lua_tostring(L, -1) : std::string();
		lua_pop(L, 1);
		lua_getfield(L, -1, "find_count");
		const int find_count = static_cast<int>(lua_tointeger(L, -1));
		lua_pop(L, 2);
		Check(
			team_error == "invalid_argument",
			"runtime team is limited to 0..31",
			team_error
		);
		Check(
			create_error == "limit_exceeded",
			"runtime active objects limit reports limit_exceeded",
			create_error
		);
		Check(find_count == 1024, "runtime find results cap at 1024", std::to_string(find_count));
	}

	engine.Shutdown();
	std::filesystem::remove_all(root, ec);
}

} // namespace

int main() {
	TestPackagePathValidation();
	TestPackageTreeLimits();
	TestSandboxBudgets();
	TestEngineBudgetsAndModuleLimits();
	TestBehaviorPhaseBudgets();
	TestBehaviorRuntimeLimits();
	return failures == 0 ? 0 : 1;
}
