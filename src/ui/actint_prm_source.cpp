#include "../legacy/legacy_state.h"
#include "ui/actint_prm_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/actint.h"
#include "ui/embedded_source.h"
#include "ui/layout_source.h"

#include <cstddef>
#include <cstring>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>


namespace vangers::ui {
namespace {

bool g_source_prm_active = false;
std::string g_prm_parity_report = "not checked";

using TomlValue = toml::ordered_value;
using TomlTable = toml::ordered_table;

bool Fail(std::string *error, std::string message) {
	if (error != nullptr) {
		*error = std::move(message);
	}
	return false;
}

const TomlValue *Find(const TomlTable &table, std::string_view key) {
	const auto found = table.find(std::string(key));
	return found == table.end() ? nullptr : &found->second;
}

std::optional<int> GetInteger(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_integer()) {
		return std::nullopt;
	}
	return static_cast<int>(value->as_integer(std::nothrow));
}

std::string FormatErrors(const std::vector<toml::error_info> &errors) {
	std::string message;
	for (const toml::error_info &error : errors) {
		message += toml::format_error(error);
	}
	return message;
}

std::optional<std::vector<std::string>>
GetStringArray(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_array()) {
		return std::nullopt;
	}
	std::vector<std::string> result;
	for (const TomlValue &entry : value->as_array(std::nothrow)) {
		if (!entry.is_string()) {
			return std::nullopt;
		}
		result.push_back(entry.as_string(std::nothrow));
	}
	return result;
}

bool IsPrintableValue(std::string_view text) {
	if (text.size() >= ACI_MAX_PRM_LEN) {
		return false;
	}
	for (const char character : text) {
		if (character < 0x20 || character > 0x7e) {
			return false;
		}
	}
	return true;
}

struct ParameterRecord {
	int key = 0;
	std::vector<std::string> values;
};

bool BuildRecords(
	const TomlTable &root,
	std::string_view array_key,
	std::string_view key_field,
	int expected_values,
	std::vector<ParameterRecord> *records,
	std::string *error
) {
	const TomlValue *value = Find(root, array_key);
	if (value == nullptr || !value->is_array()) {
		return Fail(error, "source ActInt parameters have no " + std::string(array_key) + " array");
	}
	const auto &entries = value->as_array(std::nothrow);
	records->reserve(entries.size());
	std::set<int> keys;
	for (std::size_t index = 0; index < entries.size(); ++index) {
		const TomlValue &entry = entries[index];
		if (!entry.is_table()) {
			return Fail(
				error,
				std::string(array_key) + " entry " + std::to_string(index) + " is not a table"
			);
		}
		const TomlTable &table = entry.as_table(std::nothrow);
		const auto key = GetInteger(table, key_field);
		const auto values = GetStringArray(table, "params");
		if (!key || !values) {
			return Fail(
				error,
				std::string(array_key) + " entry " + std::to_string(index) +
					" is missing its key or params"
			);
		}
		if (static_cast<int>(values->size()) != expected_values) {
			return Fail(
				error,
				std::string(array_key) + " entry " + std::to_string(*key) + " has " +
					std::to_string(values->size()) + " params, expected " +
					std::to_string(expected_values)
			);
		}
		for (const std::string &field : *values) {
			if (!IsPrintableValue(field)) {
				return Fail(
					error,
					std::string(array_key) + " entry " + std::to_string(*key) +
						" has an invalid parameter value"
				);
			}
		}
		if (!keys.insert(*key).second) {
			return Fail(
				error, std::string(array_key) + " entry " + std::to_string(*key) + " is duplicated"
			);
		}
		records->push_back({*key, *values});
	}
	return true;
}

void ApplyItem(invItem *item, const ParameterRecord &record) {
	if (item->pData == nullptr) {
		item->alloc_prm();
	}
	std::memset(item->pData, 0, INV_ITEM_NUM_PARAMS * ACI_MAX_PRM_LEN);
	for (int index = 0; index < INV_ITEM_NUM_PARAMS; ++index) {
		const std::string &value = record.values[static_cast<std::size_t>(index)];
		std::memcpy(item->pData + index * ACI_MAX_PRM_LEN, value.data(), value.size());
	}
}

void ApplyMech(invMatrix *matrix, const ParameterRecord &record) {
	if (matrix->pData == nullptr) {
		matrix->alloc_prm();
	}
	std::memset(matrix->pData, 0, IM_NUM_PARAMS * ACI_MAX_PRM_LEN);
	for (int index = 0; index < IM_NUM_PARAMS; ++index) {
		const std::string &value = record.values[static_cast<std::size_t>(index)];
		std::memcpy(matrix->pData + index * ACI_MAX_PRM_LEN, value.data(), value.size());
	}
}

bool ApplyParameters(
	const std::vector<ParameterRecord> &items,
	const std::vector<ParameterRecord> &mechs,
	std::string *error
) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	for (const ParameterRecord &record : items) {
		invItem *item = vangers::legacy::act_int_dispatcher()->get_iitem(record.key);
		if (item == nullptr) {
			return Fail(
				error, "source item " + std::to_string(record.key) + " does not exist in ActInt"
			);
		}
		ApplyItem(item, record);
	}
	for (const ParameterRecord &record : mechs) {
		invMatrix *matrix = vangers::legacy::act_int_dispatcher()->get_imatrix(record.key);
		if (matrix == nullptr) {
			return Fail(
				error, "source matrix " + std::to_string(record.key) + " does not exist in ActInt"
			);
		}
		ApplyMech(matrix, record);
	}
	g_prm_parity_report = "ok";
	g_source_prm_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntParameters(std::string *error) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const std::string path = LayoutSourceRoot() + "/data/actint/parameters.lua";
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error,
			"cannot parse ActInt parameters " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "ActInt parameters root is not a table: " + path);
	}

	std::vector<ParameterRecord> items;
	if (!BuildRecords(
			document.as_table(std::nothrow), "items", "id", INV_ITEM_NUM_PARAMS, &items, error
		)) {
		return false;
	}
	std::vector<ParameterRecord> mechs;
	if (!BuildRecords(
			document.as_table(std::nothrow), "mechs", "type", IM_NUM_PARAMS, &mechs, error
		)) {
		return false;
	}
	return ApplyParameters(items, mechs, error);
}

bool SourceActIntParametersActive() {
	return g_source_prm_active;
}

std::string SourceActIntParametersParityReport() {
	return g_prm_parity_report;
}

} // namespace vangers::ui
