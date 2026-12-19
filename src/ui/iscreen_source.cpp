#include "ui/iscreen_source.h"

#include <toml.hpp>

#include "global.h"

#include "iscreen/hfont.h"
#include "iscreen/iscreen.h"
#include "settings/text_encoding.h"
#include "ui/embedded_source.h"
#include "ui/layout_source.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

void init_hfonts(void);
void free_hfonts(void);

namespace vangers::ui {
namespace {

bool g_source_iscreen_active = false;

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

std::optional<bool> GetBool(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_boolean()) {
		return std::nullopt;
	}
	return value->as_boolean(std::nothrow);
}

std::optional<std::string> GetString(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_string()) {
		return std::nullopt;
	}
	return value->as_string(std::nothrow);
}

int GetInt(const TomlTable &table, std::string_view key, int fallback = 0) {
	const auto value = GetInteger(table, key);
	return value ? *value : fallback;
}

bool GetFlag(const TomlTable &table, std::string_view key) {
	const auto value = GetBool(table, key);
	return value ? *value : false;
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

void CopyStringBuffer(char *dest, std::size_t size, const std::string &text) {
	if (size == 0) {
		return;
	}
	const std::size_t length = text.size() < size - 1 ? text.size() : size - 1;
	std::memcpy(dest, text.data(), length);
	dest[length] = '\0';
}

struct ScreenBuild {
	iScreen *screen = nullptr;
	std::map<std::string, iListElement *> ids;
};

int ElementTypeFromName(const std::string &name) {
	if (name == "string") {
		return I_STRING_ELEM;
	}
	if (name == "bitmap") {
		return I_BITMAP_ELEM;
	}
	if (name == "scroller") {
		return I_SCROLLER_ELEM;
	}
	if (name == "terrain") {
		return I_TERRAIN_ELEM;
	}
	if (name == "s_string") {
		return I_S_STRING_ELEM;
	}
	if (name == "avi") {
		return I_AVI_ELEM;
	}
	if (name == "avi_border") {
		return I_AVI_BORDER_ELEM;
	}
	return -1;
}

iScreenElement *CreateElement(const std::string &type, std::string *error) {
	const int type_id = ElementTypeFromName(type);
	switch (type_id) {
	case I_STRING_ELEM:
		return new iStringElement;
	case I_BITMAP_ELEM:
		return new iBitmapElement;
	case I_SCROLLER_ELEM:
		return new iScrollerElement;
	case I_TERRAIN_ELEM:
		return new iTerrainElement;
	case I_S_STRING_ELEM:
		return new iS_StringElement;
	case I_AVI_ELEM:
		return new iAVIElement;
	case I_AVI_BORDER_ELEM:
		return new iAVIBorderElement;
	default:
		Fail(error, "unknown iScreen element type: " + type);
		return nullptr;
	}
}

bool BuildElement(
	const TomlTable &record,
	iScreenElement **element,
	int *state_index,
	std::string *error
) {
	const auto type = GetString(record, "type");
	if (!type) {
		return Fail(error, "iScreen element has no type");
	}
	iScreenElement *created = CreateElement(*type, error);
	if (created == nullptr) {
		return false;
	}
	created->ID = static_cast<short>(GetInt(record, "id"));
	if (const auto name = GetString(record, "name")) {
		created->init_id(name->c_str());
	}
	created->lX = static_cast<short>(GetInt(record, "x"));
	created->lY = static_cast<short>(GetInt(record, "y"));
	created->SizeX = static_cast<short>(GetInt(record, "size_x"));
	created->SizeY = static_cast<short>(GetInt(record, "size_y"));
	created->scale = GetInt(record, "scale");
	created->scale_delta = GetInt(record, "scale_delta");
	created->terrainNum = GetInt(record, "terrain_num", -1);
	created->align_x = GetInt(record, "align_x");
	created->align_y = GetInt(record, "align_y");
	created->align_x_offs = GetInt(record, "align_offs_x");
	created->align_y_offs = GetInt(record, "align_offs_y");
	created->flags = GetInt(record, "flags");
	created->null_level = GetInt(record, "null_level");
	*state_index = GetInt(record, "state_index", -1);

	switch (created->type) {
	case I_STRING_ELEM: {
		auto *text = static_cast<iStringElement *>(created);
		text->font = GetInt(record, "font");
		text->space = GetInt(record, "space", I_DEFAULT_SPACE);
		if (const auto value = GetString(record, "text")) {
			CopyStringBuffer(text->string, iSTR_LEN, vangers::settings::utf8_to_cp866(*value));
		}
		break;
	}
	case I_S_STRING_ELEM: {
		auto *text = static_cast<iS_StringElement *>(created);
		text->font = GetInt(record, "font");
		text->space = GetInt(record, "space", I_DEFAULT_SPACE);
		if (const auto value = GetString(record, "text")) {
			CopyStringBuffer(text->string, iS_STR_LEN, vangers::settings::utf8_to_cp866(*value));
		}
		break;
	}
	case I_BITMAP_ELEM:
	case I_SCROLLER_ELEM: {
		auto *bitmap = static_cast<iBitmapElement *>(created);
		bitmap->bSizeX = static_cast<short>(GetInt(record, "bmp_size_x"));
		bitmap->bSizeY = static_cast<short>(GetInt(record, "bmp_size_y"));
		bitmap->bmp_null_level = GetInt(record, "bmp_null_level");
		if (const auto value = GetString(record, "border_shape_file")) {
			if (!value->empty()) {
				bitmap->border_shape_file = CopyString(*value);
			}
		}
		bitmap->ShSizeX = static_cast<short>(GetInt(record, "shape_size_x"));
		bitmap->ShSizeY = static_cast<short>(GetInt(record, "shape_size_y"));
		if (const auto value = GetString(record, "ibs")) {
			if (!value->empty()) {
				bitmap->ibs = new ibsObject;
				bitmap->ibs->set_name(const_cast<char *>(value->c_str()));
			}
		}
		const auto *files = GetTableArray(record, "bmp_files");
		if (files != nullptr) {
			for (const TomlValue &entry : *files) {
				if (!entry.is_string()) {
					return Fail(error, "iScreen bitmap file name is not a string");
				}
				bitmap->init_name(entry.as_string(std::nothrow).c_str());
			}
		}
		const auto *palettes = GetTableArray(record, "pal_files");
		if (palettes != nullptr) {
			for (const TomlValue &entry : *palettes) {
				if (!entry.is_string()) {
					return Fail(error, "iScreen palette file name is not a string");
				}
				bitmap->init_palname(const_cast<char *>(entry.as_string(std::nothrow).c_str()));
			}
		}
		if (const auto value = GetString(record, "file")) {
			CopyStringBuffer(bitmap->fname, 256, *value);
		}
		if (const auto value = GetString(record, "palette")) {
			CopyStringBuffer(bitmap->palname, 256, *value);
		}
		if (created->type == I_SCROLLER_ELEM) {
			auto *scroller = static_cast<iScrollerElement *>(created);
			scroller->dir = GetInt(record, "dir");
			scroller->Value = GetInt(record, "value");
			scroller->maxValue = GetInt(record, "max_value");
			scroller->keyboard_delta = GetInt(record, "keyboard_delta");
		}
		break;
	}
	case I_TERRAIN_ELEM: {
		auto *terrain = static_cast<iTerrainElement *>(created);
		terrain->scale_strength = GetInt(record, "scale_strength");
		terrain->def_null_level = GetInt(record, "default_null_level");
		terrain->level_delta = GetInt(record, "level_delta");
		terrain->pX = GetInt(record, "pixel_x");
		terrain->pY = GetInt(record, "pixel_y");
		break;
	}
	case I_AVI_ELEM: {
		auto *avi = static_cast<iAVIElement *>(created);
		avi->border_type = GetInt(record, "border_type");
		avi->border_size = GetInt(record, "border_size");
		avi->border_level = GetInt(record, "border_level");
		avi->border_null_level = GetInt(record, "border_null_level");
		avi->ShSizeX = static_cast<short>(GetInt(record, "shape_size_x"));
		avi->ShSizeY = static_cast<short>(GetInt(record, "shape_size_y"));
		if (const auto value = GetString(record, "border_shape_file")) {
			if (!value->empty()) {
				avi->border_shape_file = CopyString(*value);
			}
		}
		if (const auto value = GetString(record, "ibs")) {
			if (!value->empty()) {
				avi->ibs = new ibsObject;
				avi->ibs->set_name(const_cast<char *>(value->c_str()));
			}
		}
		const auto *files = GetTableArray(record, "avi_files");
		if (files != nullptr) {
			for (const TomlValue &entry : *files) {
				if (!entry.is_string()) {
					return Fail(error, "iScreen AVI file name is not a string");
				}
				avi->add_name(entry.as_string(std::nothrow).c_str());
			}
		}
		if (const auto value = GetString(record, "file")) {
			CopyStringBuffer(avi->avi_name, 256, *value);
		}
		break;
	}
	case I_AVI_BORDER_ELEM: {
		auto *border = static_cast<iAVIBorderElement *>(created);
		border->border_type = GetInt(record, "border_type");
		border->border_size = GetInt(record, "border_size");
		border->border_level = GetInt(record, "border_level");
		border->border_null_level = GetInt(record, "border_null_level");
		border->dir = GetInt(record, "dir");
		border->ShapeX = GetInt(record, "shape_x");
		border->ShapeY = GetInt(record, "shape_y");
		if (const auto value = GetString(record, "shape_file")) {
			if (!value->empty()) {
				border->border_shape_file = CopyString(*value);
			}
		}
		break;
	}
	default:
		break;
	}

	*element = created;
	return true;
}

bool BuildEvent(const TomlTable &record, iScreenEvent **event, std::string *error) {
	auto *created = new iScreenEvent;
	created->flags = static_cast<short>(GetInt(record, "flags"));
	created->time = static_cast<short>(GetInt(record, "time", 1));
	const auto *codes = GetTableArray(record, "codes");
	if (codes != nullptr) {
		for (const TomlValue &entry : *codes) {
			if (!entry.is_integer()) {
				return Fail(error, "iScreen event scancode is not an integer");
			}
			created->add_scancode(static_cast<int>(entry.as_integer(std::nothrow)));
		}
	}
	const auto *commands = GetTableArray(record, "commands");
	if (commands != nullptr) {
		for (const TomlValue &entry : *commands) {
			if (!entry.is_table()) {
				return Fail(error, "iScreen event command is not a table");
			}
			const TomlTable &command_table = entry.as_table(std::nothrow);
			auto *command = new iScreenEventCommand;
			command->objType = static_cast<short>(GetInt(command_table, "obj_type", I_ABSENT));
			if (const auto value = GetString(command_table, "obj_id")) {
				if (!value->empty()) {
					command->init_objID(value->c_str());
				}
			}
			command->EvType = static_cast<short>(GetInt(command_table, "ev_type"));
			command->flags = static_cast<short>(GetInt(command_table, "flags"));
			command->value = static_cast<short>(GetInt(command_table, "value"));
			command->data0 = static_cast<short>(GetInt(command_table, "data0"));
			command->data1 = static_cast<short>(GetInt(command_table, "data1"));
			if (const auto value = GetString(command_table, "pvalue")) {
				if (!value->empty()) {
					const std::string converted = vangers::settings::utf8_to_cp866(*value);
					command->init_pvalue(const_cast<char *>(converted.c_str()));
				}
			}
			command->time = static_cast<short>(GetInt(command_table, "time", 1));
			command->start_time = static_cast<short>(GetInt(command_table, "start_time"));
			command->LineID = GetInt(command_table, "line_id");
			created->add_command(command);
		}
	}
	*event = created;
	return true;
}

iScreenObject *BuildObject(const TomlTable &record, bool terrain, std::string *error) {
	const bool trigger = GetFlag(record, "trigger");
	auto *object = trigger ? static_cast<iScreenObject *>(new iTriggerObject) : new iScreenObject;
	object->ID = static_cast<short>(GetInt(record, "id"));
	if (const auto name = GetString(record, "name")) {
		object->init_id(name->c_str());
	}
	object->PosX = GetInt(record, "x");
	object->PosY = GetInt(record, "y");
	object->SizeX = GetInt(record, "size_x");
	object->SizeY = GetInt(record, "size_y");
	object->ShadowSize = GetInt(record, "shadow_size");
	object->flags = GetInt(record, "flags");
	object->align_x = GetInt(record, "align_x");
	object->align_y = GetInt(record, "align_y");
	object->align_x_offs = GetInt(record, "align_offs_x");
	object->align_y_offs = GetInt(record, "align_offs_y");
	object->promptID = GetInt(record, "prompt_id");
	if (const auto value = GetString(record, "prompt_text")) {
		if (!value->empty()) {
			object->promptData = CopyString(vangers::settings::utf8_to_cp866(*value));
		}
	}
	object->curHeightScale = GetInt(record, "height_scale");
	object->HeightScaleDelta = GetInt(record, "height_scale_delta");
	object->SmoothLevel = GetInt(record, "smooth_level");
	object->SmoothDelta = GetInt(record, "smooth_delta");
	object->SmoothTime = GetInt(record, "smooth_time");
	object->SmoothCount = GetInt(record, "smooth_count");
	if (terrain) {
		object->flags |= OBJ_TERRAIN;
	}

	if (trigger) {
		auto *trig = static_cast<iTriggerObject *>(object);
		trig->num_state = GetInt(record, "num_state", 2);
		trig->state = GetInt(record, "state");
		trig->alloc_state();
	}
	const auto *elements = GetTableArray(record, "elements");
	if (elements != nullptr) {
		for (const TomlValue &entry : *elements) {
			if (!entry.is_table()) {
				return Fail(error, "iScreen element is not a table"), nullptr;
			}
			iScreenElement *element = nullptr;
			int state_index = -1;
			if (!BuildElement(entry.as_table(std::nothrow), &element, &state_index, error)) {
				return nullptr;
			}
			object->add_element(element);
			if (trigger && state_index >= 0) {
				auto *trig = static_cast<iTriggerObject *>(object);
				if (state_index >= trig->num_state) {
					Fail(error, "iScreen trigger state index is out of range");
					return nullptr;
				}
				trig->StateElem[state_index] = element;
			}
		}
	}

	if (trigger) {
		auto *trig = static_cast<iTriggerObject *>(object);
		for (int index = 0; index < trig->num_state; ++index) {
			if (trig->StateElem[index] == nullptr) {
				return Fail(error, "iScreen trigger state has no element"), nullptr;
			}
		}
	}

	const auto *events = GetTableArray(record, "events");
	if (events != nullptr) {
		for (const TomlValue &entry : *events) {
			if (!entry.is_table()) {
				return Fail(error, "iScreen object event is not a table"), nullptr;
			}
			iScreenEvent *event = nullptr;
			if (!BuildEvent(entry.as_table(std::nothrow), &event, error)) {
				return nullptr;
			}
			object->EventList->connect(event);
		}
	}

	return object;
}

bool AddNamedID(
	iScreen *screen,
	iListElement *object,
	short id,
	std::map<std::string, iListElement *> *ids,
	std::string *error
) {
	if (object == nullptr) {
		return true;
	}
	auto *obj_id = new iObjID;
	obj_id->init(object->ID_ptr.c_str(), id, object);
	if (!ids->emplace(object->ID_ptr, object).second) {
		return Fail(error, "duplicate iScreen object id: " + object->ID_ptr);
	}
	screen->ObjIDs->connect(obj_id);
	return true;
}

void ResolveCommand(
	iScreenEventCommand *command,
	const std::map<std::string, iListElement *> &ids,
	const std::map<std::string, iListElement *> &global_ids
) {
	if (command->objType == I_ABSENT || command->tmp_objID == nullptr) {
		command->obj = nullptr;
		command->objID = -1;
		return;
	}
	iListElement *target = nullptr;
	if (command->objType == I_SCREEN) {
		const auto global = global_ids.find(command->tmp_objID);
		if (global != global_ids.end()) {
			target = global->second;
		}
	}
	if (target == nullptr) {
		const auto local = ids.find(command->tmp_objID);
		if (local != ids.end()) {
			target = local->second;
		}
	}
	if (target == nullptr) {
		const auto global = global_ids.find(command->tmp_objID);
		if (global != global_ids.end()) {
			target = global->second;
		}
	}
	command->obj = target;
	switch (command->objType) {
	case I_OBJECT:
		command->objID = target != nullptr ? static_cast<iScreenObject *>(target)->ID : -1;
		break;
	case I_ELEMENT:
		command->objID = target != nullptr ? static_cast<iScreenElement *>(target)->ID : -1;
		break;
	case I_SCREEN:
		command->objID = target != nullptr ? static_cast<iScreen *>(target)->ID : -1;
		break;
	default:
		command->objID = -1;
		break;
	}
}

void ResolveEvents(
	iList *events,
	const std::map<std::string, iListElement *> &ids,
	const std::map<std::string, iListElement *> &global_ids
) {
	int remaining = events->Size;
	for (auto *event = static_cast<iScreenEvent *>(events->first);
		event != nullptr && remaining > 0;
		event = static_cast<iScreenEvent *>(event->next), --remaining) {
		int command_remaining = event->CommSeq->Size;
		for (auto *command = static_cast<iScreenEventCommand *>(event->CommSeq->first);
			command != nullptr && command_remaining > 0;
			command = static_cast<iScreenEventCommand *>(command->next), --command_remaining) {
			ResolveCommand(command, ids, global_ids);
		}
	}
}

} // namespace

