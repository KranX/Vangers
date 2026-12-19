// Development-only legacy UI content importer.
//
// Parses the original ACS/ActInt/iScreen `.scr` sources with the retained text
// parser and emits normalized JSON/TOML/Lua descriptions of the screen object
// graphs. The game build never compiles this file or the text parser path: it
// reads the generated scripts/data TOML/Lua instead.
//
// Usage (run from `data/`, include paths are resolved there):
//   vangers_ui_content_ir --emit-ir acs actint/acs_low.scr out/acs_low.json
//   vangers_ui_content_ir --emit-ir ml actint/aci_ml.scr out/aci_ml.json
//   vangers_ui_content_ir --emit-ir iscreen iscreen/oftr.scr out/oftr.json
//   vangers_ui_content_ir --emit-lua iscreen iscreen/oftr.scr scripts/data/iscreen/oftr_en.lua
//   vangers_ui_content_ir --emit-toml ml actint/aci_ml.scr out/aci_ml.toml
//   vangers_ui_content_ir --emit-lua ml actint/aci_ml.scr out/aci_ml.lua
//   vangers_ui_content_ir --emit-toml prm actint/aci_low.scr out/parameters.toml
//   vangers_ui_content_ir --emit-lua prm actint/aci_low.scr out/parameters.lua
//   vangers_ui_content_ir --emit-toml menus actint/aci_low.scr out/menus.toml
//   vangers_ui_content_ir --emit-lua menus actint/aci_low.scr out/menus.lua
//   vangers_ui_content_ir --emit-toml bitmaps actint/aci_low.scr out/bitmaps.toml
//   vangers_ui_content_ir --emit-lua bitmaps actint/aci_low.scr out/bitmaps.lua
//   vangers_ui_content_ir --emit-toml locations actint/aci_low.scr out/locations.toml
//   vangers_ui_content_ir --emit-lua locations actint/aci_low.scr out/locations.lua
//   vangers_ui_content_ir --emit-toml indicators actint/aci_low.scr out/indicators.toml
//   vangers_ui_content_ir --emit-lua indicators actint/aci_low.scr out/indicators.lua
//   vangers_ui_content_ir --emit-toml counters actint/aci_low.scr out/counters.toml
//   vangers_ui_content_ir --emit-lua counters actint/aci_low.scr out/counters.lua
//   vangers_ui_content_ir --emit-toml buttons actint/aci_low.scr out/hud_buttons.toml
//   vangers_ui_content_ir --emit-lua buttons actint/aci_low.scr out/hud_buttons.lua
//   vangers_ui_content_ir --emit-toml panels actint/aci_low.scr out/info_panels.toml
//   vangers_ui_content_ir --emit-lua panels actint/aci_low.scr out/info_panels.lua
//   vangers_ui_content_ir --emit-toml matrices actint/aci_low.scr out/matrices.toml
//   vangers_ui_content_ir --emit-lua matrices actint/aci_low.scr out/matrices.lua
//   vangers_ui_content_ir --emit-toml items actint/aci_low.scr out/items.toml
//   vangers_ui_content_ir --emit-lua items actint/aci_low.scr out/items.lua
//   vangers_ui_content_ir --emit-toml world actint/aci_low.scr out/world.toml
//   vangers_ui_content_ir --emit-lua world actint/aci_low.scr out/world.lua
//   vangers_ui_content_ir --emit-toml surfaces actint/aci_low.scr out/surfaces.toml
//   vangers_ui_content_ir --emit-lua surfaces actint/aci_low.scr out/surfaces.lua

#include "../legacy/legacy_state.h"
#include "../global.h"

#include "../actint/a_consts.h"
#include "../actint/aci_evnt.h"
#include "../actint/aci_scr.h"
#include "../actint/actint.h"
#include "../actint/mlstruct.h"
#include "../iscreen/iscreen.h"
#include "../settings/text_encoding.h"

#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

void LoadNativeAcsScreens(const char *fname, const char *bname);
void LoadNativeActInt(const char *fname, const char *bname);
void InitScreenFonts(void);

