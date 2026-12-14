#include "script/game_mode.h"
#include "script/mod_schema_compile.h"
#include "script/mod_schema_dump.h"
#include "script/type_registry.h"

#include <algorithm>
#include <cstdint>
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

vangers::script::CompiledModSchema MakeSchema() {
	using namespace vangers::script;
	CompiledModSchema schema;
	schema.name = "example";
	schema.version = "1.0.0";
	schema.requires = {"net.objects", "content"};

	ObjectTypeSchema checkpoint;
	checkpoint.name = "example:snake_checkpoint";
	checkpoint.visible_to = ObjectVisibility::Team;
	checkpoint.team = 3;
	PropertySchema index;
	index.name = "index";
	index.type = ObjectPropertyType::Int;
	index.min_value = 0;
	index.max_value = 63;
	index.required = true;
	checkpoint.properties.push_back(index);
	PropertySchema label;
	label.name = "label";
	label.type = ObjectPropertyType::Text;
	label.max_text_bytes = 64;
	checkpoint.properties.push_back(label);
	schema.object_types.push_back(checkpoint);

	ObjectTypeSchema progress;
	progress.name = "example:snake_progress";
	progress.visible_to = ObjectVisibility::Owner;
	PropertySchema expected;
	expected.name = "expected";
	expected.type = ObjectPropertyType::Int;
	expected.min_value = -1;
	expected.max_value = 63;
	progress.properties.push_back(expected);
	schema.object_types.push_back(progress);

	MultiplayerModeSchema mode;
	mode.name = "example:snake";
	mode.default_access = ModAccess::Owner;
	mode.slots.push_back(ObjectTypeSlot{"progress", "example:snake_progress"});
	mode.slots.push_back(ObjectTypeSlot{"checkpoint", "example:snake_checkpoint"});
	AccessEntry access;
	access.slot = "checkpoint";
	access.access.create = ModAccess::Host;
	access.access.update = ModAccess::Host;
	access.access.remove = ModAccess::Host;
	mode.access.push_back(access);
	SettingSchema setting;
	setting.name = "checkpoints_number";
	setting.type = ObjectPropertyType::Int;
	setting.min_value = 1;
	setting.max_value = 64;
	mode.settings.push_back(setting);
	schema.modes.push_back(mode);
	return schema;
}

} // namespace

int main() {
	using namespace vangers::script;

	{
		TypeRegistry types;
		GameModeRegistry modes;
		std::uint64_t hash = 0;
		std::string error;
		Check(
			CompileModSchema(MakeSchema(), &types, &modes, &hash, &error),
			"compile valid schema",
			error
		);
		Check(hash != 0, "compile computes mod schema hash");

		const TypeRecord *checkpoint = types.Find(TypeCategory::Object, "example:object/snake_checkpoint");
		Check(checkpoint != nullptr, "compiled checkpoint type");
		if (checkpoint != nullptr) {
			Check(checkpoint->version == 1, "compiled type version");
			Check(checkpoint->source_mod == "example", "compiled type source");
			Check(
				checkpoint->visible_to ==
						static_cast<std::uint8_t>(ObjectVisibility::Team) &&
					checkpoint->team == 3,
				"compiled type visibility and team"
			);
			Check(checkpoint->properties_schema.size() == 2, "compiled property count");
			Check(checkpoint->properties_schema[0].name == "index", "compiled int property");
			Check(
				checkpoint->properties_schema[1].type == ObjectPropertyType::Text,
				"compiled text property"
			);
		}

		const GameModeDefinition *mode = modes.Find("example:snake");
		Check(mode != nullptr, "compiled mode");
		if (mode != nullptr) {
			Check(mode->kind == "lua", "compiled mode kind");
			Check(mode->win_condition == "lua", "compiled mode win condition");
			Check(mode->version == 1, "compiled mode version");
			Check(mode->object_slots.size() == 2, "compiled mode slots");
			Check(mode->access_rules.size() == 1, "compiled mode access");
			Check(mode->settings.size() == 1, "compiled mode settings");
			Check(mode->checkpoint_object_type == "example:snake_checkpoint", "checkpoint slot type");
			if (!mode->settings.empty()) {
				Check(mode->settings[0].min_value == 1, "compiled setting min");
				Check(mode->settings[0].max_value == 64, "compiled setting max");
			}
			if (!mode->access_rules.empty()) {
				Check(
					mode->access_rules[0].create == GameModeAccess::Host,
					"compiled access rule"
				);
			}
		}

		Check(!types.IsSealed(), "compiled registry stays open");
		Check(types.Seal(&error), "seal compiled registry", error);
		const TypeRecord *sealed = types.Find(TypeCategory::Object, "example:object/snake_checkpoint");
		Check(sealed != nullptr && sealed->runtime_id != 0, "sealed compiled runtime id");
	}

	{
		CompiledModSchema first = MakeSchema();
		CompiledModSchema second = MakeSchema();
		std::reverse(second.object_types.begin(), second.object_types.end());
		std::reverse(second.object_types.front().properties.begin(), second.object_types.front().properties.end());
		std::reverse(second.modes.front().slots.begin(), second.modes.front().slots.end());
		Check(
			ComputeModSchemaHash(first) == ComputeModSchemaHash(second),
			"hash ignores declaration order"
		);
		second.object_types.front().properties.front().max_value = 64;
		Check(
			ComputeModSchemaHash(first) != ComputeModSchemaHash(second),
			"hash changes with schema data"
		);
	}

	{
		CompiledModSchema schema = MakeSchema();
		schema.object_types.front().properties.front().min_value = 64;
		schema.object_types.front().properties.front().max_value = 63;
		TypeRegistry types;
		GameModeRegistry modes;
		std::string error;
		Check(!CompileModSchema(schema, &types, &modes, nullptr, &error), "compile invalid schema fails");
		Check(error.find("mod_schema_bad_range") != std::string::npos, "compile diagnostic code", error);
	}

	{
		CompiledModSchema schema = MakeSchema();
		schema.object_types.front().name = "example:snake/checkpoint";
		for (ObjectTypeSlot &slot : schema.modes.front().slots) {
			if (slot.slot == "checkpoint") {
				slot.object_type_name = "example:snake/checkpoint";
			}
		}
		TypeRegistry types;
		GameModeRegistry modes;
		std::string error;
		Check(CompileModSchema(schema, &types, &modes, nullptr, &error), "compile slash name", error);
		Check(
			types.Find(TypeCategory::Object, "example:object/snake/checkpoint") != nullptr,
			"slash name keeps object segments"
		);
	}

	{
		CompiledModSchema schema = MakeSchema();
		const std::string dump = DumpModSchemaToml(schema);
		TypeRegistry types;
		GameModeRegistry modes;
		std::string error;
		Check(CompileModSchema(schema, &types, &modes, nullptr, &error), "compile for dump", error);
		Check(DumpModSchemaToml(schema) == dump, "compile does not change the dump");
	}

	return failures == 0 ? 0 : 1;
}
