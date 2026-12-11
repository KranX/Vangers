#include "ui/actint_prm_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/actint.h"
#include "ui/actint_source_mode.h"
#include "ui/embedded_source.h"
#include "ui/layout_source.h"

#include <array>
#include <cstddef>
#include <cstring>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

extern actIntDispatcher *aScrDisp;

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

std::array<char, ACI_MAX_PRM_LEN> ExpectedSlot(const std::vector<std::string> &values, int index) {
	std::array<char, ACI_MAX_PRM_LEN> slot{};
	const std::string &value = values[static_cast<std::size_t>(index)];
	std::memcpy(slot.data(), value.data(), value.size());
	return slot;
}

std::string SlotText(const char *slot) {
	std::size_t length = 0;
	while (length < ACI_MAX_PRM_LEN && slot[length] != '\0') {
		++length;
	}
	return std::string(slot, length);
}

bool CheckSlot(
	const std::string &path,
	const char *compiled,
	const std::vector<std::string> &values,
	int index,
	std::string *report
) {
	const auto expected = ExpectedSlot(values, index);
	if (std::memcmp(compiled, expected.data(), ACI_MAX_PRM_LEN) == 0) {
		return true;
	}
	*report = path + ": source \"" + values[static_cast<std::size_t>(index)] + "\" != compiled \"" +
			  SlotText(compiled) + "\"";
	return false;
}

bool CompareItem(
	const std::string &path,
	invItem *item,
	const ParameterRecord &record,
	std::string *report
) {
	if (item->pData == nullptr) {
		*report = path + ": compiled parameters missing";
		return false;
	}
	for (int index = 0; index < INV_ITEM_NUM_PARAMS; ++index) {
		if (!CheckSlot(
				path + ".params[" + std::to_string(index) + "]",
				item->pData + index * ACI_MAX_PRM_LEN,
				record.values,
				index,
				report
			)) {
			return false;
		}
	}
	return true;
}

bool CompareMech(
	const std::string &path,
	invMatrix *matrix,
	const ParameterRecord &record,
	std::string *report
) {
	if (matrix->pData == nullptr) {
		*report = path + ": compiled parameters missing";
		return false;
	}
	for (int index = 0; index < IM_NUM_PARAMS; ++index) {
		if (!CheckSlot(
				path + ".params[" + std::to_string(index) + "]",
				matrix->pData + index * ACI_MAX_PRM_LEN,
				record.values,
				index,
				report
			)) {
			return false;
		}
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
	if (aScrDisp == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	for (const ParameterRecord &record : items) {
		invItem *item = aScrDisp->get_iitem(record.key);
		if (item == nullptr) {
			return Fail(
				error, "source item " + std::to_string(record.key) + " does not exist in ActInt"
			);
		}
		ApplyItem(item, record);
	}
	for (const ParameterRecord &record : mechs) {
		invMatrix *matrix = aScrDisp->get_imatrix(record.key);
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

bool ReplaceParameters(
	const std::vector<ParameterRecord> &items,
	const std::vector<ParameterRecord> &mechs,
	std::string *error
) {
	if (aScrDisp == nullptr || aScrDisp->i_itemList == nullptr ||
		aScrDisp->i_matrixList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}

	std::vector<invItem *> item_targets;
	item_targets.reserve(items.size());
	for (const ParameterRecord &record : items) {
		invItem *item = aScrDisp->get_iitem(record.key);
		if (item == nullptr) {
			return Fail(
				error, "source item " + std::to_string(record.key) + " does not exist in ActInt"
			);
		}
		item_targets.push_back(item);
	}

	std::vector<invMatrix *> mech_targets;
	mech_targets.reserve(mechs.size());
	for (const ParameterRecord &record : mechs) {
		invMatrix *matrix = aScrDisp->get_imatrix(record.key);
		if (matrix == nullptr) {
			return Fail(
				error,
				"source mech type " + std::to_string(record.key) + " does not exist in ActInt"
			);
		}
		mech_targets.push_back(matrix);
	}

	std::set<const void *> covered;
	for (const invItem *item : item_targets) {
		covered.insert(item);
	}
	for (const invMatrix *matrix : mech_targets) {
		covered.insert(matrix);
	}

	std::string parity = "ok";
	for (std::size_t index = 0; index < items.size() && parity == "ok"; ++index) {
		CompareItem(
			"items[" + std::to_string(items[index].key) + "]",
			item_targets[index],
			items[index],
			&parity
		);
	}
	for (std::size_t index = 0; index < mechs.size() && parity == "ok"; ++index) {
		CompareMech(
			"mechs[" + std::to_string(mechs[index].key) + "]",
			mech_targets[index],
			mechs[index],
			&parity
		);
	}

	int remaining_items = aScrDisp->i_itemList->Size;
	for (auto *item = static_cast<invItem *>(aScrDisp->i_itemList->first);
		item != nullptr && remaining_items > 0 && parity == "ok";
		item = static_cast<invItem *>(item->next), --remaining_items) {
		if (item->pData != nullptr && covered.find(item) == covered.end()) {
			parity = "items[" + std::to_string(item->ID) +
					 "]: compiled parameters are not present in source";
		}
	}
	int remaining_mechs = aScrDisp->i_matrixList->Size;
	for (auto *matrix = static_cast<invMatrix *>(aScrDisp->i_matrixList->first);
		matrix != nullptr && remaining_mechs > 0 && parity == "ok";
		matrix = static_cast<invMatrix *>(matrix->next), --remaining_mechs) {
		if (matrix->pData != nullptr && covered.find(matrix) == covered.end()) {
			parity = "mechs[" + std::to_string(matrix->type) +
					 "]: compiled parameters are not present in source";
		}
	}

	for (std::size_t index = 0; index < items.size(); ++index) {
		ApplyItem(item_targets[index], items[index]);
	}
	for (std::size_t index = 0; index < mechs.size(); ++index) {
		ApplyMech(mech_targets[index], mechs[index]);
	}

	g_prm_parity_report = parity;
	g_source_prm_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntParameters(std::string *error) {
	if (aScrDisp == nullptr) {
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
	if (ActIntSourceOnlyMode()) {
		return ApplyParameters(items, mechs, error);
	}
	return ReplaceParameters(items, mechs, error);
}

bool SourceActIntParametersActive() {
	return g_source_prm_active;
}

std::string SourceActIntParametersParityReport() {
	return g_prm_parity_report;
}

} // namespace vangers::ui
