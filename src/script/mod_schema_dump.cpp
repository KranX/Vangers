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

std::string JsonQuote(std::string_view text) {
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

void WriteJsonStringArray(
	std::ostringstream &output,
	const std::vector<std::string> &values
) {
	output << '[';
	for (std::size_t index = 0; index < values.size(); ++index) {
		if (index > 0) {
			output << ", ";
		}
		output << JsonQuote(values[index]);
	}
	output << ']';
}

void WriteJsonProperty(std::ostringstream &output, const PropertySchema &property) {
	output << "{\"name\": " << JsonQuote(property.name)
		   << ", \"type\": " << JsonQuote(EntityStateFieldTypeName(property.type));
	if (property.type == EntityStateFieldType::Int) {
		output << ", \"min\": " << property.min_value << ", \"max\": " << property.max_value;
	} else if (property.type == EntityStateFieldType::Text) {
		output << ", \"max_text\": " << property.max_text_bytes;
	}
	if (property.required) {
		output << ", \"required\": true";
	}
	if (property.opaque) {
		output << ", \"opaque\": true";
	}
	output << '}';
}

void WriteJsonSetting(std::ostringstream &output, const SettingSchema &setting) {
	output << "{\"name\": " << JsonQuote(setting.name)
		   << ", \"type\": " << JsonQuote(EntityStateFieldTypeName(setting.type));
	if (setting.type == EntityStateFieldType::Int) {
		output << ", \"min\": " << setting.min_value << ", \"max\": " << setting.max_value;
	} else if (setting.type == EntityStateFieldType::Text) {
		output << ", \"max_text\": " << setting.max_text_bytes;
	}
	output << '}';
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

std::string DumpModSchemaJson(const CompiledModSchema &schema) {
	CompiledModSchema normalized = schema;
	NormalizeModSchema(&normalized);

	std::ostringstream output;
	output << "{\n";
	output << "  \"schema\": " << normalized.schema << ",\n";
	output << "  \"name\": " << JsonQuote(normalized.name) << ",\n";
	output << "  \"version\": " << JsonQuote(normalized.version) << ",\n";
	output << "  \"api\": " << normalized.api << ",\n";
	output << "  \"requires\": ";
	WriteJsonStringArray(output, normalized.requires);
	output << ",\n  \"dependencies\": ";
	WriteJsonStringArray(output, normalized.dependencies);
	output << ",\n  \"object_types\": [";
	for (std::size_t index = 0; index < normalized.object_types.size(); ++index) {
		const ObjectTypeSchema &object = normalized.object_types[index];
		output << (index == 0 ? "\n" : ",\n");
		output << "    {\n";
		output << "      \"name\": " << JsonQuote(object.name) << ",\n";
		output << "      \"version\": " << object.version << ",\n";
		output << "      \"visible_to\": " << JsonQuote(ObjectVisibilityName(object.visible_to));
		if (object.team.has_value()) {
			output << ",\n      \"team\": " << static_cast<int>(object.team.value());
		}
		output << ",\n      \"properties\": [";
		for (std::size_t property_index = 0; property_index < object.properties.size();
			 ++property_index) {
			output << (property_index == 0 ? "\n        " : ",\n        ");
			WriteJsonProperty(output, object.properties[property_index]);
		}
		if (!object.properties.empty()) {
			output << '\n' << "      ";
		}
		output << "]\n    }";
	}
	if (!normalized.object_types.empty()) {
		output << '\n' << "  ";
	}
	output << "],\n  \"multiplayer_modes\": [";
	for (std::size_t index = 0; index < normalized.modes.size(); ++index) {
		const MultiplayerModeSchema &mode = normalized.modes[index];
		output << (index == 0 ? "\n" : ",\n");
		output << "    {\n";
		output << "      \"name\": " << JsonQuote(mode.name) << ",\n";
		output << "      \"version\": " << mode.version << ",\n";
		output << "      \"default_access\": " << JsonQuote(ModAccessName(mode.default_access))
			   << ",\n";
		output << "      \"object_types\": [";
		for (std::size_t slot_index = 0; slot_index < mode.slots.size(); ++slot_index) {
			const ObjectTypeSlot &slot = mode.slots[slot_index];
			output << (slot_index == 0 ? "\n        " : ",\n        ");
			output << "{\"slot\": " << JsonQuote(slot.slot)
				   << ", \"object_type\": " << JsonQuote(slot.object_type_name) << '}';
		}
		if (!mode.slots.empty()) {
			output << '\n' << "      ";
		}
		output << "],\n      \"access\": [";
		for (std::size_t access_index = 0; access_index < mode.access.size(); ++access_index) {
			const AccessEntry &entry = mode.access[access_index];
			output << (access_index == 0 ? "\n        " : ",\n        ");
			output << "{\"slot\": " << JsonQuote(entry.slot)
				   << ", \"create\": " << JsonQuote(ModAccessName(entry.access.create))
				   << ", \"update\": " << JsonQuote(ModAccessName(entry.access.update))
				   << ", \"delete\": " << JsonQuote(ModAccessName(entry.access.remove)) << '}';
		}
		if (!mode.access.empty()) {
			output << '\n' << "      ";
		}
		output << "],\n      \"settings\": [";
		for (std::size_t setting_index = 0; setting_index < mode.settings.size();
			 ++setting_index) {
			output << (setting_index == 0 ? "\n        " : ",\n        ");
			WriteJsonSetting(output, mode.settings[setting_index]);
		}
		if (!mode.settings.empty()) {
			output << '\n' << "      ";
		}
		output << "]\n    }";
	}
	if (!normalized.modes.empty()) {
		output << '\n' << "  ";
	}
	output << "]\n}\n";
	return output.str();
}

} // namespace vangers::script
