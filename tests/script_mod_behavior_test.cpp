#include "script/mod_behavior.h"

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

vangers::script::CompiledModSchema MakeSchema() {
	using namespace vangers::script;
	CompiledModSchema schema;
	schema.name = "example";
	schema.version = "1.0.0";
	ObjectTypeSchema object;
	object.name = "example:thing";
	object.visible_to = ObjectVisibility::Everyone;
	schema.object_types.push_back(object);
	return schema;
}

} // namespace

int main() {
	using namespace vangers::script;

	const std::filesystem::path root =
		std::filesystem::temp_directory_path() / "vangers_mod_behavior_test";
	std::error_code ec;
	std::filesystem::remove_all(root, ec);
	std::filesystem::create_directories(root, ec);
	const CompiledModSchema schema = MakeSchema();

	{
		const auto path = WriteScript(
			root,
			"valid.lua",
			"local mod = ...\n"
			"function mod:start(ctx)\n"
			"  local thing = mod:register_object_type('example:thing')\n"
			"  thing:set_model('BtrEng'):set_height(0):set_scale(2.2):set_label('Turret')\n"
			"  thing:on_create(function() end)\n"
			"  thing:on_tick(function() end)\n"
			"  thing:on_damage(function() end)\n"
			"  thing:on_destroy(function() end)\n"
			"  assert(type(ctx.world.find()) == 'table')\n"
			"  assert(ctx.world.status().connected == false)\n"
			"  local created, reason = ctx.net.objects.create('example:thing', {})\n"
			"  assert(created == nil and reason == 'not_available')\n"
			"end\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(RunModBehaviorSandbox(path, schema, &behavior, &error), "valid behavior", error);
		Check(behavior.object_types.size() == 1, "registered object count");
		if (!behavior.object_types.empty()) {
			const BehaviorObjectType &type = behavior.object_types.front();
			Check(type.name == "example:thing", "registered name");
			Check(type.model == "BtrEng", "registered model");
			Check(type.height == 0, "registered height");
			Check(type.scale == 2.2, "registered scale");
			Check(type.label == "Turret", "registered label");
			Check(type.has_create && type.has_tick && type.has_damage && type.has_destroy, "callbacks");
		}
	}

	{
		const auto path = WriteScript(
			root,
			"no_start.lua",
			"local mod = ...\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(RunModBehaviorSandbox(path, schema, &behavior, &error), "missing start", error);
		Check(behavior.object_types.empty(), "missing start has no behavior");
	}

	{
		const auto path = WriteScript(
			root,
			"unknown.lua",
			"local mod = ...\n"
			"function mod:start()\n"
			"  mod:register_object_type('example:missing')\n"
			"end\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(!RunModBehaviorSandbox(path, schema, &behavior, &error), "unknown type fails");
		Check(
			error.find("behavior_unknown_object_type") != std::string::npos,
			"unknown type code",
			error
		);
		Check(error.find(".lua:") != std::string::npos, "unknown type path", error);
	}

	{
		const auto path = WriteScript(
			root,
			"duplicate.lua",
			"local mod = ...\n"
			"function mod:start()\n"
			"  mod:register_object_type('example:thing')\n"
			"  mod:register_object_type('example:thing')\n"
			"end\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(!RunModBehaviorSandbox(path, schema, &behavior, &error), "duplicate type fails");
		Check(
			error.find("behavior_duplicate_registration") != std::string::npos,
			"duplicate type code",
			error
		);
	}

	{
		const auto path = WriteScript(
			root,
			"bad_setter.lua",
			"local mod = ...\n"
			"function mod:start()\n"
			"  local thing = mod:register_object_type('example:thing')\n"
			"  thing:set_scale(0)\n"
			"end\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(!RunModBehaviorSandbox(path, schema, &behavior, &error), "bad setter fails");
		Check(error.find("behavior_bad_setter") != std::string::npos, "bad setter code", error);
	}

	{
		const auto path = WriteScript(
			root,
			"duplicate_callback.lua",
			"local mod = ...\n"
			"function mod:start()\n"
			"  local thing = mod:register_object_type('example:thing')\n"
			"  thing:on_tick(function() end)\n"
			"  thing:on_tick(function() end)\n"
			"end\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(!RunModBehaviorSandbox(path, schema, &behavior, &error), "duplicate callback fails");
		Check(
			error.find("behavior_duplicate_callback") != std::string::npos,
			"duplicate callback code",
			error
		);
	}

	std::filesystem::remove_all(root, ec);
	return failures == 0 ? 0 : 1;
}
