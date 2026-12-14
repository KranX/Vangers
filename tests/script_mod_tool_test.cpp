#include "script/mod_tool.h"

#include "script/mod_behavior.h"
#include "script/mod_hash.h"
#include "script/mod_manifest.h"
#include "script/mod_schema.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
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

void WriteFile(const std::filesystem::path &path, const std::string &text) {
	std::filesystem::create_directories(path.parent_path());
	std::ofstream output(path);
	output << text;
}

struct ToolResult {
	int exit_code = 0;
	std::string out;
	std::string err;
};

ToolResult Run(const std::vector<std::string> &args) {
	ToolResult result;
	std::ostringstream out;
	std::ostringstream err;
	result.exit_code = vangers::script::RunModTool(args, out, err);
	result.out = out.str();
	result.err = err.str();
	return result;
}

const char *kManifest =
	"schema = 2\n"
	"name = \"example\"\n"
	"version = \"1.0.0\"\n"
	"api = 2\n"
	"requires = [\"net.objects\", \"world.read\"]\n"
	"dependencies = []\n";

const char *kMain =
	"local mod = ...\n"
	"function mod:init(mod_schema)\n"
	"  local thing = mod_schema:add_object_type('example:thing', {\n"
	"    visible_to = 'everyone',\n"
	"    properties = { value = { type = 'int', min = 0, max = 10 } },\n"
	"  })\n"
	"  mod_schema:add_multiplayer_mode('example:mode', {\n"
	"    object_types = { checkpoint = thing },\n"
	"  })\n"
	"end\n"
	"function mod:start(ctx)\n"
	"  local thing = mod:register_object_type('example:thing')\n"
	"  thing:set_model('BtrEng'):set_height(0):set_scale(2.2):set_label('Thing')\n"
	"  thing:on_tick(function() end)\n"
	"  mod:register_multiplayer_mode('example:mode')\n"
	"  assert(ctx.world.status().connected == false)\n"
	"end\n"
	"return mod\n";

} // namespace

