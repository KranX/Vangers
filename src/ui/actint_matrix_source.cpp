#include "ui/actint_matrix_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/a_consts.h"
#include "actint/actint.h"
#include "ui/actint_source_mode.h"
#include "ui/embedded_source.h"
#include "ui/layout_source.h"

#include <cstddef>
#include <cstring>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

extern actIntDispatcher *aScrDisp;

namespace vangers::ui {
namespace {

bool g_source_matrices_active = false;
std::string g_matrices_parity_report = "not checked";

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

std::optional<std::string> GetString(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_string()) {
		return std::nullopt;
	}
	return value->as_string(std::nothrow);
}

std::vector<int> GetIntArray(const TomlTable &table, std::string_view key) {
	std::vector<int> result;
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_array()) {
		return result;
	}
	const auto &array = value->as_array(std::nothrow);
	result.reserve(array.size());
	for (const TomlValue &entry : array) {
		if (!entry.is_integer()) {
			return {};
		}
		result.push_back(static_cast<int>(entry.as_integer(std::nothrow)));
	}
	return result;
}

std::vector<std::string> GetStringArray(const TomlTable &table, std::string_view key) {
	std::vector<std::string> result;
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_array()) {
		return result;
	}
	const auto &array = value->as_array(std::nothrow);
	result.reserve(array.size());
	for (const TomlValue &entry : array) {
		if (!entry.is_string()) {
			return {};
		}
		result.push_back(entry.as_string(std::nothrow));
	}
	return result;
}

const toml::ordered_value::array_type *GetTableArray(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_array()) {
		return nullptr;
	}
	return &value->as_array(std::nothrow);
}

std::string FormatErrors(const std::vector<toml::error_info> &errors) {
	std::string message;
	for (const toml::error_info &error : errors) {
		message += toml::format_error(error);
	}
	return message;
}

char *CopyString(std::string_view text) {
	char *copy = new char[text.size() + 1];
	std::memcpy(copy, text.data(), text.size());
	copy[text.size()] = '\0';
	return copy;
}

struct MatrixSource {
	std::string list;
	int index = 0;
	int internal_id = 0;
	int type = 0;
	int flags = 0;
	int size_x = 0;
	int size_y = 0;
	int screen_x = 0;
	int screen_y = 0;
	int anchor = 0;
	int screen_size_x = 0;
	int screen_size_y = 0;
	int max_load = 1;
	std::optional<std::string> mech_name;
	std::optional<std::string> back_bml;
	std::vector<std::string> avi_ids;
	std::vector<int> cell_types;
	std::vector<int> slot_types;
	std::vector<int> slot_numbers;
};

bool BuildMatrixSource(
	const TomlTable &record,
	std::size_t index,
	MatrixSource *matrix,
	std::string *error
) {
	const auto list = GetString(record, "list");
	const auto record_index = GetInteger(record, "index");
	const auto internal_id = GetInteger(record, "internal_id");
	const auto type = GetInteger(record, "type");
	const auto flags = GetInteger(record, "flags");
	const auto size_x = GetInteger(record, "size_x");
	const auto size_y = GetInteger(record, "size_y");
	const auto screen_x = GetInteger(record, "screen_x");
	const auto screen_y = GetInteger(record, "screen_y");
	const auto anchor = GetInteger(record, "anchor");
	const auto screen_size_x = GetInteger(record, "screen_size_x");
	const auto screen_size_y = GetInteger(record, "screen_size_y");
	const auto max_load = GetInteger(record, "max_load");
	if (!list || !record_index || !internal_id || !type || !flags || !size_x || !size_y ||
		!screen_x || !screen_y || !anchor || !screen_size_x || !screen_size_y || !max_load) {
		return Fail(error, "invMatrix " + std::to_string(index) + " is missing a field");
	}
	if (*list != "matrix" && *list != "imatrix") {
		return Fail(error, "invMatrix " + std::to_string(index) + " has an unknown list");
	}
	if (*record_index < 0) {
		return Fail(error, "invMatrix " + std::to_string(*record_index) + " has an invalid index");
	}
	if (*size_x <= 0 || *size_y <= 0 || *size_x > 64 || *size_y > 64) {
		return Fail(error, "invMatrix " + std::to_string(index) + " has an invalid size");
	}
	const int cell_count = *size_x * *size_y;
	matrix->cell_types = GetIntArray(record, "cell_types");
	matrix->slot_types = GetIntArray(record, "slot_types");
	matrix->slot_numbers = GetIntArray(record, "slot_numbers");
	if (static_cast<int>(matrix->cell_types.size()) != cell_count ||
		static_cast<int>(matrix->slot_types.size()) != cell_count ||
		static_cast<int>(matrix->slot_numbers.size()) != cell_count) {
		return Fail(
			error, "invMatrix " + std::to_string(*internal_id) + " has an invalid cell grid"
		);
	}
	matrix->list = *list;
	matrix->index = *record_index;
	matrix->internal_id = *internal_id;
	matrix->type = *type;
	matrix->flags = *flags;
	matrix->size_x = *size_x;
	matrix->size_y = *size_y;
	matrix->screen_x = *screen_x;
	matrix->screen_y = *screen_y;
	matrix->anchor = *anchor;
	matrix->screen_size_x = *screen_size_x;
	matrix->screen_size_y = *screen_size_y;
	matrix->max_load = *max_load;
	if (const auto mech_name = GetString(record, "mech_name")) {
		matrix->mech_name = *mech_name;
	}
	if (const auto back_bml = GetString(record, "back_bml")) {
		matrix->back_bml = *back_bml;
	}
	matrix->avi_ids = GetStringArray(record, "avi_ids");
	return true;
}

