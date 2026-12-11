#include "ui/actint_item_source.h"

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

bool g_source_items_active = false;
std::string g_items_parity_report = "not checked";

const int ITEM_RUNTIME_FLAGS = AS_ITEM_DATA_LOADED | INV_CLONE | INV_ITEM_REDRAW | INV_ITEM_NEW;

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

struct ItemSource {
	std::string list;
	int index = 0;
	int id = 0;
	std::string name;
	int class_id = AS_ITEM_CLASS;
	int flags = 0;
	int slot_type = -1;
	int shape_len = 0;
	std::vector<int> shape_x;
	std::vector<int> shape_y;
	ActIntAction action = ActIntAction::none;
	int num_index = 0;
	std::vector<std::string> comments;
	std::optional<std::string> prompt;
	std::optional<std::string> template_name;
	std::optional<std::string> fname;
	std::vector<std::string> avi_ids;
	std::vector<int> part_data;
};

bool BuildItemSource(
	const TomlTable &record,
	std::size_t index,
	ItemSource *item,
	std::string *error
) {
	const auto list = GetString(record, "list");
	const auto record_index = GetInteger(record, "index");
	const auto id = GetInteger(record, "id");
	const auto name = GetString(record, "name");
	const auto class_id = GetInteger(record, "class_id");
	const auto flags = GetInteger(record, "flags");
	const auto slot_type = GetInteger(record, "slot_type");
	const auto shape_len = GetInteger(record, "shape_len");
	const auto action_name = GetString(record, "action");
	const auto num_index = GetInteger(record, "num_index");
	if (!list || !record_index || !id || !name || !class_id || !flags || !slot_type || !shape_len ||
		!action_name || !num_index) {
		return Fail(error, "invItem " + std::to_string(index) + " is missing a field");
	}
	if (*list != "item" && *list != "iitem") {
		return Fail(error, "invItem " + std::to_string(index) + " has an unknown list");
	}
	if (*record_index < 0 || *shape_len < 0 || *shape_len > 256) {
		return Fail(error, "invItem " + std::to_string(*id) + " has an invalid index or shape");
	}
	ActIntAction action = ActIntAction::none;
	if (*action_name != "none" && !ActIntActionFromName(action_name->c_str(), &action)) {
		return Fail(error, "invItem " + std::to_string(*id) + " has an unknown action");
	}
	item->shape_x = GetIntArray(record, "shape_x");
	item->shape_y = GetIntArray(record, "shape_y");
	if (static_cast<int>(item->shape_x.size()) != *shape_len ||
		static_cast<int>(item->shape_y.size()) != *shape_len) {
		return Fail(error, "invItem " + std::to_string(*id) + " has an invalid shape");
	}
	item->comments = GetStringArray(record, "comments");
	item->avi_ids = GetStringArray(record, "avi_ids");
	item->part_data = GetIntArray(record, "part_data");
	if (!item->part_data.empty() && item->part_data.size() != 4) {
		return Fail(error, "invItem " + std::to_string(*id) + " has invalid part data");
	}
	item->list = *list;
	item->index = *record_index;
	item->id = *id;
	item->name = *name;
	item->class_id = *class_id;
	item->flags = *flags;
	item->slot_type = *slot_type;
	item->shape_len = *shape_len;
	item->action = action;
	item->num_index = *num_index;
	if (const auto prompt = GetString(record, "prompt")) {
		item->prompt = *prompt;
	}
	if (const auto template_name = GetString(record, "template")) {
		item->template_name = *template_name;
	}
	if (const auto fname = GetString(record, "fname")) {
		item->fname = *fname;
	}
	return true;
}

iList *ItemList(const std::string &name) {
	if (name == "item") {
		return aScrDisp->itemList;
	}
	return aScrDisp->i_itemList;
}

