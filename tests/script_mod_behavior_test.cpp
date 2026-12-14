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
	schema.requires = {"net.objects", "world.read"};
	schema.dependencies = {"dep >= 1.0.0"};
	ObjectTypeSchema object;
	object.name = "example:thing";
	object.visible_to = ObjectVisibility::Everyone;
	schema.object_types.push_back(object);
	return schema;
}

vangers::script::CompiledModSchema MakeModeSchema() {
	using namespace vangers::script;
	CompiledModSchema schema = MakeSchema();
	ObjectTypeSchema progress;
	progress.name = "example:progress";
	progress.visible_to = ObjectVisibility::Owner;
	schema.object_types.push_back(progress);
	MultiplayerModeSchema mode;
	mode.name = "example:mode";
	mode.slots.push_back(ObjectTypeSlot{"checkpoint", "example:thing"});
	mode.slots.push_back(ObjectTypeSlot{"progress", "example:progress"});
	SettingSchema hold;
	hold.name = "hold_ms";
	hold.type = ObjectPropertyType::Int;
	hold.min_value = 0;
	hold.max_value = 60000;
	mode.settings.push_back(hold);
	SettingSchema checkpoints;
	checkpoints.name = "checkpoints_number";
	checkpoints.type = ObjectPropertyType::Int;
	checkpoints.min_value = 1;
	checkpoints.max_value = 64;
	mode.settings.push_back(checkpoints);
	schema.modes.push_back(mode);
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
			"  assert(type(ctx.mods) == 'table')\n"
			"  assert(type(ctx.mods.dep) == 'table')\n"
			"  local nested_ok, nested_err = pcall(function() ctx.net.objects.x = 1 end)\n"
			"  assert(not nested_ok and tostring(nested_err):find('ctx_read_only') ~= nil, tostring(nested_ok) .. ' ' .. tostring(nested_err))\n"
			"  local objects_ok, objects_err = pcall(function() ctx.net.objects.create = 1 end)\n"
			"  assert(not objects_ok and tostring(objects_err):find('ctx_read_only') ~= nil)\n"
			"  local created, reason = ctx.net.objects.create('example:thing', {})\n"
			"  assert(created == nil and reason == 'not_available')\n"
			"  local ok, err = pcall(function() return ctx.ui end)\n"
			"  assert(not ok and tostring(err):find(\"requires 'ui'\") ~= nil, tostring(err))\n"
			"  local write_ok, write_err = pcall(function() ctx.name = 'other' end)\n"
			"  assert(not write_ok and tostring(write_err):find('ctx_read_only') ~= nil)\n"
			"  assert(vangers == nil, 'vangers must be hidden from mod behavior')\n"
			"  local mods_ok, mods_err = pcall(function() ctx.mods.dep = 1 end)\n"
			"  assert(not mods_ok and tostring(mods_err):find('ctx_read_only') ~= nil)\n"
			"  ctx.diagnostics.counter('shots')\n"
			"  ctx.diagnostics.counter('shots', 2)\n"
			"  ctx.diagnostics.metric('hold_ms', 12.5)\n"
			"  local report = ctx.diagnostics.report()\n"
			"  assert(report.counters.shots == 3, 'counter value')\n"
			"  assert(report.metrics.hold_ms == 12.5, 'metric value')\n"
			"  assert(report.events_dropped == 0 and report.callbacks_disabled == 0)\n"
			"  local snapshot = ctx.diagnostics.snapshot()\n"
			"  assert(snapshot.counters.shots == 3 and snapshot.metrics.hold_ms == 12.5)\n"
			"  local bad_ok = pcall(function() ctx.diagnostics.counter('Bad', 1) end)\n"
			"  assert(not bad_ok, 'invalid diagnostics name must fail')\n"
			"  ctx.diagnostics.reset()\n"
			"  local cleared = ctx.diagnostics.report()\n"
			"  assert(next(cleared.counters) == nil and next(cleared.metrics) == nil)\n"
			"  ctx.log('validation', 1, string.rep('x', 2048))\n"
			"  local log_ok, log_err = pcall(function()\n"
			"    ctx.log(setmetatable({}, { __tostring = function() error('bad_tostring') end }))\n"
			"  end)\n"
			"  assert(not log_ok and tostring(log_err):find('bad_tostring') ~= nil)\n"
			"end\n"
			"function mod:on_stop(ctx) end\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(RunModBehaviorSandbox(path, schema, &behavior, &error), "valid behavior", error);
		Check(behavior.has_start, "behavior has start");
		Check(behavior.has_stop, "behavior has stop");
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
			"valid_mode.lua",
			"local mod = ...\n"
			"function mod:start()\n"
			"  local mode = mod:register_multiplayer_mode('example:mode')\n"
			"  mode:set_title('Control Point')\n"
			"  mode:set_setting_default('hold_ms', 30000)\n"
			"  mode:set_setting_default('checkpoints_number', 3)\n"
			"  mode:on_start(function() end)\n"
			"  mode:on_finish(function() end)\n"
			"  mode:on_host_start(function() end)\n"
			"  local race = mode:use_checkpoint_race()\n"
			"  race:set_pass_radius(48)\n"
			"  race:set_spawn_radius(400)\n"
			"  race:set_spawn_ring_slots(8)\n"
			"  race:set_progress_field('expected')\n"
			"  race:set_checkpoint_model('Teleport')\n"
			"  race:set_checkpoint_scale(2.5)\n"
			"  race:set_start_message('Grab the checkpoints')\n"
			"  race:on_checkpoint(function() end)\n"
			"  race:on_finish(function() end)\n"
			"end\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(
			RunModBehaviorSandbox(path, MakeModeSchema(), &behavior, &error),
			"valid mode behavior",
			error
		);
		Check(behavior.modes.size() == 1, "registered mode count");
		if (!behavior.modes.empty()) {
			const BehaviorMultiplayerMode &mode = behavior.modes.front();
			Check(mode.name == "example:mode", "registered mode name");
			Check(mode.title == "Control Point", "registered mode title");
			Check(mode.driver == "checkpoint_race", "registered driver");
			Check(mode.has_start && mode.has_finish && mode.has_host_start, "mode callbacks");
			Check(mode.pass_radius == 48, "driver pass radius");
			Check(mode.spawn_radius == 400, "driver spawn radius");
			Check(mode.spawn_ring_slots == 8, "driver spawn ring slots");
			Check(mode.has_progress_field, "driver progress field");
			Check(mode.progress_field == "expected", "driver progress field value");
			Check(mode.checkpoint_model == "Teleport", "driver checkpoint model");
			Check(mode.start_message == "Grab the checkpoints", "driver start message");
			Check(mode.has_checkpoint_callback && mode.has_finish_callback, "driver callbacks");
			Check(mode.setting_defaults.size() == 2, "mode setting defaults");
			if (!mode.setting_defaults.empty()) {
				Check(mode.setting_defaults.front().is_set, "setting default set");
				Check(mode.setting_defaults.front().int_value == 30000, "setting default value");
			}
		}
	}

	{
		const auto path = WriteScript(
			root,
			"unknown_mode.lua",
			"local mod = ...\n"
			"function mod:start()\n"
			"  mod:register_multiplayer_mode('example:missing')\n"
			"end\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(
			!RunModBehaviorSandbox(path, MakeModeSchema(), &behavior, &error),
			"unknown mode fails"
		);
		Check(
			error.find("behavior_unknown_multiplayer_mode") != std::string::npos,
			"unknown mode code",
			error
		);
	}

	{
		const auto path = WriteScript(
			root,
			"unregistered_mode.lua",
			"local mod = ...\n"
			"function mod:start()\n"
			"end\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(
			!RunModBehaviorSandbox(path, MakeModeSchema(), &behavior, &error),
			"unregistered mode fails"
		);
		Check(
			error.find("behavior_unregistered_multiplayer_mode") != std::string::npos,
			"unregistered mode code",
			error
		);
		Check(error.find(".lua:") != std::string::npos, "unregistered mode path:line", error);
	}

	{
		const auto path = WriteScript(
			root,
			"missing_default.lua",
			"local mod = ...\n"
			"function mod:start()\n"
			"  mod:register_multiplayer_mode('example:mode')\n"
			"end\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(
			!RunModBehaviorSandbox(path, MakeModeSchema(), &behavior, &error),
			"missing setting default fails"
		);
		Check(
			error.find("behavior_missing_setting_default") != std::string::npos,
			"missing setting default code",
			error
		);
		Check(
			error.find(".lua:") != std::string::npos,
			"missing setting default path:line",
			error
		);
	}

	{
		const auto path = WriteScript(
			root,
			"bad_default.lua",
			"local mod = ...\n"
			"function mod:start()\n"
			"  local mode = mod:register_multiplayer_mode('example:mode')\n"
			"  mode:set_setting_default('hold_ms', 70000)\n"
			"end\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(
			!RunModBehaviorSandbox(path, MakeModeSchema(), &behavior, &error),
			"bad setting default fails"
		);
		Check(
			error.find("behavior_bad_setting_default") != std::string::npos,
			"bad setting default code",
			error
		);
	}

	{
		const auto path = WriteScript(
			root,
			"driver_conflict.lua",
			"local mod = ...\n"
			"function mod:start()\n"
			"  local mode = mod:register_multiplayer_mode('example:mode')\n"
			"  mode:set_setting_default('hold_ms', 30000)\n"
			"  mode:use_checkpoint_race()\n"
			"  mode:use_timed_race()\n"
			"end\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(
			!RunModBehaviorSandbox(path, MakeModeSchema(), &behavior, &error),
			"driver conflict fails"
		);
		Check(
			error.find("behavior_driver_conflict") != std::string::npos,
			"driver conflict code",
			error
		);
	}

	{
		const auto path = WriteScript(
			root,
			"missing_setter.lua",
			"local mod = ...\n"
			"function mod:start()\n"
			"  local mode = mod:register_multiplayer_mode('example:mode')\n"
			"  mode:set_setting_default('hold_ms', 30000)\n"
			"  mode:set_setting_default('checkpoints_number', 3)\n"
			"  mode:use_checkpoint_race()\n"
			"end\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(
			!RunModBehaviorSandbox(path, MakeModeSchema(), &behavior, &error),
			"driver missing setter fails"
		);
		Check(
			error.find("behavior_missing_setter") != std::string::npos,
			"driver missing setter code",
			error
		);
		Check(error.find(".lua:") != std::string::npos, "driver missing setter path:line", error);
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
			"bad_stop.lua",
			"local mod = ...\n"
			"function mod:start() end\n"
			"mod.on_stop = 42\n"
			"return mod\n"
		);
		CompiledModBehavior behavior;
		std::string error;
		Check(!RunModBehaviorSandbox(path, schema, &behavior, &error), "bad on_stop fails");
		Check(
			error.find("mod:on_stop") != std::string::npos,
			"bad on_stop message",
			error
		);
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
