#include "script/mod_schema_dump.h"

#include <toml.hpp>

#include <iostream>
#include <sstream>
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

vangers::script::CompiledModSchema MakeSchema() {
	using namespace vangers::script;
	CompiledModSchema schema;
	schema.name = "example";
	schema.version = "1.0.0";
	schema.requires = {"net.objects", "content"};
	schema.dependencies = {"base >= 1.0.0"};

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

	MultiplayerModeSchema mode;
	mode.name = "example:snake";
	mode.default_access = ModAccess::Owner;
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

} // namespace

int main() {
	using namespace vangers::script;

	const CompiledModSchema schema = MakeSchema();
	const std::string dump = DumpModSchemaToml(schema);
	Check(!dump.empty(), "dump is not empty");
	Check(dump == DumpModSchemaToml(schema), "dump is stable");

	std::istringstream input(dump);
	toml::value document;
	try {
		document = toml::parse(input, "dump.toml");
	} catch (const std::exception &error) {
		Check(false, "dump parses as TOML", error.what());
		return 1;
	}
	Check(document.is_table(), "dump is a table");
	const toml::table &table = document.as_table();
	const auto name = table.find("name");
	Check(name != table.end() && name->second.is_string(), "dump name");
	if (name != table.end() && name->second.is_string()) {
		Check(name->second.as_string() == "example", "dump name value");
	}
	const auto objects = table.find("object_types");
	Check(objects != table.end() && objects->second.is_array(), "dump object types");
	if (objects != table.end() && objects->second.is_array()) {
		Check(objects->second.as_array().size() == 1, "dump object type count");
	}
	const auto modes = table.find("multiplayer_modes");
	Check(modes != table.end() && modes->second.is_array(), "dump modes");
	if (modes != table.end() && modes->second.is_array()) {
		Check(modes->second.as_array().size() == 1, "dump mode count");
	}

	const std::string json = DumpModSchemaJson(schema);
	Check(!json.empty(), "json dump is not empty");
	Check(json == DumpModSchemaJson(schema), "json dump is stable");
	Check(json.find("\"name\": \"example\"") != std::string::npos, "json name");
	Check(json.find("\"object_types\": [") != std::string::npos, "json object types");
	Check(json.find("\"multiplayer_modes\": [") != std::string::npos, "json modes");
	Check(json.find("\"visible_to\": \"everyone\"") != std::string::npos, "json visibility");
	Check(json.find("\"default_access\": \"owner\"") != std::string::npos, "json access");

	return failures == 0 ? 0 : 1;
}
