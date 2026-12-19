#include "../legacy/legacy_state.h"
#include "ui/actint_world_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/a_consts.h"
#include "actint/actint.h"
#include "ui/embedded_source.h"
#include "ui/layout_source.h"

#include <cstddef>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


namespace vangers::ui {
namespace {

bool g_source_world_active = false;
std::string g_world_parity_report = "not checked";

const int WORLD_RUNTIME_FLAGS = AS_EXPLORED_WORLD | AS_ACCESSIBLE_WORLD;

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

struct WorldNodeSource {
	int index = 0;
	int id = 0;
	int flags = 0;
	int x = 0;
	int y = 0;
	int letter = 0;
	int shape_id = 0;
	int font = 0;
	std::optional<std::string> name;
	std::vector<int> links;
};

struct WorldSource {
	int cell_size = 0;
	int i_cell_size = 0;
	int cur_ibs = 0;
	std::vector<std::string> map_names;
	int size_x = 0;
	int size_y = 0;
	int flags = 0;
	std::vector<std::string> shape_files;
	std::vector<int> shape_offs_x;
	std::vector<int> shape_offs_y;
	std::vector<WorldNodeSource> nodes;
};

bool BuildNodeSource(
	const TomlTable &record,
	std::size_t array_index,
	WorldNodeSource *node,
	std::string *error
) {
	const auto index = GetInteger(record, "index");
	const auto id = GetInteger(record, "id");
	const auto flags = GetInteger(record, "flags");
	const auto x = GetInteger(record, "x");
	const auto y = GetInteger(record, "y");
	const auto letter = GetInteger(record, "letter");
	const auto shape_id = GetInteger(record, "shape_id");
	const auto font = GetInteger(record, "font");
	if (!index || !id || !flags || !x || !y || !letter || !shape_id || !font) {
		return Fail(error, "world node " + std::to_string(array_index) + " is missing a field");
	}
	node->links = GetIntArray(record, "links");
	if (node->links.size() != static_cast<std::size_t>(AS_MAX_WORLD)) {
		return Fail(error, "world node " + std::to_string(*id) + " has an invalid link table");
	}
	node->index = *index;
	node->id = *id;
	node->flags = *flags;
	node->x = *x;
	node->y = *y;
	node->letter = *letter;
	node->shape_id = *shape_id;
	node->font = *font;
	if (const auto name = GetString(record, "name")) {
		node->name = *name;
	}
	return true;
}

bool BuildWorldSource(const TomlTable &record, WorldSource *world, std::string *error) {
	const auto cell_size = GetInteger(record, "cell_size");
	const auto i_cell_size = GetInteger(record, "i_cell_size");
	const auto cur_ibs = GetInteger(record, "cur_ibs");
	const auto size_x = GetInteger(record, "size_x");
	const auto size_y = GetInteger(record, "size_y");
	const auto flags = GetInteger(record, "flags");
	if (!cell_size || !i_cell_size || !cur_ibs || !size_x || !size_y || !flags) {
		return Fail(error, "world map is missing a field");
	}
	world->map_names = GetStringArray(record, "map_names");
	world->shape_files = GetStringArray(record, "shape_files");
	world->shape_offs_x = GetIntArray(record, "shape_offs_x");
	world->shape_offs_y = GetIntArray(record, "shape_offs_y");
	if (world->map_names.size() != static_cast<std::size_t>(MAX_NUM_MAP)) {
		return Fail(error, "world map has an invalid map name table");
	}
	if (world->shape_files.size() != static_cast<std::size_t>(AS_NUM_WORLD_SHAPES) ||
		world->shape_offs_x.size() != static_cast<std::size_t>(AS_NUM_WORLD_SHAPES) ||
		world->shape_offs_y.size() != static_cast<std::size_t>(AS_NUM_WORLD_SHAPES)) {
		return Fail(error, "world map has an invalid shape table");
	}
	world->cell_size = *cell_size;
	world->i_cell_size = *i_cell_size;
	world->cur_ibs = *cur_ibs;
	world->size_x = *size_x;
	world->size_y = *size_y;
	world->flags = *flags;
	return true;
}

bool CreateWorld(const WorldSource &source, std::string *error) {
	if (vangers::legacy::act_int_dispatcher() == nullptr || vangers::legacy::act_int_dispatcher()->map_names == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	if (vangers::legacy::act_int_dispatcher()->wMap != nullptr) {
		return Fail(error, "ActInt world map already exists");
	}
	vangers::legacy::cell_size() = source.cell_size;
	vangers::legacy::iscreen_cell_size() = source.i_cell_size;
	vangers::legacy::act_int_dispatcher()->curIbsID = source.cur_ibs;
	for (int index = 0; index < MAX_NUM_MAP; ++index) {
		vangers::legacy::act_int_dispatcher()->map_names[index] =
			source.map_names[index].empty() ? nullptr : CopyString(source.map_names[index]);
	}
	auto *map = new aciWorldMap;
	map->SizeX = source.size_x;
	map->SizeY = source.size_y;
	map->flags = source.flags;
	for (int index = 0; index < AS_NUM_WORLD_SHAPES; ++index) {
		map->shape_files[index] =
			source.shape_files[index].empty() ? nullptr : CopyString(source.shape_files[index]);
		map->ShapeOffsX[index] = static_cast<short>(source.shape_offs_x[index]);
		map->ShapeOffsY[index] = static_cast<short>(source.shape_offs_y[index]);
	}
	for (std::size_t index = 0; index < source.nodes.size(); ++index) {
		const WorldNodeSource &node_source = source.nodes[index];
		auto *node = new aciWorldInfo;
		node->ID = node_source.id;
		node->flags = node_source.flags;
		node->PosX = node_source.x;
		node->PosY = node_source.y;
		node->letter = node_source.letter;
		node->shape_id = node_source.shape_id;
		node->font = node_source.font;
		if (node_source.name) {
			node->name = CopyString(*node_source.name);
		}
		for (int link = 0; link < AS_MAX_WORLD; ++link) {
			node->links[link] = static_cast<char>(node_source.links[link]);
		}
		map->world_list->connect(node);
		node->owner = map;
	}
	vangers::legacy::act_int_dispatcher()->wMap = map;
	g_world_parity_report = "ok";
	g_source_world_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntWorld(bool russian, bool low_res, std::string *error) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const std::string variant = std::string(low_res ? "low_" : "high_") + (russian ? "ru" : "en");
	const std::string path = LayoutSourceRoot() + "/data/actint/world/" + variant + ".lua";
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error,
			"cannot parse ActInt world source " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "ActInt world source root is not a table: " + path);
	}
	const TomlTable &root = document.as_table(std::nothrow);
	const auto *maps = GetTableArray(root, "world_maps");
	if (maps == nullptr || maps->size() != 1 || !(*maps)[0].is_table()) {
		return Fail(error, "ActInt world source has no world map: " + path);
	}
	WorldSource world;
	if (!BuildWorldSource((*maps)[0].as_table(std::nothrow), &world, error)) {
		return false;
	}
	const auto *records = GetTableArray(root, "world_data");
	if (records == nullptr || records->empty()) {
		return Fail(error, "ActInt world source has no world data: " + path);
	}
	std::vector<WorldNodeSource> nodes;
	nodes.reserve(records->size());
	for (std::size_t index = 0; index < records->size(); ++index) {
		const TomlValue &entry = (*records)[index];
		if (!entry.is_table()) {
			return Fail(error, "world data entry is not a table: " + path);
		}
		WorldNodeSource node;
		if (!BuildNodeSource(entry.as_table(std::nothrow), index, &node, error)) {
			return false;
		}
		nodes.push_back(std::move(node));
	}
	world.nodes = std::move(nodes);

	return CreateWorld(world, error);
}

bool SourceActIntWorldActive() {
	return g_source_world_active;
}

std::string SourceActIntWorldParityReport() {
	return g_world_parity_report;
}

} // namespace vangers::ui