iList *MatrixList(const std::string &name) {
	if (name == "matrix") {
		return aScrDisp->matrixList;
	}
	return aScrDisp->i_matrixList;
}

invMatrix *BuildMatrix(const MatrixSource &source) {
	auto *matrix = new invMatrix(source.size_x, source.size_y);
	matrix->internalID = source.internal_id;
	matrix->type = source.type;
	matrix->flags = source.flags;
	matrix->SizeX = source.size_x;
	matrix->SizeY = source.size_y;
	matrix->ScreenX = source.screen_x;
	matrix->ScreenY = source.screen_y;
	matrix->anchor = static_cast<unsigned int>(source.anchor);
	matrix->ScreenSizeX = source.screen_size_x;
	matrix->ScreenSizeY = source.screen_size_y;
	matrix->maxLoad = source.max_load;
	if (source.mech_name) {
		matrix->mech_name = CopyString(*source.mech_name);
	}
	if (source.back_bml) {
		matrix->back = new bmlObject;
		matrix->back->name = CopyString(*source.back_bml);
	}
	if (!source.avi_ids.empty()) {
		matrix->numAviIDs = static_cast<int>(source.avi_ids.size());
		matrix->avi_ids = new char *[matrix->numAviIDs];
		for (int index = 0; index < matrix->numAviIDs; ++index) {
			matrix->avi_ids[index] = CopyString(source.avi_ids[index]);
		}
	}
	const int cell_count = source.size_x * source.size_y;
	for (int index = 0; index < cell_count; ++index) {
		matrix->matrix[index]->type = source.cell_types[index];
		matrix->matrix[index]->slotType = source.slot_types[index];
		matrix->matrix[index]->slotNumber = source.slot_numbers[index];
	}
	return matrix;
}

bool CheckInt(const std::string &path, int source, int compiled, std::string *report) {
	if (source == compiled) {
		return true;
	}
	*report =
		path + ": source " + std::to_string(source) + " != compiled " + std::to_string(compiled);
	return false;
}

bool CheckString(
	const std::string &path,
	const std::string &source,
	const char *compiled,
	std::string *report
) {
	const std::string compiled_text = compiled != nullptr ? compiled : "";
	if (source == compiled_text) {
		return true;
	}
	*report = path + ": source \"" + source + "\" != compiled \"" + compiled_text + "\"";
	return false;
}

bool CheckOptionalString(
	const std::string &path,
	const std::optional<std::string> &source,
	const char *compiled,
	std::string *report
) {
	if (!source) {
		if (compiled == nullptr) {
			return true;
		}
		*report = path + ": source has no value but compiled is \"" + std::string(compiled) + "\"";
		return false;
	}
	return CheckString(path, *source, compiled, report);
}

