#include "legacy_import.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <string>
#include <vector>

namespace vangers::core {
namespace {

std::string_view Trim(std::string_view text) {
	while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0) {
		text.remove_prefix(1);
	}
	while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0) {
		text.remove_suffix(1);
	}
	return text;
}

bool IsIdentifier(std::string_view text) {
	if (text.empty() ||
		(std::isalpha(static_cast<unsigned char>(text.front())) == 0 &&
		 text.front() != '_')) {
		return false;
	}
	for (char character : text) {
		const unsigned char value = static_cast<unsigned char>(character);
		if (std::isalnum(value) == 0 && character != '_') {
			return false;
		}
	}
	return true;
}

bool ParseInteger(std::string_view text, std::string *out) {
	std::size_t index = 0;
	bool negative = false;
	if (index < text.size() && text[index] == '-') {
		negative = true;
		++index;
	}
	std::string digits;
	bool hex = false;
	if (index + 1 < text.size() && text[index] == '0' &&
		(text[index + 1] == 'x' || text[index + 1] == 'X')) {
		hex = true;
		index += 2;
		digits = "0x";
	}
	if (index >= text.size()) {
		return false;
	}
	for (; index < text.size(); ++index) {
		const unsigned char value = static_cast<unsigned char>(text[index]);
		if (hex ? std::isxdigit(value) == 0 : std::isdigit(value) == 0) {
			return false;
		}
		digits.push_back(static_cast<char>(value));
	}
	if (digits.empty() || (hex && digits.size() == 2)) {
		return false;
	}
	*out = negative ? "-" + digits : digits;
	return true;
}

bool ParseString(std::string_view text, std::string *out) {
	if (text.size() < 2 || text.front() != '"' || text.back() != '"') {
		return false;
	}
	std::string value;
	for (std::size_t i = 1; i + 1 < text.size(); ++i) {
		const char character = text[i];
		if (character == '\\') {
			if (i + 2 >= text.size()) {
				return false;
			}
			const char escaped = text[++i];
			switch (escaped) {
			case 'n':
				value.push_back('\n');
				break;
			case 't':
				value.push_back('\t');
				break;
			case 'r':
				value.push_back('\r');
				break;
			case '\\':
				value.push_back('\\');
				break;
			case '"':
				value.push_back('"');
				break;
			default:
				return false;
			}
		} else if (character == '"') {
			return false;
		} else {
			value.push_back(character);
		}
	}
	*out = std::move(value);
	return true;
}

std::string LuaString(std::string_view value) {
	std::string result = "\"";
	for (char character : value) {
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
			result.push_back(character);
			break;
		}
	}
	result += '"';
	return result;
}

} // namespace

bool ImportLegacyDefines(std::string_view text, std::string *lua, std::string *error) {
	if (lua == nullptr) {
		if (error != nullptr) {
			*error = "legacy import output is null";
		}
		return false;
	}

	std::map<std::string, std::string> defines;
	std::size_t offset = 0;
	int line_number = 0;
	while (offset <= text.size()) {
		const std::size_t end = text.find('\n', offset);
		std::string_view line = end == std::string_view::npos
			? text.substr(offset)
			: text.substr(offset, end - offset);
		offset = end == std::string_view::npos ? text.size() + 1 : end + 1;
		++line_number;
		line = Trim(line);
		if (line.empty() || line.substr(0, 2) == "//" ||
			line.substr(0, 2) == "/*" || line.substr(0, 1) == "*") {
			continue;
		}
		constexpr std::string_view kDefine = "#define";
		if (line.substr(0, kDefine.size()) != kDefine) {
			continue;
		}
		line.remove_prefix(kDefine.size());
		line = Trim(line);
		const std::size_t name_end = line.find_first_of(" \t(");
		if (name_end == std::string_view::npos) {
			continue;
		}
		const std::string_view name = line.substr(0, name_end);
		if (!IsIdentifier(name)) {
			continue;
		}
		if (line[name_end] == '(') {
			// Function-like macro: not a data define.
			continue;
		}
		std::string_view value = Trim(line.substr(name_end));
		if (value.empty()) {
			continue;
		}
		const std::size_t comment = value.find("//");
		if (comment != std::string_view::npos) {
			value = Trim(value.substr(0, comment));
		}
		std::string converted;
		if (value.front() == '"') {
			std::string string_value;
			if (!ParseString(value, &string_value)) {
				if (error != nullptr) {
					*error = "malformed legacy string on line " +
							 std::to_string(line_number) + ": " + std::string(name);
				}
				return false;
			}
			converted = LuaString(string_value);
		} else if (!ParseInteger(value, &converted)) {
			continue;
		}
		if (defines.find(std::string(name)) != defines.end()) {
			if (error != nullptr) {
				*error = "duplicate legacy define on line " +
						 std::to_string(line_number) + ": " + std::string(name);
			}
			return false;
		}
		defines[std::string(name)] = converted;
	}

	lua->clear();
	lua->append("-- Generated by legacy_script_import.\n");
	lua->append("return {\n");
	for (const auto &entry : defines) {
		lua->append("\t");
		lua->append(entry.first);
		lua->append(" = ");
		lua->append(entry.second);
		lua->append(",\n");
	}
	lua->append("}\n");
	return true;
}

} // namespace vangers::core