int main() {
	using namespace vangers::script;

	const std::filesystem::path root =
		std::filesystem::temp_directory_path() / "vangers_mod_tool_test";
	std::error_code ec;
	std::filesystem::remove_all(root, ec);
	std::filesystem::create_directories(root, ec);
	const std::filesystem::path good = root / "mods" / "example";
	WriteFile(good / "mod.toml", kManifest);
	WriteFile(good / "main.lua", kMain);

	{
		const ToolResult result = Run({"mod", "validate", good.string()});
		Check(result.exit_code == 0, "validate exit", result.err);
		Check(
			result.out == "example 1.0.0: ok (1 object type, 1 multiplayer_mode)\n",
			"validate output",
			result.out
		);
	}

	{
		const ToolResult result = Run({"mod", "validate", good.string(), "--no-behavior"});
		Check(result.exit_code == 0, "validate --no-behavior", result.err);
	}

	{
		const ToolResult first = Run({"mod", "schema", good.string()});
		const ToolResult second = Run({"mod", "schema", good.string()});
		Check(first.exit_code == 0, "schema exit", first.err);
		Check(first.out == second.out, "schema is deterministic");
		Check(first.out.find("[[object_types]]") != std::string::npos, "schema object section");
		Check(
			first.out.find("[[multiplayer_modes]]") != std::string::npos,
			"schema mode section"
		);
	}

	{
		const ToolResult result = Run({"mod", "contract", good.string()});
		Check(result.exit_code == 2, "removed contract alias exit", result.err);
		Check(
			result.err.find("unknown command: contract") != std::string::npos,
			"removed contract alias error",
			result.err
		);
	}

	{
		const ToolResult result = Run({"mod", "schema", good.string(), "--format", "json"});
		Check(result.exit_code == 0, "schema json exit", result.err);
		Check(result.out.find("\"object_types\"") != std::string::npos, "schema json types");
		Check(result.out.find("\"multiplayer_modes\"") != std::string::npos, "schema json modes");
	}

	{
		const ToolResult result = Run({"mod", "hash", good.string()});
		const ToolResult second = Run({"mod", "hash", good.string()});
		Check(result.exit_code == 0, "hash exit", result.err);
		Check(result.out == second.out, "hash is deterministic");
		Check(result.out.find("name        example") != std::string::npos, "hash name", result.out);
		Check(result.out.find("mod_schema  ") != std::string::npos, "hash schema line", result.out);
	}

	{
		const ToolResult result = Run({"mod", "list", (root / "mods").string()});
		Check(result.exit_code == 0, "list exit", result.err);
		Check(result.out.find("example 1.0.0 ok") != std::string::npos, "list entry", result.out);
	}

	{
		const ToolResult result = Run({"mod", "list", (root / "mods").string(), "--json"});
		Check(result.exit_code == 0, "list json exit", result.err);
		Check(result.out.find("\"status\": \"ok\"") != std::string::npos, "list json status", result.out);
	}

	{
		ModManifest manifest;
		ModManifestDiagnostic manifest_diagnostic;
		Check(
			ParseModManifestFile(good / "mod.toml", &manifest, &manifest_diagnostic),
			"parse hash manifest",
			manifest_diagnostic.message
		);
		CompiledModSchema schema;
		schema.name = manifest.name;
		schema.version = manifest.version;
		schema.api = manifest.api;
		schema.requires = manifest.requires;
		ModHashes first;
		std::string error;
		Check(
			ComputeModHashes(good, manifest, schema, &first, &error),
			"compute base hashes",
			error
		);
		WriteFile(good / "README.md", "extra content\n");
		ModHashes with_readme;
		Check(
			ComputeModHashes(good, manifest, schema, &with_readme, &error),
			"compute hashes with README",
			error
		);
		Check(with_readme.package_hash != first.package_hash, "README changes package hash");
		Check(with_readme.manifest_hash != first.manifest_hash, "README changes manifest hash");
		Check(with_readme.behavior_hash == first.behavior_hash, "README keeps behavior hash");
		WriteFile(good / "main.lua", std::string(kMain) + "-- changed\n");
		ModHashes with_behavior;
		Check(
			ComputeModHashes(good, manifest, schema, &with_behavior, &error),
			"compute hashes with main.lua change",
			error
		);
		Check(with_behavior.behavior_hash != first.behavior_hash, "main.lua changes behavior hash");
		Check(with_behavior.mod_schema_hash == first.mod_schema_hash, "main.lua keeps schema hash");
		CompiledModBehavior behavior;
		BehaviorObjectType type;
		type.name = "example:thing";
		type.model = "BtrEng";
		type.height = 0;
		type.scale = 2.2;
		type.label = "Turret";
		behavior.object_types.push_back(type);
		ModHashes with_view;
		Check(
			ComputeModHashes(good, manifest, schema, &with_view, &error, &behavior),
			"compute hashes with behavior view",
			error
		);
		Check(with_view.view_hash != first.view_hash, "behavior view changes view hash");
		Check(with_view.behavior_hash == with_behavior.behavior_hash, "view keeps behavior hash");
		behavior.object_types.front().model = "Other";
		ModHashes other_view;
		Check(
			ComputeModHashes(good, manifest, schema, &other_view, &error, &behavior),
			"compute hashes with changed view",
			error
		);
		Check(other_view.view_hash != with_view.view_hash, "view model changes view hash");
		Check(FormatHash(first.package_hash).size() == 16, "hash text is 16 characters");
		ModHashes other = first;
		other.name = "other";
		other.mod_schema_hash ^= 1;
		const ModHashSet aggregate_a = AggregateModHashes({first, other});
		const ModHashSet aggregate_b = AggregateModHashes({other, first});
		Check(
			aggregate_a.manifest_hash == aggregate_b.manifest_hash &&
				aggregate_a.mod_schema_hash == aggregate_b.mod_schema_hash &&
				aggregate_a.behavior_hash == aggregate_b.behavior_hash &&
				aggregate_a.view_hash == aggregate_b.view_hash,
			"aggregate hashes ignore order"
		);
		Check(aggregate_a.mod_schema_hash != 0, "aggregate schema hash");
	}

	const std::filesystem::path bad = root / "mods" / "bad";
	WriteFile(
		bad / "mod.toml",
		"schema = 2\n"
		"name = \"bad\"\n"
		"version = \"1.0.0\"\n"
		"api = 2\n"
		"requires = []\n"
		"dependencies = []\n"
	);
	WriteFile(
		bad / "main.lua",
		"local mod = ...\n"
		"function mod:init(mod_schema)\n"
		"  mod_schema:add_object_type('bad:thing', {\n"
		"    visible_to = 'everyone',\n"
		"    properties = { value = { type = 'int', min = 10, max = 0 } },\n"
		"  })\n"
		"end\n"
		"return mod\n"
	);
	{
		const ToolResult result = Run({"mod", "validate", bad.string()});
		Check(result.exit_code == 1, "bad schema exit", result.out);
		Check(result.err.find("mod_schema_bad_range") != std::string::npos, "bad schema code", result.err);
		Check(result.err.find(".lua:") != std::string::npos, "bad schema path", result.err);
	}

	const std::filesystem::path behavior_bad = root / "mods" / "behavior_bad";
	WriteFile(
		behavior_bad / "mod.toml",
		"schema = 2\n"
		"name = \"behavior_bad\"\n"
		"version = \"1.0.0\"\n"
		"api = 2\n"
		"requires = []\n"
		"dependencies = []\n"
	);
	WriteFile(
		behavior_bad / "main.lua",
		"local mod = ...\n"
		"function mod:init(mod_schema)\n"
		"  mod_schema:add_object_type('behavior_bad:thing', { visible_to = 'everyone' })\n"
		"end\n"
		"function mod:start()\n"
		"  mod:register_object_type('behavior_bad:missing')\n"
		"end\n"
		"return mod\n"
	);
	{
		const ToolResult result = Run({"mod", "validate", behavior_bad.string()});
		Check(result.exit_code == 1, "bad behavior exit", result.out);
		Check(
			result.err.find("behavior_unknown_object_type") != std::string::npos,
			"bad behavior code",
			result.err
		);
		const ToolResult schema_only =
			Run({"mod", "validate", behavior_bad.string(), "--no-behavior"});
		Check(schema_only.exit_code == 0, "bad behavior skipped with --no-behavior", schema_only.err);
	}

	const std::filesystem::path content_only = root / "mods" / "content_only";
	WriteFile(
		content_only / "mod.toml",
		"schema = 2\n"
		"name = \"content_only\"\n"
		"version = \"1.0.0\"\n"
		"api = 2\n"
		"requires = [\"content\"]\n"
		"dependencies = []\n"
	);
	WriteFile(content_only / "content" / "README.md", "content\n");
	{
		const ToolResult result = Run({"mod", "validate", content_only.string()});
		Check(result.exit_code == 0, "content-only validate", result.err);
		Check(
			result.out.find("(0 object types, 0 multiplayer_modes)") != std::string::npos,
			"content-only output",
			result.out
		);
	}

	{
		const ToolResult result = Run({"mod"});
		Check(result.exit_code == 2, "missing command is usage", result.out);
	}
	{
		const ToolResult result = Run({"mod", "nope", good.string()});
		Check(result.exit_code == 2, "unknown command is usage", result.out);
	}
	{
		const ToolResult result = Run({"mod", "validate", good.string(), "--format", "yaml"});
		Check(result.exit_code == 2, "unknown format is usage", result.out);
	}
	{
		const ToolResult result = Run({"mod", "validate", (root / "missing").string()});
		Check(result.exit_code == 1, "missing mod is an error", result.out);
	}

#ifdef TEST_EXAMPLES_DIR
	for (const char *name : {"turret", "control_point", "checkpoint_race", "content_only"}) {
		const std::filesystem::path example = std::filesystem::path(TEST_EXAMPLES_DIR) / name;
		const ToolResult result = Run({"mod", "validate", example.string()});
		Check(result.exit_code == 0, std::string("example validate: ") + name, result.err);
		const ToolResult schema = Run({"mod", "schema", example.string()});
		Check(schema.exit_code == 0, std::string("example schema: ") + name, schema.err);
	}
#endif

	std::filesystem::remove_all(root, ec);
	return failures == 0 ? 0 : 1;
}