bool CompareMatrix(const MatrixSource &source, const invMatrix *compiled, std::string *report) {
	const std::string path = "matrices." + source.list + "[" + std::to_string(source.index) + "]";
	if (!CheckInt(path + ".internal_id", source.internal_id, compiled->internalID, report) ||
		!CheckInt(path + ".type", source.type, compiled->type, report) ||
		!CheckInt(path + ".flags", source.flags, compiled->flags, report) ||
		!CheckInt(path + ".size_x", source.size_x, compiled->SizeX, report) ||
		!CheckInt(path + ".size_y", source.size_y, compiled->SizeY, report) ||
		!CheckInt(path + ".screen_x", source.screen_x, compiled->ScreenX, report) ||
		!CheckInt(path + ".screen_y", source.screen_y, compiled->ScreenY, report) ||
		!CheckInt(path + ".anchor", source.anchor, static_cast<int>(compiled->anchor), report) ||
		!CheckInt(path + ".screen_size_x", source.screen_size_x, compiled->ScreenSizeX, report) ||
		!CheckInt(path + ".screen_size_y", source.screen_size_y, compiled->ScreenSizeY, report) ||
		!CheckInt(path + ".max_load", source.max_load, compiled->maxLoad, report) ||
		!CheckOptionalString(path + ".mech_name", source.mech_name, compiled->mech_name, report) ||
		!CheckOptionalString(
			path + ".back_bml",
			source.back_bml,
			compiled->back != nullptr ? compiled->back->name : nullptr,
			report
		)) {
		return false;
	}
	if (source.avi_ids.size() != static_cast<std::size_t>(compiled->numAviIDs)) {
		*report = path + ".avi_ids: source count does not match the compiled matrix";
		return false;
	}
	for (std::size_t index = 0; index < source.avi_ids.size(); ++index) {
		if (!CheckString(
				path + ".avi_ids[" + std::to_string(index) + "]",
				source.avi_ids[index],
				compiled->avi_ids[index],
				report
			)) {
			return false;
		}
	}
	const int cell_count = source.size_x * source.size_y;
	if (compiled->SizeX != source.size_x || compiled->SizeY != source.size_y ||
		compiled->matrix == nullptr) {
		*report = path + ".cells: compiled matrix size differs from the source";
		return false;
	}
	for (int index = 0; index < cell_count; ++index) {
		const invMatrixCell *cell = compiled->matrix[index];
		if (!CheckInt(
				path + ".cell_types[" + std::to_string(index) + "]",
				source.cell_types[index],
				cell->type,
				report
			) ||
			!CheckInt(
				path + ".slot_types[" + std::to_string(index) + "]",
				source.slot_types[index],
				cell->slotType,
				report
			) ||
			!CheckInt(
				path + ".slot_numbers[" + std::to_string(index) + "]",
				source.slot_numbers[index],
				cell->slotNumber,
				report
			)) {
			return false;
		}
	}
	return true;
}

bool FindCompiledMatrix(
	const std::string &list_name,
	int index,
	invMatrix **matrix,
	std::string *error
) {
	iList *list = MatrixList(list_name);
	if (index < 0 || index >= list->Size) {
		return Fail(
			error,
			"compiled " + list_name + " matrix index " + std::to_string(index) + " is out of range"
		);
	}
	invMatrix *candidate = static_cast<invMatrix *>(list->first);
	for (int current = 0; current < index && candidate != nullptr; ++current) {
		candidate = static_cast<invMatrix *>(candidate->next);
	}
	if (candidate == nullptr) {
		return Fail(
			error, "compiled " + list_name + " matrix index " + std::to_string(index) + " is null"
		);
	}
	*matrix = candidate;
	return true;
}

