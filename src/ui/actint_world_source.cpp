#include "ui/actint_world_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/a_consts.h"
#include "actint/actint.h"
#include "ui/actint_source_mode.h"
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

extern actIntDispatcher *aScrDisp;
extern int aCellSize;
extern int iCellSize;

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

bool CompareNode(const WorldNodeSource &source, const aciWorldInfo *compiled, std::string *report) {
	const std::string path = "world_data[" + std::to_string(source.index) + "]";
	if (!CheckInt(path + ".id", source.id, compiled->ID, report) ||
		!CheckInt(path + ".flags", source.flags, compiled->flags & ~WORLD_RUNTIME_FLAGS, report) ||
		!CheckInt(path + ".x", source.x, compiled->PosX, report) ||
		!CheckInt(path + ".y", source.y, compiled->PosY, report) ||
		!CheckInt(path + ".letter", source.letter, compiled->letter, report) ||
		!CheckInt(path + ".shape_id", source.shape_id, compiled->shape_id, report) ||
		!CheckInt(path + ".font", source.font, compiled->font, report) ||
		!CheckOptionalString(path + ".name", source.name, compiled->name, report)) {
		return false;
	}
	for (int link = 0; link < AS_MAX_WORLD; ++link) {
		if (!CheckInt(
				path + ".links[" + std::to_string(link) + "]",
				source.links[link],
				compiled->links[link] != 0 ? 1 : 0,
				report
			)) {
			return false;
		}
	}
	return true;
}

bool CreateWorld(const WorldSource &source, std::string *error) {
	if (aScrDisp == nullptr || aScrDisp->map_names == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	if (aScrDisp->wMap != nullptr) {
		return Fail(error, "ActInt world map already exists");
	}
	aCellSize = source.cell_size;
	iCellSize = source.i_cell_size;
	aScrDisp->curIbsID = source.cur_ibs;
	for (int index = 0; index < MAX_NUM_MAP; ++index) {
		aScrDisp->map_names[index] =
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
	}
	aScrDisp->wMap = map;
	g_world_parity_report = "ok";
	g_source_world_active = true;
	return true;
}

bool ReplaceWorld(
	const WorldSource &source,
	const std::vector<aciWorldInfo *> &targets,
	std::string *error
) {
	if (aScrDisp == nullptr || aScrDisp->wMap == nullptr || aScrDisp->map_names == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	aciWorldMap *map = aScrDisp->wMap;
	if (map->shapes != nullptr || map->ShapeSizeX != nullptr) {
		return Fail(error, "ActInt world map must be replaced before init");
	}
	if (static_cast<int>(targets.size()) != map->world_list->Size) {
		return Fail(error, "compiled world node count differs from the source");
	}

	std::string parity = "ok";
	if (!CheckInt("world.cell_size", source.cell_size, aCellSize, &parity) ||
		!CheckInt("world.i_cell_size", source.i_cell_size, iCellSize, &parity) ||
		!CheckInt("world.cur_ibs", source.cur_ibs, aScrDisp->curIbsID, &parity) ||
		!CheckInt("world.size_x", source.size_x, map->SizeX, &parity) ||
		!CheckInt("world.size_y", source.size_y, map->SizeY, &parity) ||
		!CheckInt("world.flags", source.flags, map->flags, &parity)) {
		// Keep the first difference as the report.
	} else {
		for (int index = 0; index < MAX_NUM_MAP && parity == "ok"; ++index) {
			CheckString(
				"world.map_names[" + std::to_string(index) + "]",
				source.map_names[index],
				aScrDisp->map_names[index],
				&parity
			);
		}
		for (int index = 0; index < AS_NUM_WORLD_SHAPES && parity == "ok"; ++index) {
			CheckString(
				"world.shape_files[" + std::to_string(index) + "]",
				source.shape_files[index],
				map->shape_files[index],
				&parity
			);
			CheckInt(
				"world.shape_offs_x[" + std::to_string(index) + "]",
				source.shape_offs_x[index],
				map->ShapeOffsX[index],
				&parity
			);
			CheckInt(
				"world.shape_offs_y[" + std::to_string(index) + "]",
				source.shape_offs_y[index],
				map->ShapeOffsY[index],
				&parity
			);
		}
		for (std::size_t index = 0; index < source.nodes.size() && parity == "ok"; ++index) {
			if (source.nodes[index].index != static_cast<int>(index)) {
				parity = "world_data: source order is not contiguous";
			} else {
				CompareNode(source.nodes[index], targets[index], &parity);
			}
		}
	}

	aCellSize = source.cell_size;
	iCellSize = source.i_cell_size;
	aScrDisp->curIbsID = source.cur_ibs;
	for (int index = 0; index < MAX_NUM_MAP; ++index) {
		delete[] aScrDisp->map_names[index];
		aScrDisp->map_names[index] =
			source.map_names[index].empty() ? nullptr : CopyString(source.map_names[index]);
	}
	map->SizeX = source.size_x;
	map->SizeY = source.size_y;
	map->flags = source.flags;
	for (int index = 0; index < AS_NUM_WORLD_SHAPES; ++index) {
		delete[] map->shape_files[index];
		map->shape_files[index] =
			source.shape_files[index].empty() ? nullptr : CopyString(source.shape_files[index]);
		map->ShapeOffsX[index] = static_cast<short>(source.shape_offs_x[index]);
		map->ShapeOffsY[index] = static_cast<short>(source.shape_offs_y[index]);
	}
	for (std::size_t index = 0; index < source.nodes.size(); ++index) {
		const WorldNodeSource &node_source = source.nodes[index];
		aciWorldInfo *node = targets[index];
		node->ID = node_source.id;
		const int runtime_flags = node->flags & WORLD_RUNTIME_FLAGS;
		node->flags = node_source.flags | runtime_flags;
		node->PosX = node_source.x;
		node->PosY = node_source.y;
		node->letter = node_source.letter;
		node->shape_id = node_source.shape_id;
		node->font = node_source.font;
		delete[] node->name;
		node->name = node_source.name ? CopyString(*node_source.name) : nullptr;
		for (int link = 0; link < AS_MAX_WORLD; ++link) {
			node->links[link] = static_cast<char>(node_source.links[link]);
		}
	}
	g_world_parity_report = parity;
	g_source_world_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntWorld(bool russian, bool low_res, std::string *error) {
	if (aScrDisp == nullptr) {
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

	if (ActIntSourceOnlyMode()) {
		return CreateWorld(world, error);
	}

	std::vector<aciWorldInfo *> targets;
	targets.reserve(world.nodes.size());
	int remaining = aScrDisp->wMap->world_list->Size;
	for (auto *node = static_cast<aciWorldInfo *>(aScrDisp->wMap->world_list->first);
		node != nullptr && remaining > 0;
		node = static_cast<aciWorldInfo *>(node->next), --remaining) {
		targets.push_back(node);
	}
	if (targets.size() != world.nodes.size()) {
		return Fail(error, "source world node count does not match the compiled count");
	}
	return ReplaceWorld(world, targets, error);
}

bool SourceActIntWorldActive() {
	return g_source_world_active;
}

std::string SourceActIntWorldParityReport() {
	return g_world_parity_report;
}

} // namespace vangers::ui
