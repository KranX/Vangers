#include "script/mod_schema_lua.h"

#include <filesystem>
#include <fstream>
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

std::filesystem::path WriteScript(
	const std::filesystem::path &root,
	const std::string &name,
	const std::string &text
) {
	const std::filesystem::path path = root / name;
	std::ofstream output(path);
	output << text;
	return path;
}

bool Run(
	const std::filesystem::path &path,
	vangers::script::CompiledModSchema *schema,
	std::string *error
) {
	return vangers::script::RunModSchemaSandbox(
		path,
		"example",
		"1.0.0",
		2,
		{"net.objects"},
		schema,
		error
	);
}

} // namespace

int main() {
	using namespace vangers::script;

	const std::filesystem::path root =
		std::filesystem::temp_directory_path() / "vangers_mod_schema_lua_test";
	std::error_code ec;
	std::filesystem::remove_all(root, ec);
	std::filesystem::create_directories(root, ec);

	{
		const auto path = WriteScript(
			root,
			"valid.lua",
			"local mod = ...\n"
			"function mod:init(mod_schema)\n"
			"  local checkpoint_type = mod_schema:add_object_type('example:snake_checkpoint', {\n"
			"    visible_to = 'everyone',\n"
			"    properties = {\n"
			"      index = { type = 'int', min = 0, max = 63, required = true },\n"
			"    },\n"
			"  })\n"
			"  local progress_type = mod_schema:add_object_type('example:snake_progress', {\n"
			"    visible_to = 'owner',\n"
			"    properties = {\n"
			"      expected = { type = 'int', min = -1, max = 63 },\n"
			"    },\n"
			"  })\n"
			"  mod_schema:add_multiplayer_mode('example:snake', {\n"
			"    default_access = 'owner',\n"
			"    object_types = { checkpoint = checkpoint_type, progress = progress_type },\n"
			"    access = {\n"
			"      checkpoint = { create = 'host', update = 'host', delete = 'host' },\n"
			"    },\n"
			"    settings = {\n"
			"      checkpoints_number = { type = 'int', min = 1, max = 64 },\n"
			"    },\n"
			"  })\n"
			"end\n"
			"return mod\n"
		);
		CompiledModSchema schema;
		std::string error;
		Check(Run(path, &schema, &error), "valid sandbox schema", error);
		Check(schema.object_types.size() == 2, "sandbox object count");
		Check(schema.modes.size() == 1, "sandbox mode count");
		if (schema.modes.size() == 1) {
			Check(schema.modes[0].slots.size() == 2, "sandbox slot count");
			Check(schema.modes[0].access.size() == 1, "sandbox access count");
			Check(schema.modes[0].settings.size() == 1, "sandbox setting count");
		}
	}

	{
		const auto path = WriteScript(
			root,
			"no_init.lua",
			"local mod = ...\n"
			"return mod\n"
		);
		CompiledModSchema schema;
		std::string error;
		Check(Run(path, &schema, &error), "sandbox without mod:init", error);
		Check(schema.object_types.empty(), "empty sandbox objects");
		Check(schema.modes.empty(), "empty sandbox modes");
	}

	{
		const auto path = WriteScript(
			root,
			"computed.lua",
			"local mod = ...\n"
			"function mod:init(mod_schema)\n"
			"  for wave = 1, 2 do\n"
			"    mod_schema:add_object_type('example:wave_' .. wave, { visible_to = 'everyone' })\n"
			"  end\n"
			"end\n"
			"return mod\n"
		);
		CompiledModSchema schema;
		std::string error;
		Check(Run(path, &schema, &error), "computed sandbox schema", error);
		Check(schema.object_types.size() == 2, "computed object count");
	}

	{
		const auto path = WriteScript(
			root,
			"bad_module.lua",
			"return 1\n"
		);
		CompiledModSchema schema;
		std::string error;
		Check(!Run(path, &schema, &error), "non-table chunk fails");
		Check(error.find("manifest_bad_module") != std::string::npos, "non-table message", error);
	}

	{
		const auto path = WriteScript(
			root,
			"vangers.lua",
			"local mod = ...\n"
			"function mod:init()\n"
			"  return vangers.api.version\n"
			"end\n"
			"return mod\n"
		);
		CompiledModSchema schema;
		std::string error;
		Check(!Run(path, &schema, &error), "vangers is unavailable");
		Check(error.find("vangers") != std::string::npos, "vangers error", error);
	}

	{
		const auto path = WriteScript(
			root,
			"io.lua",
			"local mod = ...\n"
			"function mod:init()\n"
			"  return io.open('x')\n"
			"end\n"
			"return mod\n"
		);
		CompiledModSchema schema;
		std::string error;
		Check(!Run(path, &schema, &error), "io is unavailable");
		Check(error.find("io") != std::string::npos, "io error", error);
	}

	{
		const auto path = WriteScript(
			root,
			"random.lua",
			"local mod = ...\n"
			"function mod:init()\n"
			"  return math.random()\n"
			"end\n"
			"return mod\n"
		);
		CompiledModSchema schema;
		std::string error;
		Check(!Run(path, &schema, &error), "math.random is unavailable");
		Check(error.find("random") != std::string::npos, "random error", error);
	}

	{
		const auto path = WriteScript(
			root,
			"missing_visibility.lua",
			"local mod = ...\n"
			"function mod:init(mod_schema)\n"
			"  mod_schema:add_object_type('example:thing', { properties = {} })\n"
			"end\n"
			"return mod\n"
		);
		CompiledModSchema schema;
		std::string error;
		Check(!Run(path, &schema, &error), "missing visible_to fails");
		Check(error.find("visible_to") != std::string::npos, "missing visible_to message", error);
	}

	{
		const auto path = WriteScript(
			root,
			"bad_range.lua",
			"local mod = ...\n"
			"function mod:init(mod_schema)\n"
			"  mod_schema:add_object_type('example:thing', {\n"
			"    visible_to = 'everyone',\n"
			"    properties = { index = { type = 'int', min = 10, max = 0 } },\n"
			"  })\n"
			"end\n"
			"return mod\n"
		);
		CompiledModSchema schema;
		std::string error;
		Check(!Run(path, &schema, &error), "bad range fails");
		Check(error.find("mod_schema_bad_range") != std::string::npos, "bad range message", error);
	}

	std::filesystem::remove_all(root, ec);
	return failures == 0 ? 0 : 1;
}