bool LoadSourceIScreen(bool russian, std::string *error) {
	const std::string path =
		LayoutSourceRoot() + "/data/iscreen/" + (russian ? "oftr_ru.lua" : "oftr_en.lua");
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error, "cannot parse iScreen source " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "iScreen source root is not a table: " + path);
	}
	const TomlTable &root = document.as_table(std::nothrow);

	const auto num_fonts = GetInteger(root, "num_fonts");
	if (num_fonts && *num_fonts > 0) {
		if (vangers::legacy::hfont_table() != nullptr) {
			free_hfonts();
		}
		vangers::legacy::num_fonts() = *num_fonts;
	}
	init_hfonts();

	vangers::legacy::iscreen_dispatcher() = new iScreenDispatcher;
	std::map<std::string, iListElement *> global_ids;
	std::vector<ScreenBuild> screens;

	auto add_global_null = [&](const char *name) {
		auto *id = new iObjID;
		id->init(name, -1, nullptr);
		vangers::legacy::iscreen_dispatcher()->ScreenIDs->connect(id);
	};
	add_global_null("SELECTED_OBJ");
	add_global_null("TERRAIN_OBJ");

	if (const auto default_screen = GetString(root, "default_screen")) {
		vangers::legacy::iscreen_dispatcher()->t_scrID = CopyString(*default_screen);
	}

	const auto *texts = GetTableArray(root, "texts");
	if (texts != nullptr) {
		for (const TomlValue &entry : *texts) {
			if (!entry.is_table()) {
				return Fail(error, "iScreen text entry is not a table");
			}
			const TomlTable &record = entry.as_table(std::nothrow);
			auto *text = new iTextData;
			text->ID = GetInt(record, "id");
			if (const auto value = GetString(record, "file")) {
				text->fname = CopyString(*value);
			}
			if (const auto value = GetString(record, "object")) {
				text->objName = CopyString(*value);
			}
			vangers::legacy::iscreen_dispatcher()->texts->connect(text);
		}
	}

	const auto *screen_records = GetTableArray(root, "screens");
	if (screen_records == nullptr || screen_records->empty()) {
		return Fail(error, "iScreen source has no screens: " + path);
	}
	for (const TomlValue &entry : *screen_records) {
		if (!entry.is_table()) {
			return Fail(error, "iScreen screen entry is not a table");
		}
		const TomlTable &record = entry.as_table(std::nothrow);
		auto *screen = new iScreen;
		screen->ID = static_cast<short>(GetInt(record, "id"));
		if (const auto name = GetString(record, "name")) {
			screen->init_id(name->c_str());
		}
		screen->ScreenOffs = GetInt(record, "offs");
		screen->flags = GetInt(record, "flags");
		if (const auto value = GetString(record, "palette")) {
			if (!value->empty()) {
				screen->pal_name = CopyString(*value);
			}
		}
		if (const auto value = GetString(record, "default_object")) {
			if (!value->empty()) {
				screen->t_objID = CopyString(*value);
			}
		}
		vangers::legacy::iscreen_dispatcher()->connect(screen);
		auto *screen_id = new iObjID;
		screen_id->init(screen->ID_ptr.c_str(), screen->ID, screen);
		vangers::legacy::iscreen_dispatcher()->ScreenIDs->connect(screen_id);
		global_ids.emplace(screen->ID_ptr, screen);
		ScreenBuild build;
		build.screen = screen;
		screens.push_back(std::move(build));
	}

	for (const TomlValue &entry : *screen_records) {
		const TomlTable &record = entry.as_table(std::nothrow);
		const auto name = GetString(record, "name");
		if (!name) {
			return Fail(error, "iScreen screen has no name");
		}
		auto build =
			std::find_if(screens.begin(), screens.end(), [&](const ScreenBuild &candidate) {
				return candidate.screen->ID_ptr == *name;
			});
		if (build == screens.end()) {
			return Fail(error, "iScreen screen build is missing: " + *name);
		}
		iScreen *screen = build->screen;

		const auto *objects = GetTableArray(record, "objects");
		if (objects != nullptr) {
			for (const TomlValue &object_entry : *objects) {
				if (!object_entry.is_table()) {
					return Fail(error, "iScreen object is not a table");
				}
				iScreenObject *object =
					BuildObject(object_entry.as_table(std::nothrow), false, error);
				if (object == nullptr) {
					return false;
				}
				screen->add_object(object);
				if (!build->ids.emplace(object->ID_ptr, object).second) {
					return Fail(error, "duplicate iScreen object id: " + object->ID_ptr);
				}
				int remaining = object->ElementList->Size;
				for (auto *element = static_cast<iScreenElement *>(object->ElementList->first);
					element != nullptr && remaining > 0;
					element = static_cast<iScreenElement *>(element->next), --remaining) {
					if (!element->ID_ptr.empty() &&
						!AddNamedID(screen, element, element->ID, &build->ids, error)) {
						return false;
					}
				}
			}
		}
		const auto *terrain_objects = GetTableArray(record, "terrain_objects");
		if (terrain_objects != nullptr) {
			for (const TomlValue &object_entry : *terrain_objects) {
				if (!object_entry.is_table()) {
					return Fail(error, "iScreen terrain object is not a table");
				}
				iScreenObject *object =
					BuildObject(object_entry.as_table(std::nothrow), true, error);
				if (object == nullptr) {
					return false;
				}
				screen->add_terr_object(object);
			}
		}
		const auto *events = GetTableArray(record, "events");
		if (events != nullptr) {
			for (const TomlValue &event_entry : *events) {
				if (!event_entry.is_table()) {
					return Fail(error, "iScreen screen event is not a table");
				}
				iScreenEvent *event = nullptr;
				if (!BuildEvent(event_entry.as_table(std::nothrow), &event, error)) {
					return false;
				}
				screen->EventList->connect(event);
			}
		}
	}

	for (ScreenBuild &build : screens) {
		ResolveEvents(build.screen->EventList, build.ids, global_ids);
		int remaining = build.screen->objList->Size;
		for (auto *object = static_cast<iScreenObject *>(build.screen->objList->first);
			object != nullptr && remaining > 0;
			object = static_cast<iScreenObject *>(object->next), --remaining) {
			ResolveEvents(object->EventList, build.ids, global_ids);
		}
		if (build.screen->t_objID != nullptr) {
			const auto default_object = build.ids.find(build.screen->t_objID);
			if (default_object != build.ids.end()) {
				build.screen->dcurObj = static_cast<iScreenObject *>(default_object->second);
				build.screen->curObj = build.screen->dcurObj;
				build.screen->curObj->flags |= OBJ_SELECTED;
			}
		}
	}

	int remaining_screens = vangers::legacy::iscreen_dispatcher()->Size;
	for (auto *screen = static_cast<iScreen *>(vangers::legacy::iscreen_dispatcher()->first);
		screen != nullptr && remaining_screens > 0;
		screen = static_cast<iScreen *>(screen->next), --remaining_screens) {
		int object_remaining = screen->objList->Size;
		for (auto *object = static_cast<iScreenObject *>(screen->objList->first);
			object != nullptr && object_remaining > 0;
			object = static_cast<iScreenObject *>(object->next), --object_remaining) {
			object->init();
		}
		object_remaining = screen->TerrainList->Size;
		for (auto *object = static_cast<iScreenObject *>(screen->TerrainList->first);
			object != nullptr && object_remaining > 0;
			object = static_cast<iScreenObject *>(object->next), --object_remaining) {
			object->init();
		}
		screen->init_prompt();
	}
	free_hfonts();

	if (vangers::legacy::iscreen_dispatcher()->t_scrID != nullptr) {
		const auto default_screen = global_ids.find(vangers::legacy::iscreen_dispatcher()->t_scrID);
		if (default_screen != global_ids.end()) {
			vangers::legacy::iscreen_dispatcher()->curScr = static_cast<iScreen *>(default_screen->second);
		}
	}
	if (vangers::legacy::iscreen_dispatcher()->curScr == nullptr) {
		return Fail(error, "iScreen default screen is missing: " + path);
	}
	g_source_iscreen_active = true;
	return true;
}

bool SourceIScreenActive() {
	return g_source_iscreen_active;
}

} // namespace vangers::ui
