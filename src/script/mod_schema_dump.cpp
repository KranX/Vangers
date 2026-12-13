#include "mod_schema_dump.h"

#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>

namespace vangers::script {
namespace {

std::string Quote(std::string_view text) {
	std::string result;
	result.push_back('"');
	for (const unsigned char character : text) {
		switch (character) {
		case '\\':
			result += "\\\\";
			break;
		case '"':
			result += "\\\"";
			break;
		case '\n':
			result += "\\n";
			break;
		case '\r':
			result += "\\r";
			break;
		case '\t':
			result += "\\t";
			break;
		default:
			if (character < 0x20) {
				static const char *hex = "0123456789abcdef";
				result += "\\u00";
				result.push_back(hex[(character >> 4) & 0xf]);
				result.push_back(hex[character & 0xf]);
			} else {
				result.push_back(static_cast<char>(character));
			}
			break;
		}
	}
	result.push_back('"');
	return result;
}

void WriteStringArray(
	std::ostringstream &output,
	const char *name,
	const std::vector<std::string> &values
) {
	output << name << " = [";
	for (std::size_t index = 0; index < values.size(); ++index) {
		if (index > 0) {
			output << ", ";
		}
		output << Quote(values[index]);
	}
	output << "]\n";
}

void WriteProperty(std::ostringstream &output, const PropertySchema &property) {
	output << "\n[[object_types.properties]]\n";
	output << "name = " << Quote(property.name) << "\n";
	output << "type = " << Quote(EntityStateFieldTypeName(property.type)) << "\n";
	if (property.type == EntityStateFieldType::Int) {
		output << "min = " << property.min_value << "\n";
		output << "max = " << property.max_value << "\n";
	} else if (property.type == EntityStateFieldType::Text) {
		output << "max_text = " << property.max_text_bytes << "\n";
	}
	if (property.required) {
		output << "required = true\n";
	}
	if (property.opaque) {
		output << "opaque = true\n";
	}
}

void WriteSetting(std::ostringstream &output, const SettingSchema &setting) {
	output << "\n[[multiplayer_modes.settings]]\n";
	output << "name = " << Quote(setting.name) << "\n";
	output << "type = " << Quote(EntityStateFieldTypeName(setting.type)) << "\n";
	if (setting.type == EntityStateFieldType::Int) {
		output << "min = " << setting.min_value << "\n";
		output << "max = " << setting.max_value << "\n";
	} else if (setting.type == EntityStateFieldType::Text) {
		output << "max_text = " << setting.max_text_bytes << "\n";
	}
}

} // namespace

std::string DumpModSchemaToml(const CompiledModSchema &schema) {
	CompiledModSchema normalized = schema;
	NormalizeModSchema(&normalized);

	std::ostringstream output;
	output << "schema = " << normalized.schema << "\n";
	output << "name = " << Quote(normalized.name) << "\n";
	output << "version = " << Quote(normalized.version) << "\n";
	output << "api = " << normalized.api << "\n";
	WriteStringArray(output, "requires", normalized.requires);
	WriteStringArray(output, "dependencies", normalized.dependencies);

	for (const ObjectTypeSchema &object : normalized.object_types) {
		output << "\n[[object_types]]\n";
		output << "name = " << Quote(object.name) << "\n";
		output << "version = " << object.version << "\n";
		output << "visible_to = " << Quote(ObjectVisibilityName(object.visible_to)) << "\n";
		if (object.team.has_value()) {
			output << "team = " << static_cast<int>(object.team.value()) << "\n";
		}
		for (const PropertySchema &property : object.properties) {
			WriteProperty(output, property);
		}
	}

	for (const MultiplayerModeSchema &mode : normalized.modes) {
		output << "\n[[multiplayer_modes]]\n";
		output << "name = " << Quote(mode.name) << "\n";
		output << "version = " << mode.version << "\n";
		output << "default_access = " << Quote(ModAccessName(mode.default_access)) << "\n";
		for (const ObjectTypeSlot &slot : mode.slots) {
			output << "\n[[multiplayer_modes.object_types]]\n";
			output << "slot = " << Quote(slot.slot) << "\n";
			output << "object_type = " << Quote(slot.object_type_name) << "\n";
		}
		for (const AccessEntry &entry : mode.access) {
			output << "\n[[multiplayer_modes.access]]\n";
			output << "slot = " << Quote(entry.slot) << "\n";
			output << "create = " << Quote(ModAccessName(entry.access.create)) << "\n";
			output << "update = " << Quote(ModAccessName(entry.access.update)) << "\n";
			output << "delete = " << Quote(ModAccessName(entry.access.remove)) << "\n";
		}
		for (const SettingSchema &setting : mode.settings) {
			WriteSetting(output, setting);
		}
	}

	return output.str();
}

} // namespace vangers::script
