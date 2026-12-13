#include "script/mod_schema.h"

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

vangers::script::CompiledModSchema MakeValidSchema() {
	using namespace vangers::script;
	CompiledModSchema schema;
	schema.name = "example";
	schema.version = "1.0.0";
	schema.requires = {"net.objects", "content"};

	ObjectTypeSchema checkpoint;
	checkpoint.name = "example:snake_checkpoint";
	checkpoint.visible_to = ObjectVisibility::Everyone;
	PropertySchema index;
	index.name = "index";
	index.type = EntityStateFieldType::Int;
	index.min_value = 0;
	index.max_value = 63;
	index.required = true;
	checkpoint.properties.push_back(index);
	schema.object_types.push_back(checkpoint);

	ObjectTypeSchema progress;
	progress.name = "example:snake_progress";
	progress.visible_to = ObjectVisibility::Owner;
	PropertySchema expected;
	expected.name = "expected";
	expected.type = EntityStateFieldType::Int;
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
	setting.type = EntityStateFieldType::Int;
	setting.min_value = 1;
	setting.max_value = 64;
	mode.settings.push_back(setting);
	schema.modes.push_back(mode);
	return schema;
}

void ExpectInvalid(
	const vangers::script::CompiledModSchema &schema,
	const std::string &code,
	const std::string &name
) {
	using namespace vangers::script;
	ModSchemaDiagnostic diagnostic;
	const bool valid = ValidateModSchema(schema, &diagnostic);
	Check(!valid, name);
	Check(diagnostic.code == code, name + " code", diagnostic.code);
}

} // namespace

int main() {
	using namespace vangers::script;

	Check(IsValidSchemaIdentifier("hold_ms"), "identifier");
	Check(!IsValidSchemaIdentifier("Hold"), "uppercase identifier");
	Check(!IsValidSchemaIdentifier("1hold"), "digit-first identifier");
	Check(IsValidObjectName("example:snake_checkpoint", "example"), "object name");
	Check(IsValidObjectName("example:snake/checkpoint", "example"), "object name with slash");
	Check(!IsValidObjectName("other:snake_checkpoint", "example"), "wrong namespace");
	Check(!IsValidObjectName("example:", "example"), "empty object segment");
	Check(!IsValidObjectName("example:snake//checkpoint", "example"), "empty middle segment");
	Check(IsReservedPropertyName("visible_to"), "reserved property");
	Check(!IsReservedPropertyName("index"), "normal property");
	Check(IsReservedSettingName("time_ms"), "reserved setting");
	Check(!IsReservedSettingName("hold_ms"), "normal setting");

	ObjectVisibility visibility = ObjectVisibility::SameWorld;
	Check(ParseObjectVisibility("everyone", &visibility), "parse everyone");
	Check(visibility == ObjectVisibility::Everyone, "parsed everyone");
	Check(!ParseObjectVisibility("global", &visibility), "unknown visibility");
	ModAccess access = ModAccess::Owner;
	Check(ParseModAccess("host", &access), "parse host");
	Check(access == ModAccess::Host, "parsed host");
	Check(!ParseModAccess("shared", &access), "unknown access");

	{
		const CompiledModSchema schema = MakeValidSchema();
		ModSchemaDiagnostic diagnostic;
		Check(ValidateModSchema(schema, &diagnostic), "valid schema", diagnostic.message);
	}

	{
		CompiledModSchema schema = MakeValidSchema();
		schema.object_types.push_back(schema.object_types.front());
		ExpectInvalid(schema, "mod_schema_duplicate_object_type", "duplicate object type");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.object_types.front().name = "other:snake_checkpoint";
		ExpectInvalid(schema, "mod_schema_bad_object_type_name", "bad object type name");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.object_types.front().version = 0;
		ExpectInvalid(schema, "mod_schema_bad_version", "bad object version");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.object_types.front().visible_to = static_cast<ObjectVisibility>(99);
		ExpectInvalid(schema, "mod_schema_bad_visible_to", "bad visibility");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.object_types.front().team = 3;
		ExpectInvalid(schema, "mod_schema_bad_team", "team without team visibility");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.object_types.front().visible_to = ObjectVisibility::Team;
		schema.object_types.front().team = 32;
		ExpectInvalid(schema, "mod_schema_bad_team", "team out of range");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.object_types.front().properties.push_back(schema.object_types.front().properties.front());
		ExpectInvalid(schema, "mod_schema_duplicate_property", "duplicate property");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.object_types.front().properties.front().name = "Bad";
		ExpectInvalid(schema, "mod_schema_bad_property", "bad property name");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.object_types.front().properties.front().name = "visible_to";
		ExpectInvalid(schema, "mod_schema_reserved_property", "reserved property");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.object_types.front().properties.front().min_value = 64;
		schema.object_types.front().properties.front().max_value = 63;
		ExpectInvalid(schema, "mod_schema_bad_range", "bad int range");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.object_types.front().properties.front().type = EntityStateFieldType::Text;
		schema.object_types.front().properties.front().max_text_bytes = 0;
		ExpectInvalid(schema, "mod_schema_bad_range", "bad text range");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.modes.push_back(schema.modes.front());
		ExpectInvalid(schema, "mod_schema_duplicate_multiplayer_mode", "duplicate mode");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.modes.front().name = "other:snake";
		ExpectInvalid(schema, "mod_schema_bad_multiplayer_mode_name", "bad mode name");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.modes.front().slots.front().object_type_name = "example:missing";
		ExpectInvalid(schema, "mod_schema_unknown_object_type", "unknown object type slot");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.modes.front().slots.push_back(schema.modes.front().slots.front());
		ExpectInvalid(schema, "mod_schema_duplicate_object_type_slot", "duplicate object type slot");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.modes.front().access.front().slot = "missing";
		ExpectInvalid(schema, "mod_schema_unknown_slot", "unknown access slot");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.modes.front().access.push_back(schema.modes.front().access.front());
		ExpectInvalid(schema, "mod_schema_duplicate_access", "duplicate access");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.modes.front().access.front().access.create = static_cast<ModAccess>(99);
		ExpectInvalid(schema, "mod_schema_bad_access", "bad access");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.modes.front().settings.push_back(schema.modes.front().settings.front());
		ExpectInvalid(schema, "mod_schema_duplicate_setting", "duplicate setting");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.modes.front().settings.front().name = "time_ms";
		ExpectInvalid(schema, "mod_schema_reserved_setting", "reserved setting");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.modes.front().settings.front().min_value = 65;
		schema.modes.front().settings.front().max_value = 64;
		ExpectInvalid(schema, "mod_schema_bad_range", "bad setting range");
	}

	{
		CompiledModSchema schema = MakeValidSchema();
		NormalizeModSchema(&schema);
		Check(schema.requires.front() == "content", "requires sorted");
		Check(
			schema.object_types.front().name == "example:snake_checkpoint",
			"object types sorted"
		);
		Check(
			schema.modes.front().slots.front().slot == "checkpoint",
			"slots sorted"
		);
		Check(schema.modes.front().access.front().slot == "checkpoint", "access sorted");
	}

	return failures == 0 ? 0 : 1;
}