namespace {

using vangers::settings::cp866_to_utf8;

std::string escape_json(std::string_view text) {
	std::string out;
	out.reserve(text.size() + 8);
	for (const unsigned char c : text) {
		switch (c) {
		case '\"':
			out += "\\\"";
			break;
		case '\\':
			out += "\\\\";
			break;
		case '\b':
			out += "\\b";
			break;
		case '\f':
			out += "\\f";
			break;
		case '\n':
			out += "\\n";
			break;
		case '\r':
			out += "\\r";
			break;
		case '\t':
			out += "\\t";
			break;
		default:
			if (c < 0x20) {
				static const char *hex = "0123456789abcdef";
				out += "\\u00";
				out += hex[c >> 4];
				out += hex[c & 0xf];
			} else {
				out += static_cast<char>(c);
			}
			break;
		}
	}
	return out;
}

std::string json_string(const char *raw) {
	if (raw == nullptr)
		return "\"\"";
	// The dev parser stores source line breaks inside quoted strings as the
	// 0x1f/0x1e marker pair so the line tokenizer keeps the token intact.
	std::string text;
	text.reserve(std::strlen(raw));
	for (const char *p = raw; *p; ++p) {
		if (*p == 0x1f) {
			text += '\r';
		} else if (*p == 0x1e) {
			text += '\n';
		} else {
			text += *p;
		}
	}
	return "\"" + escape_json(cp866_to_utf8(text)) + "\"";
}

const char *resource_type_name(int type) {
	switch (type) {
	case ACS_BMP:
		return "bmp";
	case ACS_BML:
		return "bml";
	case ACS_BMO:
		return "bmo";
	case ACS_XBM:
		return "xbm";
	default:
		return nullptr;
	}
}

const char *object_type_name(int type) {
	switch (type) {
	case ACS_BASE_OBJ:
		return "base";
	case ACS_INPUT_FIELD_OBJ:
		return "input_field";
	case ACS_SCROLLER_OBJ:
		return "scroller";
	default:
		return nullptr;
	}
}

const char *command_name(int code) {
	switch (code) {
	case ACS_SET_RESOURCE:
		return "set_resource";
	case ACS_EXEC_SEQUENCE:
		return "exec_sequence";
	case ACS_EXT_EVENT:
		return "ext_event";
	case ACS_EXIT:
		return "exit";
	case ACS_CHANGE_SCROLLER:
		return "change_scroller";
	case ACS_INPUT_STRING:
		return "input_string";
	case ACS_CHANGE_STR_STATE:
		return "change_str_state";
	default:
		return nullptr;
	}
}

const char *key_name(int code) {
	switch (code) {
	case ACS_STARTUP_KEY:
		return "startup";
	case -1:
		return "mouse_left_press";
	case -2:
		return "mouse_right_press";
	case -4:
		return "mouse_left_move";
	case -5:
		return "mouse_right_move";
	default:
		return nullptr;
	}
}

template<typename T> T *next_item(T *item) {
	return static_cast<T *>(item->next);
}

struct EffectiveGeometry {
	int x = 0;
	int y = 0;
	int w = 0;
	int h = 0;
	int resource = -1;
	int frame = 0;
	bool resolved = false;
};

aciScreenResource *find_resource(aciScreen *screen, int id) {
	for (auto *resource = static_cast<aciScreenResource *>(screen->resources->fPtr);
		resource != nullptr;
		resource = next_item(resource)) {
		if (resource->ID == id)
			return resource;
	}
	for (auto *resource = static_cast<aciScreenResource *>(vangers::legacy::screen_dispatcher()->resources->fPtr);
		resource != nullptr;
		resource = next_item(resource)) {
		if (resource->ID == id)
			return resource;
	}
	return nullptr;
}

// The ACS source declares the object boxes in the startup `set_resource`
// commands, not on the object itself. Resolve them the same way
// aciScreenDispatcher::SetResource does so the IR contains the live geometry.
EffectiveGeometry resolve_geometry(aciScreen *screen, aciScreenObject *object) {
	EffectiveGeometry result;
	result.x = object->PosX;
	result.y = object->PosY;
	result.w = object->SizeX;
	result.h = object->SizeY;
	result.resource = object->ResID;
	result.frame = object->curFrame;

	for (auto *event = static_cast<aciScreenEvent *>(object->events->fPtr); event != nullptr;
		event = next_item(event)) {
		bool startup = false;
		for (auto *key = static_cast<aciScreenKey *>(event->keyObj->codes->fPtr); key != nullptr;
			key = next_item(key)) {
			if (key->code == ACS_STARTUP_KEY) {
				startup = true;
				break;
			}
		}
		if (!startup)
			continue;
		for (auto *command = static_cast<aciScreenEventCommand *>(event->commSeq->fPtr);
			command != nullptr;
			command = next_item(command)) {
			if (command->code != ACS_SET_RESOURCE || command->data[0] != object->ID)
				continue;
			aciScreenResource *resource = find_resource(screen, command->data[1]);
			if (resource == nullptr)
				continue;
			result.resource = resource->ID;
			result.frame = command->data[2];
			if (resource->type == ACS_BMO) {
				auto *bmo = static_cast<aciScreenResourceBMO *>(resource);
				result.x = bmo->OffsX;
				result.y = bmo->OffsY;
				result.w = bmo->SizeX;
				result.h = bmo->SizeY;
			} else if (resource->type == ACS_XBM) {
				auto *xbm = static_cast<aciScreenResourceXBM *>(resource);
				result.x = xbm->PosX;
				result.y = xbm->PosY;
				result.w = xbm->SizeX;
				result.h = xbm->SizeY;
			} else if (resource->type == ACS_BMP) {
				auto *bmp = static_cast<aciScreenResourceBMP *>(resource);
				result.w = bmp->SizeX;
				result.h = bmp->SizeY;
			} else if (resource->type == ACS_BML) {
				auto *bml = static_cast<aciScreenResourceBML *>(resource);
				result.w = bml->SizeX;
				result.h = bml->SizeY;
			}
			result.resolved = true;
			return result;
		}
	}
	return result;
}

void write_optional_name(std::ostringstream &out, const char *name) {
	if (name == nullptr) {
		out << "null";
	} else {
		out << '"' << name << '"';
	}
}

void write_events(std::ostringstream &out, XList *events, int indent) {
	const std::string pad(static_cast<std::size_t>(indent), ' ');
	const std::string pad2(static_cast<std::size_t>(indent + 2), ' ');
	out << "[";
	bool first_event = true;
	for (auto *event = static_cast<aciScreenEvent *>(events->fPtr); event != nullptr;
		event = next_item(event)) {
		if (!first_event)
			out << ",";
		first_event = false;
		out << "\n" << pad2 << "{\n";
		out << pad2 << "  \"max_timer\": " << event->MaxTimer << ",\n";
		out << pad2 << "  \"keys\": [";
		bool first_key = true;
		for (auto *key = static_cast<aciScreenKey *>(event->keyObj->codes->fPtr); key != nullptr;
			key = next_item(key)) {
			if (!first_key)
				out << ", ";
			first_key = false;
			out << "{\"key\": " << key->code << ", \"name\": ";
			write_optional_name(out, key_name(key->code));
			out << "}";
		}
		out << "],\n";
		out << pad2 << "  \"commands\": [";
		bool first_command = true;
		for (auto *command = static_cast<aciScreenEventCommand *>(event->commSeq->fPtr);
			command != nullptr;
			command = next_item(command)) {
			if (!first_command)
				out << ",";
			first_command = false;
			out << "\n" << pad2 << "    {\"code\": " << command->code << ", \"name\": ";
			write_optional_name(out, command_name(command->code));
			out << ", \"start_time\": " << command->StartTimer << ", \"data\": [";
			for (int i = 0; i < 4; ++i) {
				if (i != 0)
					out << ", ";
				out << command->data[i];
			}
			out << "]}";
		}
		if (!first_command)
			out << "\n" << pad2 << "  ";
		out << "]\n";
		out << pad2 << "}";
	}
	if (!first_event)
		out << "\n" << pad;
	out << "]";
}

void write_resources(std::ostringstream &out, XList *resources, int indent) {
	const std::string pad(static_cast<std::size_t>(indent), ' ');
	const std::string pad2(static_cast<std::size_t>(indent + 2), ' ');
	out << "[";
	bool first = true;
	for (auto *resource = static_cast<aciScreenResource *>(resources->fPtr); resource != nullptr;
		resource = next_item(resource)) {
		if (!first)
			out << ",";
		first = false;
		out << "\n" << pad2 << "{";
		out << "\"id\": " << resource->ID << ", \"type\": ";
		write_optional_name(out, resource_type_name(resource->type));
		out << ", \"flags\": " << resource->flags << ", \"file\": " << json_string(resource->fname);
		if ((resource->flags & ACS_BUILD_RESOURCE) != 0) {
			out << ", \"build\": true";
			if (resource->type == ACS_BMO) {
				const auto *bmo = static_cast<const aciScreenResourceBMO *>(resource);
				out << ", \"offs_x\": " << bmo->OffsX << ", \"offs_y\": " << bmo->OffsY
					<< ", \"size_x\": " << bmo->SizeX << ", \"size_y\": " << bmo->SizeY;
			}
		}
		out << "}";
	}
	if (!first)
		out << "\n" << pad;
	out << "]";
}

void write_sequences(std::ostringstream &out, XList *sequences, int indent) {
	const std::string pad(static_cast<std::size_t>(indent), ' ');
	const std::string pad2(static_cast<std::size_t>(indent + 2), ' ');
	out << "[";
	bool first = true;
	for (auto *sequence = static_cast<aciScreenFrameSequence *>(sequences->fPtr);
		sequence != nullptr;
		sequence = next_item(sequence)) {
		if (!first)
			out << ",";
		first = false;
		out << "\n"
			<< pad2 << "{\"id\": " << sequence->ID << ", \"resource\": " << sequence->ResourceID
			<< ", \"start\": " << sequence->StartFrame << ", \"end\": " << sequence->EndFrame
			<< ", \"delta\": " << sequence->FrameDelta << "}";
	}
	if (!first)
		out << "\n" << pad;
	out << "]";
}

void write_objects(std::ostringstream &out, aciScreen *screen, int indent) {
	const std::string pad(static_cast<std::size_t>(indent), ' ');
	const std::string pad2(static_cast<std::size_t>(indent + 2), ' ');
	out << "[";
	bool first = true;
	for (auto *object = static_cast<aciScreenObject *>(screen->objList->fPtr); object != nullptr;
		object = next_item(object)) {
		if (!first)
			out << ",";
		first = false;
		const EffectiveGeometry geometry = resolve_geometry(screen, object);
		out << "\n" << pad2 << "{\n";
		out << pad2 << "  \"id\": " << object->ID << ",\n";
		out << pad2 << "  \"type\": ";
		write_optional_name(out, object_type_name(object->type));
		out << ",\n";
		out << pad2 << "  \"x\": " << geometry.x << ", \"y\": " << geometry.y
			<< ", \"w\": " << geometry.w << ", \"h\": " << geometry.h << ",\n";
		out << pad2 << "  \"declared\": {\"x\": " << object->PosX << ", \"y\": " << object->PosY
			<< ", \"w\": " << object->SizeX << ", \"h\": " << object->SizeY << "},\n";
		out << pad2 << "  \"flags\": " << object->flags << ", \"resource\": " << geometry.resource
			<< ", \"frame\": " << geometry.frame << ",\n";

		if (object->type == ACS_INPUT_FIELD_OBJ) {
			const auto *field = static_cast<const aciScreenInputField *>(object);
			out << pad2 << "  \"input\": {";
			out << "\"font\": " << field->font
				<< ", \"iscreen_font\": " << (field->flags & ACS_ISCREEN_FONT ? "true" : "false")
				<< ", \"string_len\": " << field->MaxStrLen << ", \"space\": " << field->Space
				<< ", \"align\": \"" << ((field->flags & ACS_ALIGN_CENTER) != 0 ? "center" : "left")
				<< "\", "
				<< "\"colors\": [" << field->Color0 << ", " << field->Color1 << ", "
				<< field->Color2 << "], \"string\": " << json_string(field->string) << "},\n";
		} else if (object->type == ACS_SCROLLER_OBJ) {
			const auto *scroller = static_cast<const aciScreenScroller *>(object);
			out << pad2 << "  \"scroller\": {";
			out << "\"max_value\": " << scroller->MaxValue << ", \"colors\": [" << scroller->Color
				<< ", " << scroller->BackColor << "], \"resource\": " << scroller->ScrResID
				<< ", \"secondary_resource\": " << scroller->sResID
				<< ", \"active_w\": " << scroller->ActiveSX
				<< ", \"active_h\": " << scroller->ActiveSY
				<< ", \"background\": " << (scroller->flags & ACS_BACK_RES ? "true" : "false")
				<< "},\n";
		}

		out << pad2 << "  \"sequences\": ";
		write_sequences(out, object->frameSeq, indent + 2);
		out << ",\n";
		out << pad2 << "  \"events\": ";
		write_events(out, object->events, indent + 2);
		out << "\n" << pad2 << "}";
	}
	if (!first)
		out << "\n" << pad;
	out << "]";
}

void write_screen(std::ostringstream &out, aciScreen *screen, int indent) {
	const std::string pad(static_cast<std::size_t>(indent), ' ');
	const std::string pad2(static_cast<std::size_t>(indent + 2), ' ');
	out << "{\n";
	out << pad2 << "\"id\": " << screen->ID << ",\n";
	out << pad2 << "\"flags\": " << screen->flags << ",\n";
	out << pad2 << "\"background\": " << screen->backResID << ",\n";
	out << pad2 << "\"resources\": ";
	write_resources(out, screen->resources, indent + 2);
	out << ",\n";
	out << pad2 << "\"objects\": ";
	write_objects(out, screen, indent + 2);
	out << ",\n";
	out << pad2 << "\"events\": ";
	write_events(out, screen->events, indent + 2);
	out << "\n" << pad << "}";
}

bool emit_acs_ir(const char *source, const char *output) {
	LoadNativeAcsScreens(source, nullptr);
	if (vangers::legacy::screen_dispatcher() == nullptr) {
		std::cerr << "failed to parse ACS source: " << source << std::endl;
		return false;
	}

	std::ostringstream json;
	json << "{\n";
	json << "  \"dialect\": \"acs\",\n";
	json << "  \"source\": " << json_string(source) << ",\n";
	json << "  \"global_resources\": ";
	write_resources(json, vangers::legacy::screen_dispatcher()->resources, 2);
	json << ",\n";
	json << "  \"screens\": [";
	bool first = true;
	for (auto *screen = static_cast<aciScreen *>(vangers::legacy::screen_dispatcher()->scrList->fPtr); screen != nullptr;
		screen = next_item(screen)) {
		if (!first)
			json << ",";
		first = false;
		json << "\n    ";
		write_screen(json, screen, 4);
	}
	if (!first)
		json << "\n  ";
	json << "]\n";
	json << "}\n";

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = json.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_iscreen_ir(const char *source, const char *output) {
	InitScreenFonts();
	LoadNativeIScreen(source, nullptr, false);
	if (vangers::legacy::iscreen_dispatcher() == nullptr) {
		std::cerr << "failed to parse iScreen source: " << source << std::endl;
		return false;
	}

	std::ostringstream json;
	json << "{\n";
	json << "  \"dialect\": \"iscreen\",\n";
	json << "  \"source\": " << json_string(source) << ",\n";
	json << "  \"screens\": [";
	bool first = true;
	int remaining_screens = vangers::legacy::iscreen_dispatcher()->Size;
	for (auto *screen = static_cast<iScreen *>(vangers::legacy::iscreen_dispatcher()->first);
		screen != nullptr && remaining_screens > 0;
		screen = next_item(screen), --remaining_screens) {
		if (!first)
			json << ",";
		first = false;
		int objects = 0;
		int remaining_objects = screen->objList->Size;
		for (auto *object = static_cast<iScreenObject *>(screen->objList->first);
			object != nullptr && remaining_objects > 0;
			object = next_item(object), --remaining_objects) {
			++objects;
		}
		int events = 0;
		int remaining_events = screen->EventList->Size;
		for (auto *event = static_cast<iScreenEvent *>(screen->EventList->first);
			event != nullptr && remaining_events > 0;
			event = next_item(event), --remaining_events) {
			++events;
		}
		json << "\n    {\"id\": " << json_string(screen->ID_ptr.c_str())
			 << ", \"offs\": " << screen->ScreenOffs << ", \"flags\": " << screen->flags
			 << ", \"objects\": " << objects << ", \"events\": " << events << "}";
	}
	if (!first)
		json << "\n  ";
	json << "]\n";
	json << "}\n";

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = json.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

const char *iscreen_element_type(int type) {
	switch (type) {
	case I_STRING_ELEM:
		return "string";
	case I_BITMAP_ELEM:
		return "bitmap";
	case I_SCROLLER_ELEM:
		return "scroller";
	case I_TERRAIN_ELEM:
		return "terrain";
	case I_S_STRING_ELEM:
		return "s_string";
	case I_AVI_ELEM:
		return "avi";
	case I_AVI_BORDER_ELEM:
		return "avi_border";
	default:
		return "unknown";
	}
}

void write_iscreen_string(std::ostringstream &out, const char *value) {
	out << (value != nullptr ? json_string(value) : "\"\"");
}

void write_iscreen_string_list(std::ostringstream &out, iList *list) {
	out << "[";
	int remaining = list->Size;
	bool first = true;
	for (auto *item = static_cast<iListElement *>(list->first); item != nullptr && remaining > 0;
		item = next_item(item), --remaining) {
		if (!first)
			out << ", ";
		first = false;
		out << json_string(item->ID_ptr.c_str());
	}
	out << "]";
}
void write_iscreen_event(std::ostringstream &out, iScreenEvent *event, const std::string &path) {
	out << "\n[[" << path << "]]\n";
	out << "flags = " << event->flags << "\n";
	out << "time = " << event->time << "\n";
	out << "codes = [";
	int remaining = event->codes->Size;
	bool first = true;
	for (auto *code = static_cast<iScanCode *>(event->codes->first);
		code != nullptr && remaining > 0;
		code = next_item(code), --remaining) {
		if (!first)
			out << ", ";
		first = false;
		out << code->code;
	}
	out << "]\n";
	remaining = event->CommSeq->Size;
	for (auto *command = static_cast<iScreenEventCommand *>(event->CommSeq->first);
		command != nullptr && remaining > 0;
		command = next_item(command), --remaining) {
		out << "\n[[" << path << ".commands]]\n";
		out << "obj_type = " << command->objType << "\n";
		out << "obj_id = ";
		write_iscreen_string(out, command->tmp_objID);
		out << "\n";
		out << "ev_type = " << command->EvType << "\n";
		out << "flags = " << command->flags << "\n";
		out << "value = " << command->value << "\n";
		out << "data0 = " << command->data0 << "\n";
		out << "data1 = " << command->data1 << "\n";
		out << "pvalue = ";
		write_iscreen_string(out, command->pvalue);
		out << "\n";
		out << "time = " << command->time << "\n";
		out << "start_time = " << command->start_time << "\n";
		out << "line_id = " << command->LineID << "\n";
	}
}

void write_iscreen_element(std::ostringstream &out, iScreenElement *element, int state_index) {
	out << "\n[[screens.objects.elements]]\n";
	out << "type = \"" << iscreen_element_type(element->type) << "\"\n";
	out << "id = " << element->ID << "\n";
	out << "name = ";
	write_iscreen_string(out, element->ID_ptr.c_str());
	out << "\n";
	out << "x = " << element->lX << "\n";
	out << "y = " << element->lY << "\n";
	out << "size_x = " << element->SizeX << "\n";
	out << "size_y = " << element->SizeY << "\n";
	out << "scale = " << element->scale << "\n";
	out << "scale_delta = " << element->scale_delta << "\n";
	out << "terrain_num = " << element->terrainNum << "\n";
	out << "align_x = " << element->align_x << "\n";
	out << "align_y = " << element->align_y << "\n";
	out << "align_offs_x = " << element->align_x_offs << "\n";
	out << "align_offs_y = " << element->align_y_offs << "\n";
	out << "flags = " << element->flags << "\n";
	out << "null_level = " << element->null_level << "\n";
	out << "state_index = " << state_index << "\n";

	switch (element->type) {
	case I_STRING_ELEM: {
		const auto *text = static_cast<iStringElement *>(element);
		out << "font = " << text->font << "\n";
		out << "space = " << text->space << "\n";
		out << "text = ";
		write_iscreen_string(out, text->string);
		out << "\n";
		break;
	}
	case I_S_STRING_ELEM: {
		const auto *text = static_cast<iS_StringElement *>(element);
		out << "font = " << text->font << "\n";
		out << "space = " << text->space << "\n";
		out << "text = ";
		write_iscreen_string(out, text->string);
		out << "\n";
		break;
	}
	case I_BITMAP_ELEM:
	case I_SCROLLER_ELEM: {
		const auto *bitmap = static_cast<iBitmapElement *>(element);
		out << "bmp_size_x = " << bitmap->bSizeX << "\n";
		out << "bmp_size_y = " << bitmap->bSizeY << "\n";
		out << "bmp_null_level = " << bitmap->bmp_null_level << "\n";
		out << "bmp_files = ";
		write_iscreen_string_list(out, bitmap->bmp_names);
		out << "\n";
		out << "pal_files = ";
		write_iscreen_string_list(out, bitmap->pal_names);
		out << "\n";
		out << "file = ";
		write_iscreen_string(out, bitmap->fname);
		out << "\n";
		out << "palette = ";
		write_iscreen_string(out, bitmap->palname);
		out << "\n";
		out << "border_shape_file = ";
		write_iscreen_string(out, bitmap->border_shape_file);
		out << "\n";
		out << "shape_size_x = " << bitmap->ShSizeX << "\n";
		out << "shape_size_y = " << bitmap->ShSizeY << "\n";
		out << "ibs = ";
		write_iscreen_string(out, bitmap->ibs != nullptr ? bitmap->ibs->name : nullptr);
		out << "\n";
		if (element->type == I_SCROLLER_ELEM) {
			const auto *scroller = static_cast<iScrollerElement *>(element);
			out << "dir = " << scroller->dir << "\n";
			out << "value = " << scroller->Value << "\n";
			out << "max_value = " << scroller->maxValue << "\n";
			out << "keyboard_delta = " << scroller->keyboard_delta << "\n";
		}
		break;
	}
	case I_TERRAIN_ELEM: {
		const auto *terrain = static_cast<iTerrainElement *>(element);
		out << "scale_strength = " << terrain->scale_strength << "\n";
		out << "default_null_level = " << terrain->def_null_level << "\n";
		out << "level_delta = " << terrain->level_delta << "\n";
		out << "pixel_x = " << terrain->pX << "\n";
		out << "pixel_y = " << terrain->pY << "\n";
		break;
	}
	case I_AVI_ELEM: {
		const auto *avi = static_cast<iAVIElement *>(element);
		out << "avi_files = ";
		write_iscreen_string_list(out, avi->avi_ids);
		out << "\n";
		out << "file = ";
		write_iscreen_string(out, avi->avi_name);
		out << "\n";
		out << "border_type = " << avi->border_type << "\n";
		out << "border_size = " << avi->border_size << "\n";
		out << "border_level = " << avi->border_level << "\n";
		out << "border_null_level = " << avi->border_null_level << "\n";
		out << "border_shape_file = ";
		write_iscreen_string(out, avi->border_shape_file);
		out << "\n";
		out << "shape_size_x = " << avi->ShSizeX << "\n";
		out << "shape_size_y = " << avi->ShSizeY << "\n";
		out << "ibs = ";
		write_iscreen_string(out, avi->ibs != nullptr ? avi->ibs->name : nullptr);
		out << "\n";
		break;
	}
	case I_AVI_BORDER_ELEM: {
		const auto *border = static_cast<iAVIBorderElement *>(element);
		out << "border_type = " << border->border_type << "\n";
		out << "border_size = " << border->border_size << "\n";
		out << "border_level = " << border->border_level << "\n";
		out << "border_null_level = " << border->border_null_level << "\n";
		out << "dir = " << border->dir << "\n";
		out << "shape_file = ";
		write_iscreen_string(out, border->border_shape_file);
		out << "\n";
		out << "shape_x = " << border->ShapeX << "\n";
		out << "shape_y = " << border->ShapeY << "\n";
		break;
	}
	default:
		break;
	}
}

void write_iscreen_object(std::ostringstream &out, iScreenObject *object, const char *path) {
	out << "\n[[" << path << "]]\n";
	out << "id = ";
	out << object->ID << "\n";
	out << "name = ";
	write_iscreen_string(out, object->ID_ptr.c_str());
	out << "\n";
	out << "x = " << object->PosX << "\n";
	out << "y = " << object->PosY << "\n";
	out << "size_x = " << object->SizeX << "\n";
	out << "size_y = " << object->SizeY << "\n";
	out << "shadow_size = " << object->ShadowSize << "\n";
	out << "flags = " << object->flags << "\n";
	out << "align_x = " << object->align_x << "\n";
	out << "align_y = " << object->align_y << "\n";
	out << "align_offs_x = " << object->align_x_offs << "\n";
	out << "align_offs_y = " << object->align_y_offs << "\n";
	out << "prompt_id = " << object->promptID << "\n";
	out << "prompt_text = ";
	write_iscreen_string(out, object->promptData);
	out << "\n";
	out << "height_scale = " << object->curHeightScale << "\n";
	out << "height_scale_delta = " << object->HeightScaleDelta << "\n";
	out << "smooth_level = " << object->SmoothLevel << "\n";
	out << "smooth_delta = " << object->SmoothDelta << "\n";
	out << "smooth_time = " << object->SmoothTime << "\n";
	out << "smooth_count = " << object->SmoothCount << "\n";
	const bool trigger = (object->flags & OBJ_TRIGGER) != 0;
	out << "trigger = " << (trigger ? "true" : "false") << "\n";
	std::map<iScreenElement *, int> state_indices;
	if (trigger) {
		const auto *trig = static_cast<iTriggerObject *>(object);
		out << "num_state = " << trig->num_state << "\n";
		out << "state = " << trig->state << "\n";
		for (int index = 0; index < trig->num_state; ++index) {
			if (trig->StateElem != nullptr && trig->StateElem[index] != nullptr) {
				state_indices[static_cast<iScreenElement *>(trig->StateElem[index])] = index;
			}
		}
	}

	int remaining = object->ElementList->Size;
	for (auto *element = static_cast<iScreenElement *>(object->ElementList->first);
		element != nullptr && remaining > 0;
		element = next_item(element), --remaining) {
		const auto found = state_indices.find(element);
		write_iscreen_element(out, element, found != state_indices.end() ? found->second : -1);
	}
	remaining = object->EventList->Size;
	for (auto *event = static_cast<iScreenEvent *>(object->EventList->first);
		event != nullptr && remaining > 0;
		event = next_item(event), --remaining) {
		write_iscreen_event(out, event, std::string(path) + ".events");
	}
}

void write_iscreen_toml(std::ostringstream &out, const char *source) {
	out << "# Generated from " << source << " by vangers_ui_content_ir.\n";
	out << "# Native iScreen compatibility graph; do not edit by hand.\n";
	out << "num_fonts = " << vangers::legacy::num_fonts() << "\n";
	out << "default_screen = ";
	write_iscreen_string(out, vangers::legacy::iscreen_dispatcher()->t_scrID);
	out << "\n";

	int remaining = vangers::legacy::iscreen_dispatcher()->texts->Size;
	for (auto *text = static_cast<iTextData *>(vangers::legacy::iscreen_dispatcher()->texts->first);
		text != nullptr && remaining > 0;
		text = next_item(text), --remaining) {
		out << "\n[[texts]]\n";
		out << "id = " << text->ID << "\n";
		out << "file = ";
		write_iscreen_string(out, text->fname);
		out << "\n";
		out << "object = ";
		write_iscreen_string(out, text->objName);
		out << "\n";
	}

	remaining = vangers::legacy::iscreen_dispatcher()->Size;
	for (auto *screen = static_cast<iScreen *>(vangers::legacy::iscreen_dispatcher()->first); screen != nullptr && remaining > 0;
		screen = next_item(screen), --remaining) {
		out << "\n[[screens]]\n";
		out << "id = " << screen->ID << "\n";
		out << "name = ";
		write_iscreen_string(out, screen->ID_ptr.c_str());
		out << "\n";
		out << "offs = " << screen->ScreenOffs << "\n";
		out << "flags = " << screen->flags << "\n";
		out << "palette = ";
		write_iscreen_string(out, screen->pal_name);
		out << "\n";
		out << "default_object = ";
		write_iscreen_string(out, screen->t_objID);
		out << "\n";

		int object_remaining = screen->objList->Size;
		for (auto *object = static_cast<iScreenObject *>(screen->objList->first);
			object != nullptr && object_remaining > 0;
			object = next_item(object), --object_remaining) {
			write_iscreen_object(out, object, "screens.objects");
		}
		object_remaining = screen->TerrainList->Size;
		for (auto *object = static_cast<iScreenObject *>(screen->TerrainList->first);
			object != nullptr && object_remaining > 0;
			object = next_item(object), --object_remaining) {
			write_iscreen_object(out, object, "screens.terrain_objects");
		}
		object_remaining = screen->EventList->Size;
		for (auto *event = static_cast<iScreenEvent *>(screen->EventList->first);
			event != nullptr && object_remaining > 0;
			event = next_item(event), --object_remaining) {
			write_iscreen_event(out, event, "screens.events");
		}
	}
}

bool emit_iscreen_toml(const char *source, const char *output) {
	InitScreenFonts();
	LoadNativeIScreen(source, nullptr, false);
	if (vangers::legacy::iscreen_dispatcher() == nullptr) {
		std::cerr << "failed to parse iScreen source: " << source << std::endl;
		return false;
	}
	std::ostringstream toml;
	write_iscreen_toml(toml, source);
	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_iscreen_lua(const char *source, const char *output) {
	InitScreenFonts();
	LoadNativeIScreen(source, nullptr, false);
	if (vangers::legacy::iscreen_dispatcher() == nullptr) {
		std::cerr << "failed to parse iScreen source: " << source << std::endl;
		return false;
	}
	std::ostringstream toml;
	write_iscreen_toml(toml, source);
	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	file << "-- Generated by vangers_ui_content_ir --emit-lua iscreen from " << source << ".\n";
	file << "-- Do not edit by hand; regenerate after changing the legacy iScreen sources.\n";
	file << "return [=[\n";
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file << "]=]\n";
	return file.good();
}

void write_json_int_array(std::ostringstream &json, const int *values, int count) {
	json << "[";
	for (int index = 0; index < count; ++index) {
		if (index != 0)
			json << ",";
		json << values[index];
	}
	json << "]";
}

std::vector<int> collect_key_codes(const aKeyObj *keys) {
	std::vector<int> codes;
	if (keys == nullptr || keys->codes == nullptr) {
		return codes;
	}
	int remaining = keys->codes->Size;
	for (auto *key = static_cast<iScanCode *>(keys->codes->first); key != nullptr && remaining > 0;
		key = next_item(key), --remaining) {
		codes.push_back(key->code);
	}
	return codes;
}

void write_ml_commands(std::ostringstream &json, aciML_Event *event) {
	json << "[";
	bool first = true;
	int remaining = event->commands->Size;
	for (auto *command = static_cast<aciML_EventCommand *>(event->commands->first);
		command != nullptr && remaining > 0;
		command = next_item(command), --remaining) {
		if (!first)
			json << ",";
		first = false;
		json << "{\"code\":" << command->code << ",\"data0\":" << command->data0
			 << ",\"data1\":" << command->data1 << ",\"start_time\":" << command->start_timer
			 << "}";
	}
	json << "]";
}

void write_ml_events(std::ostringstream &json, aciML_Data *data) {
	json << "[";
	bool first = true;
	int remaining_events = data->event_list->Size;
	for (auto *event = static_cast<aciML_Event *>(data->event_list->first);
		event != nullptr && remaining_events > 0;
		event = next_item(event), --remaining_events) {
		if (!first)
			json << ",";
		first = false;
		json << "\n          {\"startup\":" << event->startupType << ",\"data\":" << event->data
			 << ",\"rnd_value\":" << event->rndValue << ",\"channel\":" << event->ChannelID
			 << ",\"priority\":" << event->priority << ",\"active_time\":" << event->active_time
			 << ",\"flags\":" << event->flags << ",\"keys\":[";
		bool first_key = true;
		int remaining_keys = event->keys->codes->Size;
		for (auto *key = static_cast<iScanCode *>(event->keys->codes->first);
			key != nullptr && remaining_keys > 0;
			key = next_item(key), --remaining_keys) {
			if (!first_key)
				json << ",";
			first_key = false;
			json << key->code;
		}
		json << "],\"commands\":";
		write_ml_commands(json, event);
		json << "}";
	}
	json << "]";
}

void write_ml_dataset(std::ostringstream &json, aciML_DataSet *dataset, int indent) {
	const std::string pad(static_cast<std::size_t>(indent), ' ');
	json << "{\n"
		 << pad << "  \"id\": " << dataset->ID << ",\n"
		 << pad << "  \"speech_channel\": " << dataset->SpeechChannel << ",\n"
		 << pad << "  \"speech_priority\": ";
	write_json_int_array(json, dataset->SpeechPriority, AML_MAX_SPEECH_MODE);
	json << ",\n" << pad << "  \"data\": [";
	bool first_data = true;
	int remaining_data = dataset->ml_data->Size;
	for (auto *data = static_cast<aciML_Data *>(dataset->ml_data->first);
		data != nullptr && remaining_data > 0;
		data = next_item(data), --remaining_data) {
		if (!first_data)
			json << ",";
		first_data = false;
		json << "\n"
			 << pad << "    {\"id\":" << data->ID << ",\"channel\":" << data->ChannelID
			 << ",\"flags\":" << data->flags << ",\"name\":" << json_string(data->name)
			 << ",\"events\":";
		write_ml_events(json, data);
		json << "}";
	}
	if (!first_data)
		json << "\n" << pad << "  ";
	json << "],\n" << pad << "  \"items\": [";
	bool first_item = true;
	int remaining_items = dataset->items->Size;
	for (auto *item = static_cast<aciML_ItemData *>(dataset->items->first);
		item != nullptr && remaining_items > 0;
		item = next_item(item), --remaining_items) {
		if (!first_item)
			json << ",";
		first_item = false;
		json << "\n"
			 << pad << "    {\"item\":" << item->ItemID << ",\"null_level\":" << item->NullLevel
			 << ",\"frame\":" << json_string(item->frameName) << "}";
	}
	if (!first_item)
		json << "\n" << pad << "  ";
	json << "],\n" << pad << "  \"sequences\": [";
	bool first_sequence = true;
	int remaining_sequences = dataset->seq_list->Size;
	for (auto *sequence = static_cast<aciML_EventSeq *>(dataset->seq_list->first);
		sequence != nullptr && remaining_sequences > 0;
		sequence = next_item(sequence), --remaining_sequences) {
		if (!first_sequence)
			json << ",";
		first_sequence = false;
		json << "\n"
			 << pad << "    {\"id\":" << sequence->ID << ",\"channel\":" << sequence->ChannelID
			 << ",\"size\":" << sequence->size << ",\"drop_level\":";
		write_json_int_array(json, sequence->dropLevel, AML_MAX_DROP_EVENT);
		const std::vector<int> members = collect_key_codes(sequence->listID);
		json << ",\"members\":";
		write_json_int_array(json, members.data(), static_cast<int>(members.size()));
		json << ",\"ids\":";
		write_json_int_array(json, sequence->SeqIDs, sequence->size);
		json << ",\"modes\":";
		write_json_int_array(json, sequence->SeqModes, sequence->size);
		json << "}";
	}
	if (!first_sequence)
		json << "\n" << pad << "  ";
	json << "]\n" << pad << "}";
}

void write_toml_int_array(std::ostringstream &out, const int *values, int count) {
	out << "[";
	for (int index = 0; index < count; ++index) {
		if (index != 0) {
			out << ", ";
		}
		out << values[index];
	}
	out << "]";
}

void write_ml_toml(std::ostringstream &out, const char *source) {
	out << "# Generated from " << source << " by vangers_ui_content_ir.\n";
	out << "# Do not edit by hand; regenerate after changing the legacy ML sources.\n\n";
	out << "startup_time = " << vangers::legacy::ml_dispatcher()->startup_timer << "\n";
	out << "shutdown_time = " << vangers::legacy::ml_dispatcher()->shutdown_timer << "\n";

	int remaining_sets = vangers::legacy::ml_dispatcher()->ml_data_sets->Size;
	for (auto *dataset = static_cast<aciML_DataSet *>(vangers::legacy::ml_dispatcher()->ml_data_sets->first);
		dataset != nullptr && remaining_sets > 0;
		dataset = next_item(dataset), --remaining_sets) {
		out << "\n[[datasets]]\n";
		out << "id = " << dataset->ID << "\n";
		out << "speech_channel = " << dataset->SpeechChannel << "\n";
		out << "speech_priority = ";
		write_toml_int_array(out, dataset->SpeechPriority, AML_MAX_SPEECH_MODE);
		out << "\n";

		int remaining_data = dataset->ml_data->Size;
		for (auto *data = static_cast<aciML_Data *>(dataset->ml_data->first);
			data != nullptr && remaining_data > 0;
			data = next_item(data), --remaining_data) {
			out << "\n[[datasets.data]]\n";
			out << "id = " << data->ID << "\n";
			out << "channel = " << data->ChannelID << "\n";
			out << "flags = " << data->flags << "\n";
			out << "name = " << json_string(data->name) << "\n";

			int remaining_events = data->event_list->Size;
			for (auto *event = static_cast<aciML_Event *>(data->event_list->first);
				event != nullptr && remaining_events > 0;
				event = next_item(event), --remaining_events) {
				out << "\n[[datasets.data.events]]\n";
				out << "startup = " << event->startupType << "\n";
				out << "data = " << event->data << "\n";
				out << "rnd_value = " << event->rndValue << "\n";
				out << "channel = " << event->ChannelID << "\n";
				out << "priority = " << event->priority << "\n";
				out << "active_time = " << event->active_time << "\n";
				out << "flags = " << event->flags << "\n";
				out << "keys = ";
				std::vector<int> keys;
				int remaining_keys = event->keys->codes->Size;
				for (auto *key = static_cast<iScanCode *>(event->keys->codes->first);
					key != nullptr && remaining_keys > 0;
					key = next_item(key), --remaining_keys) {
					keys.push_back(key->code);
				}
				write_toml_int_array(out, keys.data(), static_cast<int>(keys.size()));
				out << "\n";

				int remaining_commands = event->commands->Size;
				for (auto *command = static_cast<aciML_EventCommand *>(event->commands->first);
					command != nullptr && remaining_commands > 0;
					command = next_item(command), --remaining_commands) {
					out << "\n[[datasets.data.events.commands]]\n";
					out << "code = " << command->code << "\n";
					out << "data0 = " << command->data0 << "\n";
					out << "data1 = " << command->data1 << "\n";
					out << "start_time = " << command->start_timer << "\n";
				}
			}
		}

		int remaining_items = dataset->items->Size;
		for (auto *item = static_cast<aciML_ItemData *>(dataset->items->first);
			item != nullptr && remaining_items > 0;
			item = next_item(item), --remaining_items) {
			out << "\n[[datasets.items]]\n";
			out << "item = " << item->ItemID << "\n";
			out << "null_level = " << item->NullLevel << "\n";
			out << "frame = " << json_string(item->frameName) << "\n";
		}

		int remaining_sequences = dataset->seq_list->Size;
		for (auto *sequence = static_cast<aciML_EventSeq *>(dataset->seq_list->first);
			sequence != nullptr && remaining_sequences > 0;
			sequence = next_item(sequence), --remaining_sequences) {
			out << "\n[[datasets.sequences]]\n";
			out << "id = " << sequence->ID << "\n";
			out << "channel = " << sequence->ChannelID << "\n";
			out << "size = " << sequence->size << "\n";
			out << "drop_level = ";
			write_toml_int_array(out, sequence->dropLevel, AML_MAX_DROP_EVENT);
			const std::vector<int> members = collect_key_codes(sequence->listID);
			out << "\nmembers = ";
			write_toml_int_array(out, members.data(), static_cast<int>(members.size()));
			out << "\nids = ";
			write_toml_int_array(out, sequence->SeqIDs, sequence->size);
			out << "\nmodes = ";
			write_toml_int_array(out, sequence->SeqModes, sequence->size);
			out << "\n";
		}
	}
}

bool emit_ml_toml(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::ml_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_ml_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_ml_lua(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::ml_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_ml_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	file << "-- Generated by vangers_ui_content_ir --emit-lua ml from " << source << ".\n";
	file << "-- Do not edit by hand; regenerate after changing the legacy ML sources.\n";
	file << "return [=[\n";
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file << "]=]\n";
	return file.good();
}

std::string prm_slot_text(const char *data, int index) {
	const char *slot = data + index * ACI_MAX_PRM_LEN;
	int length = 0;
	while (length < ACI_MAX_PRM_LEN && slot[length] != '\0') {
		++length;
	}
	return std::string(slot, static_cast<std::size_t>(length));
}

void write_toml_string(std::ostringstream &out, const std::string &text) {
	out << json_string(text.c_str());
}

void write_prm_toml(std::ostringstream &out, const char *source) {
	out << "# Generated from " << source << " by vangers_ui_content_ir.\n";
	out << "# Do not edit by hand; regenerate after changing item_prm.inc or mech_prm.inc.\n";
	out << "# Item params: weapons [damage, load, shots_per_sec, range]; ammo [damage, in_pack];"
		<< " devices [working_time].\n";
	out << "# Mech params: [energy_shield, restoring_speed, mechanic_armor, velocity,"
		<< " spiral_capacity, air_reserve].\n";

	int remaining_items = vangers::legacy::act_int_dispatcher()->i_itemList->Size;
	for (auto *item = static_cast<invItem *>(vangers::legacy::act_int_dispatcher()->i_itemList->first);
		item != nullptr && remaining_items > 0;
		item = next_item(item), --remaining_items) {
		if (item->pData == nullptr) {
			continue;
		}
		out << "\n[[items]]\n";
		out << "id = " << item->ID << "\n";
		out << "params = [";
		for (int index = 0; index < INV_ITEM_NUM_PARAMS; ++index) {
			if (index != 0) {
				out << ", ";
			}
			write_toml_string(out, prm_slot_text(item->pData, index));
		}
		out << "]\n";
	}

	int remaining_mechs = vangers::legacy::act_int_dispatcher()->i_matrixList->Size;
	for (auto *matrix = static_cast<invMatrix *>(vangers::legacy::act_int_dispatcher()->i_matrixList->first);
		matrix != nullptr && remaining_mechs > 0;
		matrix = next_item(matrix), --remaining_mechs) {
		if (matrix->pData == nullptr) {
			continue;
		}
		out << "\n[[mechs]]\n";
		out << "type = " << matrix->type << "\n";
		out << "params = [";
		for (int index = 0; index < IM_NUM_PARAMS; ++index) {
			if (index != 0) {
				out << ", ";
			}
			write_toml_string(out, prm_slot_text(matrix->pData, index));
		}
		out << "]\n";
	}
}

bool emit_prm_toml(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_prm_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_prm_lua(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_prm_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	file << "-- Generated by vangers_ui_content_ir --emit-lua prm from " << source << ".\n";
	file << "-- Do not edit by hand; regenerate after changing the legacy ActInt sources.\n";
	file << "return [=[\n";
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file << "]=]\n";
	return file.good();
}

void write_menu_keys(std::ostringstream &out, const char *key, const aKeyObj *keys) {
	out << key << " = ";
	const std::vector<int> codes = collect_key_codes(keys);
	write_toml_int_array(out, codes.data(), static_cast<int>(codes.size()));
	out << "\n";
}

void write_menu_item_fields(std::ostringstream &out, const fncMenuItem *item) {
	out << "name = " << json_string(item->name) << "\n";
	out << "function = " << item->fnc_code << "\n";
	out << "font = " << item->font << "\n";
	out << "space = " << item->space << "\n";
	out << "flags = " << item->flags << "\n";
	out << "submenu_id = " << item->submenuID << "\n";
	write_menu_keys(out, "keys", item->scankey);
	if (item->eventPtr != nullptr) {
		const char *action = ActIntActionName(item->eventPtr->action);
		out << "event_action = " << json_string(action != nullptr ? action : "") << "\n";
		out << "event_data = " << item->eventPtr->data << "\n";
	}
}

void write_menu_body(
	std::ostringstream &out,
	const char *list,
	int index,
	const fncMenu *menu,
	const char *owner_key,
	int owner_id
) {
	out << "\n[[" << list << "]]\n";
	out << "index = " << index << "\n";
	if (owner_key != nullptr) {
		out << owner_key << " = " << owner_id << "\n";
	}
	out << "type = " << menu->type << "\n";
	out << "x = " << menu->PosX << "\n";
	out << "y = " << menu->PosY << "\n";
	out << "size_x = " << menu->SizeX << "\n";
	out << "size_y = " << menu->SizeY << "\n";
	out << "visible_items = " << menu->VItems << "\n";
	out << "item_y = " << menu->itemY << "\n";
	out << "active_time = " << menu->activeCount << "\n";
	out << "cur_function = " << menu->curFunction << "\n";
	out << "flags = " << menu->flags << "\n";
	out << "vspace = " << menu->vSpace << "\n";
	out << "bcol = " << menu->bCol << "\n";
	out << "anchor = " << menu->anchor << "\n";
	out << "trigger_code = " << menu->trigger_code << "\n";
	if (menu->bml_name != nullptr) {
		out << "bml = " << json_string(menu->bml_name) << "\n";
	}
	if (menu->ibs_name != nullptr) {
		out << "ibs = " << json_string(menu->ibs_name) << "\n";
	}
	write_menu_keys(out, "keys", menu->scankey);
	write_menu_keys(out, "up_keys", menu->up_key);
	write_menu_keys(out, "down_keys", menu->down_key);

	if (menu->upMenuItem != nullptr) {
		out << "\n[[" << list << ".up_menu_item]]\n";
		write_menu_item_fields(out, menu->upMenuItem);
	}

	int remaining_items = menu->items->Size;
	for (auto *item = static_cast<fncMenuItem *>(menu->items->first);
		item != nullptr && remaining_items > 0;
		item = next_item(item), --remaining_items) {
		out << "\n[[" << list << ".items]]\n";
		write_menu_item_fields(out, item);
	}
}

int find_menu_owner_item(const fncMenu *menu) {
	int remaining = vangers::legacy::act_int_dispatcher()->itemList->Size;
	for (auto *item = static_cast<invItem *>(vangers::legacy::act_int_dispatcher()->itemList->first);
		item != nullptr && remaining > 0;
		item = next_item(item), --remaining) {
		if (item->menu == static_cast<const iListElement *>(menu)) {
			return item->ID;
		}
	}
	return -1;
}

void write_menus_toml(std::ostringstream &out, const char *source) {
	out << "# Generated from " << source << " by vangers_ui_content_ir.\n";
	out << "# Do not edit by hand; regenerate after changing the legacy ActInt menu sources.\n";
	out << "# Game menuList menus, iScreen i_menuList menus and the menus attached to\n";
	out << "# iScreen item prototypes are emitted with their final pre-init fields.\n";

	int remaining_menus = vangers::legacy::act_int_dispatcher()->menuList->Size;
	int index = 0;
	for (auto *menu = static_cast<fncMenu *>(vangers::legacy::act_int_dispatcher()->menuList->first);
		menu != nullptr && remaining_menus > 0;
		menu = next_item(menu), --remaining_menus) {
		const bool item_menu = (menu->flags & FM_ITEM_MENU) != 0;
		const int owner = item_menu ? find_menu_owner_item(menu) : -1;
		write_menu_body(out, "game_menus", index, menu, item_menu ? "owner_item" : nullptr, owner);
		++index;
	}

	int remaining_iscreen_menus = vangers::legacy::act_int_dispatcher()->i_menuList->Size;
	index = 0;
	for (auto *menu = static_cast<fncMenu *>(vangers::legacy::act_int_dispatcher()->i_menuList->first);
		menu != nullptr && remaining_iscreen_menus > 0;
		menu = next_item(menu), --remaining_iscreen_menus) {
		write_menu_body(out, "iscreen_menus", index, menu, nullptr, -1);
		++index;
	}

	int remaining_items = vangers::legacy::act_int_dispatcher()->i_itemList->Size;
	index = 0;
	for (auto *item = static_cast<invItem *>(vangers::legacy::act_int_dispatcher()->i_itemList->first);
		item != nullptr && remaining_items > 0;
		item = next_item(item), --remaining_items) {
		if (item->menu == nullptr) {
			continue;
		}
		auto *menu = static_cast<fncMenu *>(item->menu);
		write_menu_body(out, "iscreen_item_menus", index, menu, "item_id", item->ID);
		++index;
	}
}

bool emit_menus_toml(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_menus_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_menus_lua(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_menus_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	file << "-- Generated by vangers_ui_content_ir --emit-lua menus from " << source << ".\n";
	file << "-- Do not edit by hand; regenerate after changing the legacy ActInt menu sources.\n";
	file << "return [=[\n";
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file << "]=]\n";
	return file.good();
}

void write_bitmap_menus_toml(std::ostringstream &out, const char *source) {
	out << "# Generated from " << source << " by vangers_ui_content_ir.\n";
	out << "# Do not edit by hand; regenerate after changing the legacy ActInt bitmap menu "
		   "sources.\n";
	out << "# Only the static aciBitmapMenu/aciBitmapMenuItem fields are emitted; BML\n";
	out << "# size/state data and the camera option states stay runtime state.\n";

	int remaining_menus = vangers::legacy::act_int_dispatcher()->b_menuList->Size;
	for (auto *menu = static_cast<aciBitmapMenu *>(vangers::legacy::act_int_dispatcher()->b_menuList->first);
		menu != nullptr && remaining_menus > 0;
		menu = next_item(menu), --remaining_menus) {
		out << "\n[[bitmap_menus]]\n";
		out << "id = " << menu->ID << "\n";
		out << "size_x = " << menu->SizeX << "\n";
		out << "size_y = " << menu->SizeY << "\n";
		out << "active_time = " << menu->activeCount << "\n";
		out << "flags = " << menu->flags << "\n";

		int remaining_items = menu->items->Size;
		for (auto *item = static_cast<aciBitmapMenuItem *>(menu->items->first);
			item != nullptr && remaining_items > 0;
			item = next_item(item), --remaining_items) {
			out << "\n[[bitmap_menus.items]]\n";
			out << "id = " << item->ID << "\n";
			out << "x = " << item->PosX << "\n";
			out << "y = " << item->PosY << "\n";
			if (item->fname != nullptr) {
				out << "bml = " << json_string(item->fname) << "\n";
			}
		}
	}
}

bool emit_bitmap_menus_toml(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_bitmap_menus_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_bitmap_menus_lua(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_bitmap_menus_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	file << "-- Generated by vangers_ui_content_ir --emit-lua bitmaps from " << source << ".\n";
	file << "-- Do not edit by hand; regenerate after changing the legacy bitmap menu sources.\n";
	file << "return [=[\n";
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file << "]=]\n";
	return file.good();
}

void write_shutter_toml(
	std::ostringstream &out,
	const char *list,
	int index,
	const aciLocationShutterInfo *shutter
) {
	out << "\n[[" << list << "]]\n";
	out << "index = " << index << "\n";
	out << "positions = [";
	for (int pos = 0; pos < 4; ++pos) {
		if (pos != 0) {
			out << ", ";
		}
		out << shutter->Pos[pos].X << ", " << shutter->Pos[pos].Y;
	}
	out << "]\n";
	out << "delta = [" << shutter->Delta.X << ", " << shutter->Delta.Y << "]\n";
	if (shutter->name != nullptr) {
		out << "name = " << json_string(shutter->name) << "\n";
	}
}

void write_shutter_array_toml(
	std::ostringstream &out,
	const char *list,
	aciLocationShutterInfo **shutters,
	int count
) {
	for (int index = 0; index < count; ++index) {
		if (shutters[index] != nullptr) {
			write_shutter_toml(out, list, index, shutters[index]);
		}
	}
}

void write_locations_toml(std::ostringstream &out, const char *source) {
	out << "# Generated from " << source << " by vangers_ui_content_ir.\n";
	out << "# Do not edit by hand; regenerate after changing the legacy iScreen location "
		   "sources.\n";
	out << "# Only the static aciLocationInfo fields, shutters and object id maps are\n";
	out << "# emitted; resolved object pointers, loaded shutter pixels and map data stay\n";
	out << "# runtime state.\n";

	int remaining_locations = vangers::legacy::act_int_dispatcher()->locationList->Size;
	for (auto *location = static_cast<aciLocationInfo *>(vangers::legacy::act_int_dispatcher()->locationList->first);
		location != nullptr && remaining_locations > 0;
		location = next_item(location), --remaining_locations) {
		out << "\n[[locations]]\n";
		out << "id = " << location->ID << "\n";
		if (location->nameID != nullptr) {
			out << "name = " << json_string(location->nameID) << "\n";
		}
		if (location->nameID2 != nullptr) {
			out << "name2 = " << json_string(location->nameID2) << "\n";
		}
		out << "color_scheme = " << location->numColorScheme << "\n";
		if (location->mapName != nullptr) {
			out << "map_name = " << json_string(location->mapName) << "\n";
		}
		if (location->palName != nullptr) {
			out << "palette = " << json_string(location->palName) << "\n";
		}
		if (location->screenID != nullptr) {
			out << "screen_id = " << json_string(location->screenID) << "\n";
		}
		if (location->soundResPath != nullptr) {
			out << "sound = " << json_string(location->soundResPath) << "\n";
		}
		out << "save_screen = " << location->SaveScreenID << "\n";
		out << "world = " << location->WorldID << "\n";
		out << "gate_shutters_count = " << location->numGateShutters << "\n";
		out << "matrix_shutters1_count = " << location->numMatrixShutters1 << "\n";
		out << "matrix_shutters2_count = " << location->numMatrixShutters2 << "\n";
		out << "num_index = [";
		for (int index = 0; index < ACI_LOCATION_INDEX_SIZE; ++index) {
			if (index != 0) {
				out << ", ";
			}
			out << static_cast<int>(location->numIndex[index]);
		}
		out << "]\n";
		out << "exclude_items = [";
		bool first_exclude = true;
		for (int index = 0; index < ACI_MAX_TYPE; ++index) {
			if (!location->ExcludeItems[index]) {
				continue;
			}
			if (!first_exclude) {
				out << ", ";
			}
			first_exclude = false;
			out << index;
		}
		out << "]\n";
		out << "object_ids = [";
		for (int index = 0; index < ACI_NUM_OBJECTS; ++index) {
			if (index != 0) {
				out << ", ";
			}
			const char *id = location->objIDs[index];
			out << json_string(id);
		}
		out << "]\n";
		out << "s_object_ids = [";
		for (int index = 0; index < ACI_NUM_S_OBJECTS; ++index) {
			if (index != 0) {
				out << ", ";
			}
			const char *id = location->s_objIDs[index];
			out << json_string(id);
		}
		out << "]\n";

		if (location->mapData->Size > 0) {
			out << "map_data = [";
			bool first_map = true;
			int remaining_maps = location->mapData->Size;
			for (auto *entry = static_cast<iListElement *>(location->mapData->first);
				entry != nullptr && remaining_maps > 0;
				entry = next_item(entry), --remaining_maps) {
				if (!first_map) {
					out << ", ";
				}
				first_map = false;
				out << json_string(entry->ID_ptr.c_str());
			}
			out << "]\n";
		}

		write_shutter_array_toml(
			out, "locations.gate_shutters", location->GateShutters, location->numGateShutters
		);
		write_shutter_array_toml(
			out,
			"locations.matrix_shutters1",
			location->MatrixShutters1,
			location->numMatrixShutters1
		);
		write_shutter_array_toml(
			out,
			"locations.matrix_shutters2",
			location->MatrixShutters2,
			location->numMatrixShutters2
		);
	}
}

bool emit_locations_toml(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_locations_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_locations_lua(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_locations_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	file << "-- Generated by vangers_ui_content_ir --emit-lua locations from " << source << ".\n";
	file << "-- Do not edit by hand; regenerate after changing the legacy location sources.\n";
	file << "return [=[\n";
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file << "]=]\n";
	return file.good();
}

void write_indicators_toml(std::ostringstream &out, const char *source) {
	out << "# Generated from " << source << " by vangers_ui_content_ir.\n";
	out << "# Do not edit by hand; regenerate after changing the legacy indicator sources.\n";
	out << "# Only the static aIndData fields are emitted; values stay runtime state.\n";

	int remaining = vangers::legacy::act_int_dispatcher()->indList->Size;
	for (auto *indicator = static_cast<aIndData *>(vangers::legacy::act_int_dispatcher()->indList->first);
		indicator != nullptr && remaining > 0;
		indicator = next_item(indicator), --remaining) {
		out << "\n[[indicators]]\n";
		out << "id = " << indicator->ID << "\n";
		out << "type = " << indicator->type << "\n";
		out << "num_values = " << indicator->NumVals << "\n";
		out << "x = " << indicator->PosX << "\n";
		out << "y = " << indicator->PosY << "\n";
		out << "flags = " << indicator->flags << "\n";
		out << "corner = " << indicator->CornerNum << "\n";
		if (indicator->promptData != nullptr) {
			out << "prompt = " << json_string(indicator->promptData) << "\n";
		}
		if (indicator->bml != nullptr && indicator->bml->name != nullptr) {
			out << "bml = " << json_string(indicator->bml->name) << "\n";
		}
	}
}

bool emit_indicators_toml(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_indicators_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_indicators_lua(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_indicators_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	file << "-- Generated by vangers_ui_content_ir --emit-lua indicators from " << source << ".\n";
	file << "-- Do not edit by hand; regenerate after changing the legacy indicator sources.\n";
	file << "return [=[\n";
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file << "]=]\n";
	return file.good();
}

void write_counter_list(std::ostringstream &out, const char *list_name, iList *counters) {
	int remaining = counters->Size;
	for (auto *counter = static_cast<CounterPanel *>(counters->first);
		counter != nullptr && remaining > 0;
		counter = next_item(counter), --remaining) {
		out << "\n[[counters]]\n";
		out << "list = " << json_string(list_name) << "\n";
		out << "id = " << counter->ID << "\n";
		out << "type = " << counter->type << "\n";
		out << "x = " << counter->PosX << "\n";
		out << "y = " << counter->PosY << "\n";
		out << "size_x = " << counter->SizeX << "\n";
		out << "size_y = " << counter->SizeY << "\n";
		out << "anchor = " << counter->anchor << "\n";
		out << "max_len = " << counter->MaxLen << "\n";
		out << "flags = " << counter->flags << "\n";
		out << "font = " << counter->font << "\n";
		out << "color = " << counter->color << "\n";
		out << "hspace = " << counter->hSpace << "\n";
		if (counter->ibs_name != nullptr) {
			out << "ibs = " << json_string(counter->ibs_name) << "\n";
		}
	}
}

void write_counters_toml(std::ostringstream &out, const char *source) {
	out << "# Generated from " << source << " by vangers_ui_content_ir.\n";
	out << "# Do not edit by hand; regenerate after changing the legacy counter sources.\n";
	out << "# Only the static CounterPanel fields are emitted; values stay runtime state.\n";
	write_counter_list(out, "int", vangers::legacy::act_int_dispatcher()->intCounters);
	write_counter_list(out, "inf", vangers::legacy::act_int_dispatcher()->infCounters);
	write_counter_list(out, "inv", vangers::legacy::act_int_dispatcher()->invCounters);
	write_counter_list(out, "i", vangers::legacy::act_int_dispatcher()->i_Counters);
}

bool emit_counters_toml(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_counters_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_counters_lua(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_counters_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	file << "-- Generated by vangers_ui_content_ir --emit-lua counters from " << source << ".\n";
	file << "-- Do not edit by hand; regenerate after changing the legacy counter sources.\n";
	file << "return [=[\n";
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file << "]=]\n";
	return file.good();
}

struct BmlHeader {
	int sx = 0;
	int sy = 0;
	int frames = 0;
};

bool ReadBmlHeader(const char *name, BmlHeader *header) {
	if (name == nullptr) {
		return false;
	}
	XStream stream(0);
	if (!stream.open(name, XS_IN)) {
		return false;
	}
	short sx = 0;
	short sy = 0;
	short frames = 0;
	stream > sx > sy > frames;
	stream.close();
	if (sx <= 0 || sy <= 0 || frames <= 0) {
		return false;
	}
	header->sx = sx;
	header->sy = sy;
	header->frames = frames;
	return true;
}

bool write_button_list(std::ostringstream &out, const char *list_name, iList *buttons) {
	int remaining = buttons->Size;
	for (auto *button = static_cast<aButton *>(buttons->first); button != nullptr && remaining > 0;
		button = next_item(button), --remaining) {
		BmlHeader header;
		if (!ReadBmlHeader(button->fname, &header)) {
			std::cerr << "cannot read BML header: " << (button->fname ? button->fname : "(null)")
					  << std::endl;
			return false;
		}
		out << "\n[[buttons]]\n";
		out << "list = " << json_string(list_name) << "\n";
		out << "id = " << button->ID << "\n";
		out << "type = " << button->type << "\n";
		out << "x = " << button->PosX << "\n";
		out << "y = " << button->PosY << "\n";
		out << "anchor = " << button->anchor << "\n";
		out << "control = " << button->ControlID << "\n";
		out << "flags = " << button->flags << "\n";
		out << "action = " << json_string(ActIntActionName(button->action)) << "\n";
		out << "event = " << button->eventData << "\n";
		out << "active = " << button->activeCount << "\n";
		if (button->promptData != nullptr) {
			out << "prompt = " << json_string(button->promptData) << "\n";
		}
		out << "fname = " << json_string(button->fname) << "\n";
		out << "frame_w = " << header.sx << "\n";
		out << "frame_h = " << header.sy << "\n";
		out << "frames = " << header.frames << "\n";
	}
	return true;
}

bool write_buttons_toml(std::ostringstream &out, const char *source) {
	out << "# Generated from " << source << " by vangers_ui_content_ir.\n";
	out << "# Do not edit by hand; regenerate after changing the legacy HUD button sources.\n";
	out << "# Only the static aButton fields and the BML frame header are emitted.\n";
	return write_button_list(out, "int", vangers::legacy::act_int_dispatcher()->intButtons) &&
		   write_button_list(out, "inv", vangers::legacy::act_int_dispatcher()->invButtons) &&
		   write_button_list(out, "inf", vangers::legacy::act_int_dispatcher()->infButtons);
}

bool emit_buttons_toml(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	if (!write_buttons_toml(toml, source)) {
		return false;
	}

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_buttons_lua(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	if (!write_buttons_toml(toml, source)) {
		return false;
	}

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	file << "-- Generated by vangers_ui_content_ir --emit-lua buttons from " << source << ".\n";
	file << "-- Do not edit by hand; regenerate after changing the legacy HUD button sources.\n";
	file << "return [=[\n";
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file << "]=]\n";
	return file.good();
}

void write_panel(std::ostringstream &out, const char *list_name, InfoPanel *panel) {
	out << "\n[[panels]]\n";
	out << "list = " << json_string(list_name) << "\n";
	out << "type = " << panel->type << "\n";
	out << "interf = " << panel->interf_type << "\n";
	if (panel->SizeX > 0 && panel->SizeY > 0) {
		// Hidden panels keep uninitialized positions until their mode opens.
		out << "x = " << panel->PosX << "\n";
		out << "y = " << panel->PosY << "\n";
	}
	out << "anchor = " << panel->anchor << "\n";
	out << "offs_x = " << panel->OffsX << "\n";
	out << "offs_y = " << panel->OffsY << "\n";
	out << "size_x = " << panel->SizeX << "\n";
	out << "size_y = " << panel->SizeY << "\n";
	out << "max_str = " << panel->MaxStr << "\n";
	out << "bcol = " << panel->bCol << "\n";
	out << "flags = " << panel->flags << "\n";
	out << "font = " << panel->font << "\n";
	out << "vspace = " << panel->vSpace << "\n";
	out << "hspace = " << panel->hSpace << "\n";
	if (panel->bml_name != nullptr) {
		out << "bml = " << json_string(panel->bml_name) << "\n";
	}
	if (panel->ibs_name != nullptr) {
		out << "ibs = " << json_string(panel->ibs_name) << "\n";
	}
}

void write_panels_toml(std::ostringstream &out, const char *source) {
	out << "# Generated from " << source << " by vangers_ui_content_ir.\n";
	out << "# Do not edit by hand; regenerate after changing the legacy InfoPanel sources.\n";
	out << "# Only the static InfoPanel fields are emitted; rows stay runtime state.\n";
	if (vangers::legacy::act_int_dispatcher()->iP != nullptr) {
		write_panel(out, "main", vangers::legacy::act_int_dispatcher()->iP);
	}
	int remaining = vangers::legacy::act_int_dispatcher()->infoPanels->Size;
	for (auto *panel = static_cast<InfoPanel *>(vangers::legacy::act_int_dispatcher()->infoPanels->first);
		panel != nullptr && remaining > 0;
		panel = next_item(panel), --remaining) {
		write_panel(out, "info", panel);
	}
	if (vangers::legacy::act_int_dispatcher()->iscr_iP != nullptr) {
		write_panel(out, "iscr_main", vangers::legacy::act_int_dispatcher()->iscr_iP);
	}
	int remaining_iscreen = vangers::legacy::act_int_dispatcher()->i_infoPanels->Size;
	for (auto *panel = static_cast<InfoPanel *>(vangers::legacy::act_int_dispatcher()->i_infoPanels->first);
		panel != nullptr && remaining_iscreen > 0;
		panel = next_item(panel), --remaining_iscreen) {
		write_panel(out, "iscreen", panel);
	}
}

bool emit_panels_toml(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_panels_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_panels_lua(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_panels_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	file << "-- Generated by vangers_ui_content_ir --emit-lua panels from " << source << ".\n";
	file << "-- Do not edit by hand; regenerate after changing the legacy InfoPanel sources.\n";
	file << "return [=[\n";
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file << "]=]\n";
	return file.good();
}

void write_int_array(std::ostringstream &out, const char *key, const int *values, int count) {
	out << key << " = [";
	for (int index = 0; index < count; ++index) {
		if (index != 0) {
			out << ", ";
		}
		out << values[index];
	}
	out << "]\n";
}

void write_matrix(std::ostringstream &out, const char *list_name, int index, invMatrix *matrix) {
	out << "\n[[matrices]]\n";
	out << "list = " << json_string(list_name) << "\n";
	out << "index = " << index << "\n";
	out << "internal_id = " << matrix->internalID << "\n";
	out << "type = " << matrix->type << "\n";
	out << "flags = " << matrix->flags << "\n";
	out << "size_x = " << matrix->SizeX << "\n";
	out << "size_y = " << matrix->SizeY << "\n";
	out << "screen_x = " << matrix->ScreenX << "\n";
	out << "screen_y = " << matrix->ScreenY << "\n";
	out << "anchor = " << matrix->anchor << "\n";
	out << "screen_size_x = " << matrix->ScreenSizeX << "\n";
	out << "screen_size_y = " << matrix->ScreenSizeY << "\n";
	out << "max_load = " << matrix->maxLoad << "\n";
	if (matrix->mech_name != nullptr) {
		out << "mech_name = " << json_string(matrix->mech_name) << "\n";
	}
	if (matrix->back != nullptr && matrix->back->name != nullptr) {
		out << "back_bml = " << json_string(matrix->back->name) << "\n";
	}
	if (matrix->numAviIDs > 0 && matrix->avi_ids != nullptr) {
		out << "avi_ids = [";
		for (int index = 0; index < matrix->numAviIDs; ++index) {
			if (index != 0) {
				out << ", ";
			}
			out << json_string(matrix->avi_ids[index]);
		}
		out << "]\n";
	}
	const int cell_count = matrix->SizeX * matrix->SizeY;
	std::vector<int> types;
	std::vector<int> slot_types;
	std::vector<int> slot_numbers;
	types.reserve(cell_count);
	slot_types.reserve(cell_count);
	slot_numbers.reserve(cell_count);
	for (int index = 0; index < cell_count; ++index) {
		const invMatrixCell *cell = matrix->matrix[index];
		types.push_back(cell->type);
		slot_types.push_back(cell->slotType);
		slot_numbers.push_back(cell->slotNumber);
	}
	write_int_array(out, "cell_types", types.data(), cell_count);
	write_int_array(out, "slot_types", slot_types.data(), cell_count);
	write_int_array(out, "slot_numbers", slot_numbers.data(), cell_count);
}

void write_matrices_toml(std::ostringstream &out, const char *source) {
	out << "# Generated from " << source << " by vangers_ui_content_ir.\n";
	out << "# Do not edit by hand; regenerate after changing the legacy matrix sources.\n";
	out << "# Only the static invMatrix fields and cell data are emitted; items stay runtime "
		   "state.\n";
	int remaining = vangers::legacy::act_int_dispatcher()->matrixList->Size;
	int index = 0;
	for (auto *matrix = static_cast<invMatrix *>(vangers::legacy::act_int_dispatcher()->matrixList->first);
		matrix != nullptr && remaining > 0;
		matrix = next_item(matrix), --remaining) {
		write_matrix(out, "matrix", index, matrix);
		++index;
	}
	remaining = vangers::legacy::act_int_dispatcher()->i_matrixList->Size;
	index = 0;
	for (auto *matrix = static_cast<invMatrix *>(vangers::legacy::act_int_dispatcher()->i_matrixList->first);
		matrix != nullptr && remaining > 0;
		matrix = next_item(matrix), --remaining) {
		write_matrix(out, "imatrix", index, matrix);
		++index;
	}
}

bool emit_matrices_toml(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_matrices_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_matrices_lua(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_matrices_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	file << "-- Generated by vangers_ui_content_ir --emit-lua matrices from " << source << ".\n";
	file << "-- Do not edit by hand; regenerate after changing the legacy matrix sources.\n";
	file << "return [=[\n";
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file << "]=]\n";
	return file.good();
}

void write_string_array(
	std::ostringstream &out,
	const char *key,
	char **values,
	int count,
	bool allow_null
) {
	out << key << " = [";
	for (int index = 0; index < count; ++index) {
		if (index != 0) {
			out << ", ";
		}
		if (values[index] != nullptr) {
			out << json_string(values[index]);
		} else if (allow_null) {
			out << "\"\"";
		} else {
			out << "\"\"";
		}
	}
	out << "]\n";
}

void write_item(std::ostringstream &out, const char *list_name, int index, invItem *item) {
	out << "\n[[items]]\n";
	out << "list = " << json_string(list_name) << "\n";
	out << "index = " << index << "\n";
	out << "id = " << item->ID << "\n";
	out << "name = " << json_string(item->ID_ptr.c_str()) << "\n";
	out << "class_id = " << item->classID << "\n";
	out << "flags = " << item->flags << "\n";
	out << "slot_type = " << item->slotType << "\n";
	out << "shape_len = " << item->ShapeLen << "\n";
	if (item->ShapeLen > 0 && item->ShapeX != nullptr && item->ShapeY != nullptr) {
		write_int_array(out, "shape_x", item->ShapeX, item->ShapeLen);
		write_int_array(out, "shape_y", item->ShapeY, item->ShapeLen);
	}
	const char *action = ActIntActionName(item->evAction);
	out << "action = " << json_string(action != nullptr ? action : "none") << "\n";
	out << "num_index = " << item->NumIndex << "\n";
	if (item->numComments > 0 && item->comments != nullptr) {
		write_string_array(out, "comments", item->comments, item->numComments, false);
	}
	if (item->promptData != nullptr) {
		out << "prompt = " << json_string(item->promptData) << "\n";
	}
	if (item->pTemplate != nullptr) {
		out << "template = " << json_string(item->pTemplate) << "\n";
	}
	if (item->fname != nullptr) {
		out << "fname = " << json_string(item->fname) << "\n";
	}
	if (item->numAviIDs > 0 && item->avi_ids != nullptr) {
		write_string_array(out, "avi_ids", item->avi_ids, item->numAviIDs, true);
	}
	if (item->partData != nullptr) {
		out << "part_data = [" << item->partData->baseID[0] << ", " << item->partData->targetID[0]
			<< ", " << item->partData->baseID[1] << ", " << item->partData->targetID[1] << "]\n";
	}
}

void write_items_toml(std::ostringstream &out, const char *source) {
	out << "# Generated from " << source << " by vangers_ui_content_ir.\n";
	out << "# Do not edit by hand; regenerate after changing the legacy item sources.\n";
	out << "# Only the static invItem prototype fields are emitted; runtime item state is not.\n";
	int remaining = vangers::legacy::act_int_dispatcher()->itemList->Size;
	int index = 0;
	for (auto *item = static_cast<invItem *>(vangers::legacy::act_int_dispatcher()->itemList->first);
		item != nullptr && remaining > 0;
		item = next_item(item), --remaining) {
		write_item(out, "item", index, item);
		++index;
	}
	remaining = vangers::legacy::act_int_dispatcher()->i_itemList->Size;
	index = 0;
	for (auto *item = static_cast<invItem *>(vangers::legacy::act_int_dispatcher()->i_itemList->first);
		item != nullptr && remaining > 0;
		item = next_item(item), --remaining) {
		write_item(out, "iitem", index, item);
		++index;
	}
}

bool emit_items_toml(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_items_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_items_lua(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_items_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	file << "-- Generated by vangers_ui_content_ir --emit-lua items from " << source << ".\n";
	file << "-- Do not edit by hand; regenerate after changing the legacy item sources.\n";
	file << "return [=[\n";
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file << "]=]\n";
	return file.good();
}

void write_world_data(std::ostringstream &out, int index, aciWorldInfo *world) {
	out << "\n[[world_data]]\n";
	out << "index = " << index << "\n";
	out << "id = " << world->ID << "\n";
	out << "flags = " << world->flags << "\n";
	out << "x = " << world->PosX << "\n";
	out << "y = " << world->PosY << "\n";
	out << "letter = " << world->letter << "\n";
	out << "shape_id = " << world->shape_id << "\n";
	out << "font = " << world->font << "\n";
	if (world->name != nullptr) {
		out << "name = " << json_string(world->name) << "\n";
	}
	std::vector<int> links;
	links.reserve(AS_MAX_WORLD);
	for (int link = 0; link < AS_MAX_WORLD; ++link) {
		links.push_back(world->links[link] != 0 ? 1 : 0);
	}
	write_int_array(out, "links", links.data(), AS_MAX_WORLD);
}

void write_world_toml(std::ostringstream &out, const char *source) {
	out << "# Generated from " << source << " by vangers_ui_content_ir.\n";
	out << "# Do not edit by hand; regenerate after changing the legacy world sources.\n";
	out << "# Only the static world map, map names and world node fields are emitted.\n";
	out << "\n[[world_maps]]\n";
	out << "cell_size = " << vangers::legacy::cell_size() << "\n";
	out << "i_cell_size = " << vangers::legacy::iscreen_cell_size() << "\n";
	out << "cur_ibs = " << vangers::legacy::act_int_dispatcher()->curIbsID << "\n";
	out << "map_names = [";
	for (int index = 0; index < MAX_NUM_MAP; ++index) {
		if (index != 0) {
			out << ", ";
		}
		out << json_string(vangers::legacy::act_int_dispatcher()->map_names[index] != nullptr ? vangers::legacy::act_int_dispatcher()->map_names[index] : "");
	}
	out << "]\n";
	out << "size_x = " << vangers::legacy::act_int_dispatcher()->wMap->SizeX << "\n";
	out << "size_y = " << vangers::legacy::act_int_dispatcher()->wMap->SizeY << "\n";
	out << "flags = " << vangers::legacy::act_int_dispatcher()->wMap->flags << "\n";
	out << "shape_files = [";
	for (int index = 0; index < AS_NUM_WORLD_SHAPES; ++index) {
		if (index != 0) {
			out << ", ";
		}
		out << json_string(
			vangers::legacy::act_int_dispatcher()->wMap->shape_files[index] != nullptr ? vangers::legacy::act_int_dispatcher()->wMap->shape_files[index] : ""
		);
	}
	out << "]\n";
	out << "shape_offs_x = [";
	for (int index = 0; index < AS_NUM_WORLD_SHAPES; ++index) {
		if (index != 0) {
			out << ", ";
		}
		out << vangers::legacy::act_int_dispatcher()->wMap->ShapeOffsX[index];
	}
	out << "]\n";
	out << "shape_offs_y = [";
	for (int index = 0; index < AS_NUM_WORLD_SHAPES; ++index) {
		if (index != 0) {
			out << ", ";
		}
		out << vangers::legacy::act_int_dispatcher()->wMap->ShapeOffsY[index];
	}
	out << "]\n";
	int remaining = vangers::legacy::act_int_dispatcher()->wMap->world_list->Size;
	int index = 0;
	for (auto *world = static_cast<aciWorldInfo *>(vangers::legacy::act_int_dispatcher()->wMap->world_list->first);
		world != nullptr && remaining > 0;
		world = next_item(world), --remaining) {
		write_world_data(out, index, world);
		++index;
	}
}

bool emit_world_toml(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr || vangers::legacy::act_int_dispatcher()->wMap == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_world_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_world_lua(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr || vangers::legacy::act_int_dispatcher()->wMap == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_world_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	file << "-- Generated by vangers_ui_content_ir --emit-lua world from " << source << ".\n";
	file << "-- Do not edit by hand; regenerate after changing the legacy world sources.\n";
	file << "return [=[\n";
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file << "]=]\n";
	return file.good();
}

void write_surfaces_toml(std::ostringstream &out, const char *source) {
	out << "# Generated from " << source << " by vangers_ui_content_ir.\n";
	out << "# Do not edit by hand; regenerate after changing the legacy surface sources.\n";
	out << "# Only the static BML/IBS objects and color-scheme bytes are emitted.\n";

	int remaining = vangers::legacy::act_int_dispatcher()->backList->Size;
	for (auto *back = static_cast<bmlObject *>(vangers::legacy::act_int_dispatcher()->backList->first);
		back != nullptr && remaining > 0;
		back = next_item(back), --remaining) {
		out << "\n[[bml_objects]]\n";
		out << "id = " << back->ID << "\n";
		out << "flags = " << back->flags << "\n";
		out << "anchor = " << back->anchor << "\n";
		if (back->name != nullptr) {
			out << "name = " << json_string(back->name) << "\n";
		}
	}

	remaining = vangers::legacy::act_int_dispatcher()->ibsList->Size;
	for (auto *ibs = static_cast<ibsObject *>(vangers::legacy::act_int_dispatcher()->ibsList->first);
		ibs != nullptr && remaining > 0;
		ibs = next_item(ibs), --remaining) {
		out << "\n[[ibs_objects]]\n";
		out << "id = " << ibs->ID << "\n";
		out << "font = " << ibs->fontID << "\n";
		if (ibs->name != nullptr) {
			out << "name = " << json_string(ibs->name) << "\n";
		}
		out << "ind_pos_x = [" << ibs->indPosX[0] << ", " << ibs->indPosX[1] << ", "
			<< ibs->indPosX[2] << ", " << ibs->indPosX[3] << "]\n";
		out << "ind_pos_y = [" << ibs->indPosY[0] << ", " << ibs->indPosY[1] << ", "
			<< ibs->indPosY[2] << ", " << ibs->indPosY[3] << "]\n";
		out << "back_ids = [";
		for (std::size_t index = 0; index < ibs->backObjIDs.size(); ++index) {
			if (index != 0) {
				out << ", ";
			}
			out << ibs->backObjIDs[index];
		}
		out << "]\n";
	}

	out << "\n[[color_scheme_meta]]\n";
	out << "count = " << vangers::legacy::num_color_schemes() << "\n";
	out << "length = " << vangers::legacy::color_scheme_len() << "\n";
	for (int scheme = 0; scheme < vangers::legacy::num_color_schemes(); ++scheme) {
		out << "\n[[color_schemes]]\n";
		out << "index = " << scheme << "\n";
		std::vector<int> colors;
		colors.reserve(vangers::legacy::color_scheme_len());
		for (int color = 0; color < vangers::legacy::color_scheme_len(); ++color) {
			colors.push_back(vangers::legacy::color_schemes()[scheme][color]);
		}
		write_int_array(out, "colors", colors.data(), vangers::legacy::color_scheme_len());
	}
}

bool emit_surfaces_toml(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_surfaces_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

bool emit_surfaces_lua(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream toml;
	write_surfaces_toml(toml, source);

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	file << "-- Generated by vangers_ui_content_ir --emit-lua surfaces from " << source << ".\n";
	file << "-- Do not edit by hand; regenerate after changing the legacy surface sources.\n";
	file << "return [=[\n";
	const std::string text = toml.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	file << "]=]\n";
	return file.good();
}

bool emit_ml_ir(const char *source, const char *output) {
	LoadNativeActInt(source, nullptr);
	if (vangers::legacy::ml_dispatcher() == nullptr) {
		std::cerr << "failed to parse ActInt source: " << source << std::endl;
		return false;
	}

	std::ostringstream json;
	json << "{\n";
	json << "  \"dialect\": \"ml\",\n";
	json << "  \"source\": " << json_string(source) << ",\n";
	json << "  \"startup_time\": " << vangers::legacy::ml_dispatcher()->startup_timer << ",\n";
	json << "  \"shutdown_time\": " << vangers::legacy::ml_dispatcher()->shutdown_timer << ",\n";
	json << "  \"datasets\": [";
	bool first = true;
	int remaining_sets = vangers::legacy::ml_dispatcher()->ml_data_sets->Size;
	for (auto *dataset = static_cast<aciML_DataSet *>(vangers::legacy::ml_dispatcher()->ml_data_sets->first);
		dataset != nullptr && remaining_sets > 0;
		dataset = next_item(dataset), --remaining_sets) {
		if (!first)
			json << ",";
		first = false;
		json << "\n    ";
		write_ml_dataset(json, dataset, 4);
	}
	if (!first)
		json << "\n  ";
	json << "]\n";
	json << "}\n";

	std::ofstream file(output, std::ios::binary);
	if (!file) {
		std::cerr << "cannot write " << output << std::endl;
		return false;
	}
	const std::string text = json.str();
	file.write(text.data(), static_cast<std::streamsize>(text.size()));
	return file.good();
}

void print_usage() {
	std::cerr << "usage: vangers_ui_content_ir --emit-ir acs <source.scr> <output.json>"
			  << std::endl;
	std::cerr << "       vangers_ui_content_ir --emit-ir ml <source.scr> <output.json>"
			  << std::endl;
	std::cerr << "       vangers_ui_content_ir --emit-ir iscreen <source.scr> <output.json>"
			  << std::endl;
	std::cerr << "       vangers_ui_content_ir --emit-toml "
				 "iscreen|ml|prm|menus|bitmaps|locations|indicators|counters|buttons|panels|"
				 "matrices|items|"
				 "world|surfaces "
				 "<source.scr> <output.toml>"
			  << std::endl;
	std::cerr << "       vangers_ui_content_ir --emit-lua "
				 "iscreen|ml|prm|menus|bitmaps|locations|indicators|counters|buttons|panels|"
				 "matrices|items|"
				 "world|surfaces "
				 "<source.scr> <output.lua>"
			  << std::endl;
}

} // namespace

int RunUiContentIr(int argc, char **argv) {
	ErrH.show_message_box = false;
	const std::string_view mode = argc >= 2 ? argv[1] : "";
	const bool emit_ir = mode == "--emit-ir";
	const bool emit_toml = mode == "--emit-toml";
	const bool emit_lua = mode == "--emit-lua";
	if (argc != 5 || (!emit_ir && !emit_toml && !emit_lua)) {
		print_usage();
		return 2;
	}
	const std::string_view dialect = argv[2];
	if ((emit_ir && dialect != "acs" && dialect != "ml" && dialect != "iscreen") ||
		((emit_toml || emit_lua) && dialect != "iscreen" && dialect != "ml" && dialect != "prm" &&
			dialect != "menus" && dialect != "bitmaps" && dialect != "locations" &&
			dialect != "indicators" && dialect != "counters" && dialect != "buttons" &&
			dialect != "panels" && dialect != "matrices" && dialect != "items" &&
			dialect != "world" && dialect != "surfaces")) {
		std::cerr << "unsupported dialect: " << dialect << std::endl;
		print_usage();
		return 2;
	}
	// The tool reuses the game entry point, which would otherwise run the
	// normal application shutdown path (server/socket cleanup) before the
	// process exits. This is a one-shot parser, so terminate right here.
	bool emitted = false;
	if (emit_ir) {
		emitted = dialect == "acs"	? emit_acs_ir(argv[3], argv[4])
				  : dialect == "ml" ? emit_ml_ir(argv[3], argv[4])
									: emit_iscreen_ir(argv[3], argv[4]);
	} else if (emit_toml) {
		if (dialect == "iscreen") {
			emitted = emit_iscreen_toml(argv[3], argv[4]);
		} else if (dialect == "prm") {
			emitted = emit_prm_toml(argv[3], argv[4]);
		} else if (dialect == "menus") {
			emitted = emit_menus_toml(argv[3], argv[4]);
		} else if (dialect == "bitmaps") {
			emitted = emit_bitmap_menus_toml(argv[3], argv[4]);
		} else if (dialect == "locations") {
			emitted = emit_locations_toml(argv[3], argv[4]);
		} else if (dialect == "indicators") {
			emitted = emit_indicators_toml(argv[3], argv[4]);
		} else if (dialect == "counters") {
			emitted = emit_counters_toml(argv[3], argv[4]);
		} else if (dialect == "buttons") {
			emitted = emit_buttons_toml(argv[3], argv[4]);
		} else if (dialect == "panels") {
			emitted = emit_panels_toml(argv[3], argv[4]);
		} else if (dialect == "matrices") {
			emitted = emit_matrices_toml(argv[3], argv[4]);
		} else if (dialect == "items") {
			emitted = emit_items_toml(argv[3], argv[4]);
		} else if (dialect == "world") {
			emitted = emit_world_toml(argv[3], argv[4]);
		} else if (dialect == "surfaces") {
			emitted = emit_surfaces_toml(argv[3], argv[4]);
		} else {
			emitted = emit_ml_toml(argv[3], argv[4]);
		}
	} else {
		if (dialect == "iscreen") {
			emitted = emit_iscreen_lua(argv[3], argv[4]);
		} else if (dialect == "prm") {
			emitted = emit_prm_lua(argv[3], argv[4]);
		} else if (dialect == "menus") {
			emitted = emit_menus_lua(argv[3], argv[4]);
		} else if (dialect == "bitmaps") {
			emitted = emit_bitmap_menus_lua(argv[3], argv[4]);
		} else if (dialect == "locations") {
			emitted = emit_locations_lua(argv[3], argv[4]);
		} else if (dialect == "indicators") {
			emitted = emit_indicators_lua(argv[3], argv[4]);
		} else if (dialect == "counters") {
			emitted = emit_counters_lua(argv[3], argv[4]);
		} else if (dialect == "buttons") {
			emitted = emit_buttons_lua(argv[3], argv[4]);
		} else if (dialect == "panels") {
			emitted = emit_panels_lua(argv[3], argv[4]);
		} else if (dialect == "matrices") {
			emitted = emit_matrices_lua(argv[3], argv[4]);
		} else if (dialect == "items") {
			emitted = emit_items_lua(argv[3], argv[4]);
		} else if (dialect == "world") {
			emitted = emit_world_lua(argv[3], argv[4]);
		} else if (dialect == "surfaces") {
			emitted = emit_surfaces_lua(argv[3], argv[4]);
		} else {
			emitted = emit_ml_lua(argv[3], argv[4]);
		}
	}
	std::exit(emitted ? 0 : 1);
}
