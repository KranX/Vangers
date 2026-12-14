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
	std::string *error,
	bool ext_types_enabled = true
) {
	return vangers::script::RunModSchemaSandbox(
		path,
		"example",
		"1.0.0",
		2,
		{"net.objects"},
		schema,
		error,
		ext_types_enabled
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
		Check(
			error.find("mod_schema_missing_visible_to") != std::string::npos,
			"missing visible_to message",
			error
		);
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

	// Table-driven coverage for every mod_schema_* code that can be raised by
	// the Lua schema phase. Validation errors carry the declaration's path:line.
	struct SchemaCase {
		const char *name;
		const char *body;
		const char *code;
	};
	const SchemaCase cases[] = {
		{"duplicate_object_type",
		 "  mod_schema:add_object_type('example:thing', { visible_to = 'everyone' })\n"
		 "  mod_schema:add_object_type('example:thing', { visible_to = 'everyone' })\n",
		 "mod_schema_duplicate_object_type"},
		{"bad_object_type_name",
		 "  mod_schema:add_object_type('other:thing', { visible_to = 'everyone' })\n",
		 "mod_schema_bad_object_type_name"},
		{"bad_version",
		 "  mod_schema:add_object_type('example:thing', { version = 0, visible_to = 'everyone' })\n",
		 "mod_schema_bad_version"},
		{"bad_visible_to",
		 "  mod_schema:add_object_type('example:thing', { visible_to = 'global' })\n",
		 "mod_schema_bad_visible_to"},
		{"bad_team",
		 "  mod_schema:add_object_type('example:thing', { visible_to = 'everyone', team = 1 })\n",
		 "mod_schema_bad_team"},
		{"bad_property",
		 "  mod_schema:add_object_type('example:thing', {\n"
		 "    visible_to = 'everyone',\n"
		 "    properties = { index = { type = 'float' } },\n"
		 "  })\n",
		 "mod_schema_bad_property"},
		{"reserved_property",
		 "  mod_schema:add_object_type('example:thing', {\n"
		 "    visible_to = 'everyone',\n"
		 "    properties = { visible_to = { type = 'bool' } },\n"
		 "  })\n",
		 "mod_schema_reserved_property"},
		{"bad_range",
		 "  mod_schema:add_object_type('example:thing', {\n"
		 "    visible_to = 'everyone',\n"
		 "    properties = { index = { type = 'int', min = 2, max = 1 } },\n"
		 "  })\n",
		 "mod_schema_bad_range"},
		{"object_type_limit",
		 "  for index = 1, 65 do\n"
		 "    mod_schema:add_object_type('example:thing_' .. index, { visible_to = 'everyone' })\n"
		 "  end\n",
		 "mod_schema_limit_exceeded"},
		{"duplicate_multiplayer_mode",
		 "  mod_schema:add_multiplayer_mode('example:mode', {})\n"
		 "  mod_schema:add_multiplayer_mode('example:mode', {})\n",
		 "mod_schema_duplicate_multiplayer_mode"},
		{"bad_multiplayer_mode_name",
		 "  mod_schema:add_multiplayer_mode('other:mode', {})\n",
		 "mod_schema_bad_multiplayer_mode_name"},
		{"unknown_object_type",
		 "  mod_schema:add_multiplayer_mode('example:mode', {\n"
		 "    object_types = { checkpoint = 'example:missing' },\n"
		 "  })\n",
		 "mod_schema_unknown_object_type"},
		{"bad_object_type_slot",
		 "  mod_schema:add_object_type('example:thing', { visible_to = 'everyone' })\n"
		 "  mod_schema:add_multiplayer_mode('example:mode', {\n"
		 "    object_types = { ['Bad'] = 'example:thing' },\n"
		 "  })\n",
		 "mod_schema_bad_object_type_slot"},
		{"unknown_slot",
		 "  local thing = mod_schema:add_object_type('example:thing', { visible_to = 'everyone' })\n"
		 "  mod_schema:add_multiplayer_mode('example:mode', {\n"
		 "    object_types = { checkpoint = thing },\n"
		 "    access = { missing = {} },\n"
		 "  })\n",
		 "mod_schema_unknown_slot"},
		{"bad_access",
		 "  local thing = mod_schema:add_object_type('example:thing', { visible_to = 'everyone' })\n"
		 "  mod_schema:add_multiplayer_mode('example:mode', {\n"
		 "    object_types = { checkpoint = thing },\n"
		 "    access = { checkpoint = { create = 'shared' } },\n"
		 "  })\n",
		 "mod_schema_bad_access"},
		{"bad_setting",
		 "  mod_schema:add_multiplayer_mode('example:mode', {\n"
		 "    settings = { Bad = { type = 'bool' } },\n"
		 "  })\n",
		 "mod_schema_bad_setting"},
		{"bad_setting_type",
		 "  mod_schema:add_multiplayer_mode('example:mode', {\n"
		 "    settings = { hold = { type = 'float' } },\n"
		 "  })\n",
		 "mod_schema_bad_setting"},
		{"reserved_setting",
		 "  mod_schema:add_multiplayer_mode('example:mode', {\n"
		 "    settings = { time_ms = { type = 'bool' } },\n"
		 "  })\n",
		 "mod_schema_reserved_setting"},
		{"setting_limit",
		 "  local settings = {}\n"
		 "  for index = 1, 33 do settings['setting_' .. index] = { type = 'bool' } end\n"
		 "  mod_schema:add_multiplayer_mode('example:mode', { settings = settings })\n",
		 "mod_schema_limit_exceeded"},
		{"slot_limit",
		 "  local thing = mod_schema:add_object_type('example:thing', { visible_to = 'everyone' })\n"
		 "  local slots = {}\n"
		 "  for index = 1, 33 do slots['slot_' .. index] = thing end\n"
		 "  mod_schema:add_multiplayer_mode('example:mode', { object_types = slots })\n",
		 "mod_schema_limit_exceeded"},
	};
	for (const SchemaCase &test : cases) {
		const std::string script =
			"local mod = ...\n"
			"function mod:init(mod_schema)\n" +
			std::string(test.body) + "end\nreturn mod\n";
		const auto path = WriteScript(root, std::string(test.name) + ".lua", script);
		CompiledModSchema schema;
		std::string error;
		Check(!Run(path, &schema, &error), std::string(test.name) + " fails");
		Check(
			error.find(test.code) != std::string::npos,
			std::string(test.name) + " code",
			error
		);
		Check(
			error.find(".lua:") != std::string::npos,
			std::string(test.name) + " path:line",
			error
		);
	}

	{
		const auto path = WriteScript(
			root,
			"ext_disabled.lua",
			"local mod = ...\n"
			"function mod:init(mod_schema)\n"
			"  mod_schema:add_object_type('example:thing', { visible_to = 'everyone' })\n"
			"end\n"
			"return mod\n"
		);
		CompiledModSchema schema;
		std::string error;
		Check(!Run(path, &schema, &error, false), "ext types disabled fails");
		Check(
			error.find("mod_schema_ext_objects_disabled") != std::string::npos,
			"ext types disabled code",
			error
		);

		const auto content_path = WriteScript(
			root,
			"ext_disabled_content.lua",
			"local mod = ...\n"
			"return mod\n"
		);
		Check(
			Run(content_path, &schema, &error, false),
			"content-only schema with ext types disabled",
			error
		);
	}

	{
		// A finalizer released after mod:init must observe the frozen schema.
		const auto path = WriteScript(
			root,
			"frozen.lua",
			"local mod = ...\n"
			"function mod:init(mod_schema)\n"
			"  local schema = mod_schema\n"
			"  late_guard = setmetatable({}, {\n"
			"    __gc = function()\n"
			"      local ok, err = pcall(function()\n"
			"        schema:add_object_type('example:late', { visible_to = 'everyone' })\n"
			"      end)\n"
			"      late_error = tostring(err)\n"
			"    end,\n"
			"  })\n"
			"end\n"
			"return mod\n"
		);
		CompiledModSchema schema;
		std::string error;
		Check(Run(path, &schema, &error), "frozen sandbox", error);
		Check(schema.object_types.empty(), "post-init mutation is rejected");
	}

	std::filesystem::remove_all(root, ec);
	return failures == 0 ? 0 : 1;
}