bool CreateMatrices(const std::vector<MatrixSource> &sources, std::string *error) {
	if (aScrDisp == nullptr || aScrDisp->matrixList == nullptr ||
		aScrDisp->i_matrixList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	int game_index = 0;
	int iscreen_index = 0;
	for (const MatrixSource &source : sources) {
		int *expected = nullptr;
		iList *list = nullptr;
		if (source.list == "matrix") {
			expected = &game_index;
			list = aScrDisp->matrixList;
		} else if (source.list == "imatrix") {
			expected = &iscreen_index;
			list = aScrDisp->i_matrixList;
		} else {
			return Fail(error, "matrix " + std::to_string(source.index) + " has an unknown list");
		}
		if (source.index != *expected) {
			return Fail(
				error,
				"matrix list order is not contiguous at " + source.list + "[" +
					std::to_string(source.index) + "]"
			);
		}
		list->connect(BuildMatrix(source));
		++*expected;
	}
	g_matrices_parity_report = "ok";
	g_source_matrices_active = true;
	return true;
}

bool ReplaceMatrices(const std::vector<MatrixSource> &sources, std::string *error) {
	if (aScrDisp == nullptr || aScrDisp->matrixList == nullptr ||
		aScrDisp->i_matrixList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const int compiled_count = aScrDisp->matrixList->Size + aScrDisp->i_matrixList->Size;
	if (static_cast<int>(sources.size()) != compiled_count) {
		return Fail(
			error,
			"source matrix count " + std::to_string(sources.size()) +
				" does not match the compiled count " + std::to_string(compiled_count)
		);
	}
	std::vector<std::unique_ptr<invMatrix>> built;
	built.reserve(sources.size());
	std::vector<invMatrix *> targets;
	targets.reserve(sources.size());
	std::set<std::pair<std::string, int>> keys;
	for (const MatrixSource &source : sources) {
		if (!keys.insert({source.list, source.index}).second) {
			return Fail(
				error,
				"invMatrix " + source.list + "[" + std::to_string(source.index) + "] is duplicated"
			);
		}
		invMatrix *matrix = nullptr;
		if (!FindCompiledMatrix(source.list, source.index, &matrix, error)) {
			return false;
		}
		if (matrix->back != nullptr && matrix->back->frames != nullptr) {
			return Fail(error, "ActInt matrices must be replaced before init");
		}
		if (matrix->items != nullptr && matrix->items->Size != 0) {
			return Fail(error, "ActInt matrix prototypes must be empty before init");
		}
		targets.push_back(matrix);
		built.emplace_back(BuildMatrix(source));
	}

	std::string parity = "ok";
	for (std::size_t index = 0; index < sources.size() && parity == "ok"; ++index) {
		CompareMatrix(sources[index], targets[index], &parity);
	}

	using std::swap;
	for (std::size_t index = 0; index < sources.size(); ++index) {
		invMatrix *matrix = targets[index];
		invMatrix *source = built[index].get();
		swap(matrix->internalID, source->internalID);
		swap(matrix->type, source->type);
		swap(matrix->flags, source->flags);
		swap(matrix->SizeX, source->SizeX);
		swap(matrix->SizeY, source->SizeY);
		swap(matrix->ScreenX, source->ScreenX);
		swap(matrix->ScreenY, source->ScreenY);
		swap(matrix->anchor, source->anchor);
		swap(matrix->ScreenSizeX, source->ScreenSizeX);
		swap(matrix->ScreenSizeY, source->ScreenSizeY);
		swap(matrix->maxLoad, source->maxLoad);
		swap(matrix->mech_name, source->mech_name);
		swap(matrix->back, source->back);
		swap(matrix->numAviIDs, source->numAviIDs);
		swap(matrix->avi_ids, source->avi_ids);
		swap(matrix->matrix, source->matrix);
		swap(matrix->matrix_heap, source->matrix_heap);
	}
	built.clear();
	g_matrices_parity_report = parity;
	g_source_matrices_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntMatrices(bool russian, bool low_res, std::string *error) {
	if (aScrDisp == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const std::string variant = std::string(low_res ? "low_" : "high_") + (russian ? "ru" : "en");
	const std::string path = LayoutSourceRoot() + "/data/actint/matrices/" + variant + ".lua";
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error,
			"cannot parse ActInt matrix source " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "ActInt matrix source root is not a table: " + path);
	}
	const auto *records = GetTableArray(document.as_table(std::nothrow), "matrices");
	if (records == nullptr || records->empty()) {
		return Fail(error, "ActInt matrix source has no matrices: " + path);
	}
	std::vector<MatrixSource> sources;
	sources.reserve(records->size());
	for (std::size_t index = 0; index < records->size(); ++index) {
		const TomlValue &entry = (*records)[index];
		if (!entry.is_table()) {
			return Fail(error, "ActInt matrix entry is not a table: " + path);
		}
		MatrixSource source;
		if (!BuildMatrixSource(entry.as_table(std::nothrow), index, &source, error)) {
			return false;
		}
		sources.push_back(std::move(source));
	}
	if (ActIntSourceOnlyMode()) {
		return CreateMatrices(sources, error);
	}
	return ReplaceMatrices(sources, error);
}

bool SourceActIntMatricesActive() {
	return g_source_matrices_active;
}

std::string SourceActIntMatricesParityReport() {
	return g_matrices_parity_report;
}

} // namespace vangers::ui