invItem *BuildItem(const ItemSource &source) {
	auto *item = new invItem;
	item->ID_ptr = source.name;
	item->ID = source.id;
	item->classID = source.class_id;
	item->flags = source.flags;
	item->slotType = source.slot_type;
	item->ShapeLen = source.shape_len;
	if (source.shape_len > 0) {
		item->ShapeX = new int[source.shape_len];
		item->ShapeY = new int[source.shape_len];
		for (int index = 0; index < source.shape_len; ++index) {
			item->ShapeX[index] = source.shape_x[index];
			item->ShapeY[index] = source.shape_y[index];
		}
	}
	item->evAction = source.action;
	item->NumIndex = source.num_index;
	if (!source.comments.empty()) {
		item->numComments = static_cast<int>(source.comments.size());
		item->comments = new char *[item->numComments];
		for (int index = 0; index < item->numComments; ++index) {
			item->comments[index] = CopyString(source.comments[index]);
		}
	}
	if (source.prompt) {
		item->promptData = CopyString(*source.prompt);
	}
	if (source.template_name) {
		item->pTemplate = CopyString(*source.template_name);
	}
	if (source.fname) {
		item->fname = CopyString(*source.fname);
	}
	if (!source.avi_ids.empty()) {
		item->numAviIDs = static_cast<int>(source.avi_ids.size());
		item->avi_ids = new char *[item->numAviIDs];
		for (int index = 0; index < item->numAviIDs; ++index) {
			item->avi_ids[index] =
				source.avi_ids[index].empty() ? nullptr : CopyString(source.avi_ids[index]);
		}
	}
	if (!source.part_data.empty()) {
		item->partData = new aciMechosPartInfo;
		item->partData->baseID[0] = source.part_data[0];
		item->partData->targetID[0] = source.part_data[1];
		item->partData->baseID[1] = source.part_data[2];
		item->partData->targetID[1] = source.part_data[3];
	}
	return item;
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

bool CheckAction(
	const std::string &path,
	ActIntAction source,
	ActIntAction compiled,
	std::string *report
) {
	if (source == compiled) {
		return true;
	}
	*report = path + ": source " + ActIntActionName(source) + " != compiled " +
			  ActIntActionName(compiled);
	return false;
}

bool CompareItem(const ItemSource &source, const invItem *compiled, std::string *report) {
	const std::string path = "items." + source.list + "[" + std::to_string(source.index) + "]";
	if (!CheckInt(path + ".id", source.id, compiled->ID, report) ||
		!CheckString(path + ".name", source.name, compiled->ID_ptr.c_str(), report) ||
		!CheckInt(path + ".class_id", source.class_id, compiled->classID, report) ||
		!CheckInt(path + ".flags", source.flags, compiled->flags & ~ITEM_RUNTIME_FLAGS, report) ||
		!CheckInt(path + ".slot_type", source.slot_type, compiled->slotType, report) ||
		!CheckInt(path + ".shape_len", source.shape_len, compiled->ShapeLen, report) ||
		!CheckAction(path + ".action", source.action, compiled->evAction, report) ||
		!CheckInt(path + ".num_index", source.num_index, compiled->NumIndex, report) ||
		!CheckOptionalString(path + ".prompt", source.prompt, compiled->promptData, report) ||
		!CheckOptionalString(
			path + ".template", source.template_name, compiled->pTemplate, report
		) ||
		!CheckOptionalString(path + ".fname", source.fname, compiled->fname, report)) {
		return false;
	}
	if (source.shape_len > 0) {
		for (int index = 0; index < source.shape_len; ++index) {
			if (!CheckInt(
					path + ".shape_x[" + std::to_string(index) + "]",
					source.shape_x[index],
					compiled->ShapeX[index],
					report
				) ||
				!CheckInt(
					path + ".shape_y[" + std::to_string(index) + "]",
					source.shape_y[index],
					compiled->ShapeY[index],
					report
				)) {
				return false;
			}
		}
	}
	if (source.comments.size() != static_cast<std::size_t>(compiled->numComments)) {
		*report = path + ".comments: source count does not match the compiled item";
		return false;
	}
	for (std::size_t index = 0; index < source.comments.size(); ++index) {
		if (!CheckString(
				path + ".comments[" + std::to_string(index) + "]",
				source.comments[index],
				compiled->comments[index],
				report
			)) {
			return false;
		}
	}
	if (source.avi_ids.size() != static_cast<std::size_t>(compiled->numAviIDs)) {
		*report = path + ".avi_ids: source count does not match the compiled item";
		return false;
	}
	for (std::size_t index = 0; index < source.avi_ids.size(); ++index) {
		const std::string expected = source.avi_ids[index];
		const std::string actual =
			compiled->avi_ids[index] != nullptr ? compiled->avi_ids[index] : "";
		if (expected != actual) {
			*report = path + ".avi_ids[" + std::to_string(index) + "]: source \"" + expected +
					  "\" != compiled \"" + actual + "\"";
			return false;
		}
	}
	if (source.part_data.empty()) {
		if (compiled->partData != nullptr) {
			*report = path + ".part_data: source has no value but compiled is set";
			return false;
		}
		return true;
	}
	if (compiled->partData == nullptr) {
		*report = path + ".part_data: source is set but compiled has no value";
		return false;
	}
	return CheckInt(
			   path + ".part_data.base0", source.part_data[0], compiled->partData->baseID[0], report
		   ) &&
		   CheckInt(
			   path + ".part_data.target0",
			   source.part_data[1],
			   compiled->partData->targetID[0],
			   report
		   ) &&
		   CheckInt(
			   path + ".part_data.base1", source.part_data[2], compiled->partData->baseID[1], report
		   ) &&
		   CheckInt(
			   path + ".part_data.target1",
			   source.part_data[3],
			   compiled->partData->targetID[1],
			   report
		   );
}

bool FindCompiledItem(const std::string &list_name, int index, invItem **item, std::string *error) {
	iList *list = ItemList(list_name);
	if (index < 0 || index >= list->Size) {
		return Fail(
			error,
			"compiled " + list_name + " item index " + std::to_string(index) + " is out of range"
		);
	}
	invItem *candidate = static_cast<invItem *>(list->first);
	for (int current = 0; current < index && candidate != nullptr; ++current) {
		candidate = static_cast<invItem *>(candidate->next);
	}
	if (candidate == nullptr) {
		return Fail(
			error, "compiled " + list_name + " item index " + std::to_string(index) + " is null"
		);
	}
	*item = candidate;
	return true;
}

bool CreateItems(const std::vector<ItemSource> &sources, std::string *error) {
	if (aScrDisp == nullptr || aScrDisp->itemList == nullptr || aScrDisp->i_itemList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	int game_index = 0;
	int iscreen_index = 0;
	for (const ItemSource &source : sources) {
		int *expected = nullptr;
		iList *list = nullptr;
		if (source.list == "item") {
			expected = &game_index;
			list = aScrDisp->itemList;
		} else if (source.list == "iitem") {
			expected = &iscreen_index;
			list = aScrDisp->i_itemList;
		} else {
			return Fail(error, "invItem " + std::to_string(source.index) + " has an unknown list");
		}
		if (source.index != *expected) {
			return Fail(
				error,
				"item list order is not contiguous at " + source.list + "[" +
					std::to_string(source.index) + "]"
			);
		}
		list->connect(BuildItem(source));
		++*expected;
	}
	g_items_parity_report = "ok";
	g_source_items_active = true;
	return true;
}

bool ReplaceItems(const std::vector<ItemSource> &sources, std::string *error) {
	if (aScrDisp == nullptr || aScrDisp->itemList == nullptr || aScrDisp->i_itemList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const int compiled_count = aScrDisp->itemList->Size + aScrDisp->i_itemList->Size;
	if (static_cast<int>(sources.size()) != compiled_count) {
		return Fail(
			error,
			"source item count " + std::to_string(sources.size()) +
				" does not match the compiled count " + std::to_string(compiled_count)
		);
	}
	std::vector<std::unique_ptr<invItem>> built;
	built.reserve(sources.size());
	std::vector<invItem *> targets;
	targets.reserve(sources.size());
	std::set<std::pair<std::string, int>> keys;
	for (const ItemSource &source : sources) {
		if (!keys.insert({source.list, source.index}).second) {
			return Fail(
				error,
				"invItem " + source.list + "[" + std::to_string(source.index) + "] is duplicated"
			);
		}
		invItem *item = nullptr;
		if (!FindCompiledItem(source.list, source.index, &item, error)) {
			return false;
		}
		if ((item->flags & (AS_ITEM_DATA_LOADED | INV_CLONE)) != 0) {
			return Fail(error, "invItem prototypes must be replaced before init");
		}
		targets.push_back(item);
		built.emplace_back(BuildItem(source));
	}

	std::string parity = "ok";
	for (std::size_t index = 0; index < sources.size() && parity == "ok"; ++index) {
		CompareItem(sources[index], targets[index], &parity);
	}

	using std::swap;
	for (std::size_t index = 0; index < sources.size(); ++index) {
		invItem *item = targets[index];
		invItem *source = built[index].get();
		swap(item->ID_ptr, source->ID_ptr);
		swap(item->ID, source->ID);
		swap(item->classID, source->classID);
		const int runtime_flags = item->flags & ITEM_RUNTIME_FLAGS;
		item->flags = source->flags | runtime_flags;
		source->flags = runtime_flags;
		swap(item->slotType, source->slotType);
		swap(item->ShapeLen, source->ShapeLen);
		swap(item->ShapeX, source->ShapeX);
		swap(item->ShapeY, source->ShapeY);
		swap(item->evAction, source->evAction);
		swap(item->NumIndex, source->NumIndex);
		swap(item->numComments, source->numComments);
		swap(item->comments, source->comments);
		swap(item->promptData, source->promptData);
		swap(item->pTemplate, source->pTemplate);
		swap(item->fname, source->fname);
		swap(item->numAviIDs, source->numAviIDs);
		swap(item->avi_ids, source->avi_ids);
		swap(item->partData, source->partData);
	}
	built.clear();
	g_items_parity_report = parity;
	g_source_items_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntItems(bool russian, bool low_res, std::string *error) {
	if (aScrDisp == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const std::string variant = std::string(low_res ? "low_" : "high_") + (russian ? "ru" : "en");
	const std::string path = LayoutSourceRoot() + "/data/actint/items/" + variant + ".lua";
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error,
			"cannot parse ActInt item source " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "ActInt item source root is not a table: " + path);
	}
	const auto *records = GetTableArray(document.as_table(std::nothrow), "items");
	if (records == nullptr || records->empty()) {
		return Fail(error, "ActInt item source has no items: " + path);
	}
	std::vector<ItemSource> sources;
	sources.reserve(records->size());
	for (std::size_t index = 0; index < records->size(); ++index) {
		const TomlValue &entry = (*records)[index];
		if (!entry.is_table()) {
			return Fail(error, "ActInt item entry is not a table: " + path);
		}
		ItemSource source;
		if (!BuildItemSource(entry.as_table(std::nothrow), index, &source, error)) {
			return false;
		}
		sources.push_back(std::move(source));
	}
	if (ActIntSourceOnlyMode()) {
		return CreateItems(sources, error);
	}
	return ReplaceItems(sources, error);
}

bool SourceActIntItemsActive() {
	return g_source_items_active;
}

std::string SourceActIntItemsParityReport() {
	return g_items_parity_report;
}

} // namespace vangers::ui
