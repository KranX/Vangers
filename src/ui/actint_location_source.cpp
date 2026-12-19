#include "../legacy/legacy_state.h"
#include "ui/actint_location_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/a_consts.h"
#include "actint/actint.h"
#include "settings/text_encoding.h"
#include "ui/embedded_source.h"
#include "ui/layout_source.h"

#include <cstddef>
#include <cstring>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


namespace vangers::ui {
namespace {

bool g_source_locations_active = false;
std::string g_locations_parity_report = "not checked";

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

std::optional<std::vector<int>> GetIntegerArray(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_array()) {
		return std::nullopt;
	}
	std::vector<int> result;
	for (const TomlValue &entry : value->as_array(std::nothrow)) {
		if (!entry.is_integer()) {
			return std::nullopt;
		}
		result.push_back(static_cast<int>(entry.as_integer(std::nothrow)));
	}
	return result;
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

char *CopyCp866(const std::string &utf8) {
	return CopyString(vangers::settings::utf8_to_cp866(utf8));
}

std::string ToCp866(const std::string &utf8) {
	return vangers::settings::utf8_to_cp866(utf8);
}

struct ShutterSource {
	int index = 0;
	int positions[8] = {};
	int delta_x = 0;
	int delta_y = 0;
	std::string name;
};

struct LocationSource {
	int id = 0;
	std::string name;
	std::string name2;
	int color_scheme = 0;
	std::string map_name;
	std::string palette;
	std::string screen_id;
	std::string sound;
	int save_screen = 0;
	int world = 0;
	int gate_shutters_count = 0;
	int matrix_shutters1_count = 0;
	int matrix_shutters2_count = 0;
	std::vector<int> num_index;
	std::set<int> exclude_items;
	std::vector<std::string> object_ids;
	std::vector<std::string> s_object_ids;
	std::vector<std::string> map_data;
	std::vector<ShutterSource> gate_shutters;
	std::vector<ShutterSource> matrix_shutters1;
	std::vector<ShutterSource> matrix_shutters2;
};

bool BuildShutter(
	const TomlTable &record,
	const char *list,
	std::size_t index,
	ShutterSource *shutter,
	std::string *error
) {
	const auto shutter_index = GetInteger(record, "index");
	const auto positions = GetIntegerArray(record, "positions");
	const auto delta = GetIntegerArray(record, "delta");
	const auto name = GetString(record, "name");
	if (!shutter_index || !positions || !delta || !name || positions->size() != 8 ||
		delta->size() != 2) {
		return Fail(
			error, std::string(list) + " shutter " + std::to_string(index) + " is missing a field"
		);
	}
	shutter->index = *shutter_index;
	for (int pos = 0; pos < 4; ++pos) {
		shutter->positions[pos * 2] = (*positions)[pos * 2];
		shutter->positions[pos * 2 + 1] = (*positions)[pos * 2 + 1];
	}
	shutter->delta_x = (*delta)[0];
	shutter->delta_y = (*delta)[1];
	shutter->name = *name;
	return true;
}

bool BuildShutterArray(
	const TomlTable &record,
	const char *list,
	int count,
	std::vector<ShutterSource> *shutters,
	std::string *error
) {
	const auto *records = GetTableArray(record, list);
	if (records == nullptr) {
		return true;
	}
	shutters->reserve(records->size());
	std::set<int> indices;
	for (std::size_t index = 0; index < records->size(); ++index) {
		const TomlValue &entry = (*records)[index];
		if (!entry.is_table()) {
			return Fail(error, std::string(list) + " shutter is not a table");
		}
		ShutterSource shutter;
		if (!BuildShutter(entry.as_table(std::nothrow), list, index, &shutter, error)) {
			return false;
		}
		if (shutter.index < 0 || shutter.index >= count) {
			return Fail(
				error,
				std::string(list) + " shutter index " + std::to_string(shutter.index) +
					" is outside the declared count"
			);
		}
		if (!indices.insert(shutter.index).second) {
			return Fail(
				error,
				std::string(list) + " shutter index " + std::to_string(shutter.index) +
					" is duplicated"
			);
		}
		shutters->push_back(std::move(shutter));
	}
	return true;
}

bool BuildLocationSource(
	const TomlTable &record,
	std::size_t index,
	LocationSource *location,
	std::string *error
) {
	const auto id = GetInteger(record, "id");
	const auto color_scheme = GetInteger(record, "color_scheme");
	const auto map_name = GetString(record, "map_name");
	const auto palette = GetString(record, "palette");
	const auto screen_id = GetString(record, "screen_id");
	const auto save_screen = GetInteger(record, "save_screen");
	const auto world = GetInteger(record, "world");
	const auto gate_count = GetInteger(record, "gate_shutters_count");
	const auto matrix1_count = GetInteger(record, "matrix_shutters1_count");
	const auto matrix2_count = GetInteger(record, "matrix_shutters2_count");
	const auto num_index = GetIntegerArray(record, "num_index");
	const auto exclude_items = GetIntegerArray(record, "exclude_items");
	const auto object_ids = GetStringArray(record, "object_ids");
	const auto s_object_ids = GetStringArray(record, "s_object_ids");
	if (!id || !color_scheme || !map_name || !palette || !screen_id || !save_screen || !world ||
		!gate_count || !matrix1_count || !matrix2_count || !num_index || !exclude_items ||
		!object_ids || !s_object_ids) {
		return Fail(error, "location " + std::to_string(index) + " is missing a field");
	}
	if (*gate_count < 0 || *matrix1_count < 0 || *matrix2_count < 0) {
		return Fail(error, "location " + std::to_string(*id) + " has a negative shutter count");
	}
	if (num_index->size() != ACI_LOCATION_INDEX_SIZE || object_ids->size() != ACI_NUM_OBJECTS ||
		s_object_ids->size() != ACI_NUM_S_OBJECTS) {
		return Fail(error, "location " + std::to_string(*id) + " has a bad fixed array size");
	}
	location->id = *id;
	if (const auto name = GetString(record, "name")) {
		location->name = *name;
	}
	if (const auto name2 = GetString(record, "name2")) {
		location->name2 = *name2;
	}
	location->color_scheme = *color_scheme;
	location->map_name = *map_name;
	location->palette = *palette;
	location->screen_id = *screen_id;
	if (const auto sound = GetString(record, "sound")) {
		location->sound = *sound;
	}
	location->save_screen = *save_screen;
	location->world = *world;
	location->gate_shutters_count = *gate_count;
	location->matrix_shutters1_count = *matrix1_count;
	location->matrix_shutters2_count = *matrix2_count;
	location->num_index = *num_index;
	for (const int item : *exclude_items) {
		if (item < 0 || item >= ACI_MAX_TYPE) {
			return Fail(error, "location " + std::to_string(*id) + " has a bad excluded item");
		}
		location->exclude_items.insert(item);
	}
	location->object_ids = *object_ids;
	location->s_object_ids = *s_object_ids;
	if (const auto map_data = GetStringArray(record, "map_data")) {
		location->map_data = *map_data;
	}
	return BuildShutterArray(
			   record,
			   "gate_shutters",
			   location->gate_shutters_count,
			   &location->gate_shutters,
			   error
		   ) &&
		   BuildShutterArray(
			   record,
			   "matrix_shutters1",
			   location->matrix_shutters1_count,
			   &location->matrix_shutters1,
			   error
		   ) &&
		   BuildShutterArray(
			   record,
			   "matrix_shutters2",
			   location->matrix_shutters2_count,
			   &location->matrix_shutters2,
			   error
		   );
}

aciLocationShutterInfo *BuildShutter(const ShutterSource &source) {
	auto *shutter = new aciLocationShutterInfo;
	for (int pos = 0; pos < 4; ++pos) {
		shutter->Pos[pos].X = source.positions[pos * 2];
		shutter->Pos[pos].Y = source.positions[pos * 2 + 1];
	}
	shutter->Delta.X = source.delta_x;
	shutter->Delta.Y = source.delta_y;
	shutter->name = CopyCp866(source.name);
	// The compiled loader also resolves the shutter anchors and reads the BMP
	// header size at load time; mirror that so loadData() sees the same Size.
	shutter->init();
	return shutter;
}

void BuildShutterArray(
	aciLocationShutterInfo **shutters,
	int count,
	const std::vector<ShutterSource> &sources
) {
	for (const ShutterSource &source : sources) {
		shutters[source.index] = BuildShutter(source);
	}
}

aciLocationInfo *BuildLocation(const LocationSource &source) {
	auto *location = new aciLocationInfo;
	location->ID = source.id;
	if (!source.name.empty()) {
		location->nameID = CopyCp866(source.name);
	}
	if (!source.name2.empty()) {
		location->nameID2 = CopyCp866(source.name2);
	}
	location->numColorScheme = source.color_scheme;
	if (!source.map_name.empty()) {
		location->mapName = CopyCp866(source.map_name);
	}
	if (!source.palette.empty()) {
		location->palName = CopyCp866(source.palette);
	}
	if (!source.screen_id.empty()) {
		location->screenID = CopyCp866(source.screen_id);
	}
	if (!source.sound.empty()) {
		location->soundResPath = CopyCp866(source.sound);
	}
	location->SaveScreenID = source.save_screen;
	location->WorldID = source.world;
	std::memset(location->ExcludeItems, 0, ACI_MAX_TYPE);
	for (const int item : source.exclude_items) {
		location->ExcludeItems[item] = 1;
	}
	for (int index = 0; index < ACI_LOCATION_INDEX_SIZE; ++index) {
		location->numIndex[index] = static_cast<char>(source.num_index[index]);
	}
	for (int index = 0; index < ACI_NUM_OBJECTS; ++index) {
		if (!source.object_ids[index].empty()) {
			location->objIDs[index] = CopyCp866(source.object_ids[index]);
		}
	}
	for (int index = 0; index < ACI_NUM_S_OBJECTS; ++index) {
		if (!source.s_object_ids[index].empty()) {
			location->s_objIDs[index] = CopyCp866(source.s_object_ids[index]);
		}
	}
	for (const std::string &name : source.map_data) {
		auto *entry = new iListElement;
		entry->init_id(ToCp866(name).c_str());
		location->mapData->connect(entry);
	}
	if (source.gate_shutters_count > 0) {
		location->alloc_gate_shutters(source.gate_shutters_count);
		BuildShutterArray(location->GateShutters, source.gate_shutters_count, source.gate_shutters);
	}
	if (source.matrix_shutters1_count > 0) {
		location->alloc_matrix_shutters(1, source.matrix_shutters1_count);
		BuildShutterArray(
			location->MatrixShutters1, source.matrix_shutters1_count, source.matrix_shutters1
		);
	}
	if (source.matrix_shutters2_count > 0) {
		location->alloc_matrix_shutters(2, source.matrix_shutters2_count);
		BuildShutterArray(
			location->MatrixShutters2, source.matrix_shutters2_count, source.matrix_shutters2
		);
	}
	return location;
}

bool CreateLocations(const std::vector<LocationSource> &sources, std::string *error) {
	if (vangers::legacy::act_int_dispatcher() == nullptr || vangers::legacy::act_int_dispatcher()->locationList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	std::set<int> ids;
	for (const LocationSource &source : sources) {
		if (!ids.insert(source.id).second) {
			return Fail(error, "location id is duplicated: " + std::to_string(source.id));
		}
		vangers::legacy::act_int_dispatcher()->locationList->connect(BuildLocation(source));
	}
	g_locations_parity_report = "ok";
	g_source_locations_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntLocations(bool russian, bool low_res, std::string *error) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const std::string variant = std::string(low_res ? "low_" : "high_") + (russian ? "ru" : "en");
	const std::string path = LayoutSourceRoot() + "/data/actint/locations/" + variant + ".lua";
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error,
			"cannot parse ActInt location source " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "ActInt location source root is not a table: " + path);
	}
	const auto *records = GetTableArray(document.as_table(std::nothrow), "locations");
	if (records == nullptr || records->empty()) {
		return Fail(error, "ActInt location source has no locations: " + path);
	}
	std::vector<LocationSource> sources;
	sources.reserve(records->size());
	for (std::size_t index = 0; index < records->size(); ++index) {
		const TomlValue &entry = (*records)[index];
		if (!entry.is_table()) {
			return Fail(error, "ActInt location entry is not a table: " + path);
		}
		LocationSource source;
		if (!BuildLocationSource(entry.as_table(std::nothrow), index, &source, error)) {
			return false;
		}
		sources.push_back(std::move(source));
	}
	return CreateLocations(sources, error);
}

bool SourceActIntLocationsActive() {
	return g_source_locations_active;
}

std::string SourceActIntLocationsParityReport() {
	return g_locations_parity_report;
}

} // namespace vangers::ui
