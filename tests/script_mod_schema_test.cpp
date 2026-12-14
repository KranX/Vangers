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

void ExpectInvalidPolicy(
	const vangers::script::CompiledModSchema &schema,
	const vangers::script::ModSchemaValidationPolicy &policy,
	const std::string &code,
	const std::string &name
) {
	using namespace vangers::script;
	ModSchemaDiagnostic diagnostic;
	const bool valid = ValidateModSchema(schema, &diagnostic, policy);
	Check(!valid, name);
	Check(diagnostic.code == code, name + " code", diagnostic.code);
}

void AddUniqueObjectTypes(
	vangers::script::CompiledModSchema &schema,
	std::size_t count
) {
	using namespace vangers::script;
	while (schema.object_types.size() < count) {
		ObjectTypeSchema object;
		object.name = "example:extra_" + std::to_string(schema.object_types.size());
		object.visible_to = ObjectVisibility::Everyone;
		schema.object_types.push_back(object);
	}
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
	Check(SchemaFieldTypeTag(EntityStateFieldType::Int) == 'i', "int type tag");
	Check(SchemaFieldTypeTag(EntityStateFieldType::Bool) == 'b', "bool type tag");
	Check(SchemaFieldTypeTag(EntityStateFieldType::Text) == 't', "text type tag");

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
		schema.schema = 1;
		ExpectInvalid(schema, "mod_schema_bad_schema", "bad schema version");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.api = 1;
		ExpectInvalid(schema, "mod_schema_bad_api", "bad api version");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.name = "Bad";
		ExpectInvalid(schema, "mod_schema_bad_mod_name", "bad mod name");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.version = "1.0";
		ExpectInvalid(schema, "mod_schema_bad_mod_version", "bad mod version");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		AddUniqueObjectTypes(schema, kMaxModObjectTypes + 1);
		ExpectInvalid(schema, "mod_schema_limit_exceeded", "object type limit");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		while (schema.modes.size() <= kMaxModModes) {
			MultiplayerModeSchema mode = schema.modes.front();
			mode.name = "example:mode_" + std::to_string(schema.modes.size());
			schema.modes.push_back(std::move(mode));
		}
		ExpectInvalid(schema, "mod_schema_limit_exceeded", "mode limit");
	}
	{
		ModSchemaValidationPolicy policy;
		policy.ext_types_enabled = false;
		ExpectInvalidPolicy(
			MakeValidSchema(),
			policy,
			"mod_schema_ext_objects_disabled",
			"ext types disabled"
		);
	}
	{
		ModSchemaValidationPolicy policy;
		policy.ext_types_enabled = false;
		CompiledModSchema schema = MakeValidSchema();
		schema.object_types.clear();
		schema.modes.clear();
		ModSchemaDiagnostic diagnostic;
		Check(
			ValidateModSchema(schema, &diagnostic, policy),
			"content-only schema with ext types disabled",
			diagnostic.message
		);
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
		for (std::size_t index = schema.object_types.front().properties.size();
			 index <= kMaxModProperties;
			 ++index) {
			PropertySchema property;
			property.name = "extra_" + std::to_string(index);
			property.type = EntityStateFieldType::Bool;
			schema.object_types.front().properties.push_back(std::move(property));
		}
		ExpectInvalid(schema, "mod_schema_limit_exceeded", "property limit");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.object_types.front().properties.front().type =
			static_cast<EntityStateFieldType>(99);
		ExpectInvalid(schema, "mod_schema_bad_property", "bad property type");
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
		schema.modes.front().version = 0;
		ExpectInvalid(schema, "mod_schema_bad_version", "bad mode version");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		while (schema.modes.front().slots.size() <= kMaxModeSlots) {
			ObjectTypeSlot slot;
			slot.slot = "extra_" + std::to_string(schema.modes.front().slots.size());
			slot.object_type_name = "example:snake_checkpoint";
			schema.modes.front().slots.push_back(std::move(slot));
		}
		ExpectInvalid(schema, "mod_schema_limit_exceeded", "slot limit");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.modes.front().slots.front().slot = "Bad";
		ExpectInvalid(schema, "mod_schema_bad_object_type_slot", "bad slot name");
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
		while (schema.modes.front().access.size() <= kMaxModeAccessRules) {
			schema.modes.front().access.push_back(schema.modes.front().access.front());
		}
		ExpectInvalid(schema, "mod_schema_limit_exceeded", "access limit");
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
		while (schema.modes.front().settings.size() <= kMaxModeSettings) {
			SettingSchema setting;
			setting.name = "extra_" + std::to_string(schema.modes.front().settings.size());
			setting.type = EntityStateFieldType::Bool;
			schema.modes.front().settings.push_back(std::move(setting));
		}
		ExpectInvalid(schema, "mod_schema_limit_exceeded", "setting limit");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.modes.front().settings.front().name = "Bad";
		ExpectInvalid(schema, "mod_schema_bad_setting", "bad setting name");
	}
	{
		CompiledModSchema schema = MakeValidSchema();
		schema.modes.front().settings.front().type =
			static_cast<EntityStateFieldType>(99);
		ExpectInvalid(schema, "mod_schema_bad_setting", "bad setting type");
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
		// 3.8 order: names of all object types and modes are checked before
		// visibility, properties, slots, access and settings.
		CompiledModSchema schema = MakeValidSchema();
		schema.object_types.front().visible_to = static_cast<ObjectVisibility>(99);
		schema.modes.front().name = "other:snake";
		ModSchemaDiagnostic diagnostic;
		Check(!ValidateModSchema(schema, &diagnostic), "order failure");
		Check(
			diagnostic.code == "mod_schema_bad_multiplayer_mode_name",
			"mode name is validated before visibility",
			diagnostic.code
		);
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
