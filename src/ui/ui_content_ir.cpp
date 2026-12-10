// Development-only legacy UI content importer.
//
// Parses the original ACS `.scr` sources with the retained text parser and
// emits a normalized JSON description of the screen object graph. The game
// build never compiles this file or the text parser path: it reads the
// compiled resources instead.
//
// Usage (run from `data/`, include paths are resolved there):
//   vangers_ui_content_ir --emit-ir acs actint/acs_low.scr out/acs_low.json

#include "../global.h"

#include "../actint/aci_evnt.h"
#include "../actint/aci_scr.h"
#include "../settings/text_encoding.h"

#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

extern aciScreenDispatcher *acsScrD;
void LoadNativeAcsScreens(const char *fname, const char *bname);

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

template <typename T>
T *next_item(T *item) {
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
	for (auto *resource = static_cast<aciScreenResource *>(acsScrD->resources->fPtr);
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
		for (auto *command =
				 static_cast<aciScreenEventCommand *>(event->commSeq->fPtr);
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
		out << "\n" << pad2 << "{\"id\": " << sequence->ID
			<< ", \"resource\": " << sequence->ResourceID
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
		out << pad2 << "  \"flags\": " << object->flags << ", \"resource\": "
			<< geometry.resource << ", \"frame\": " << geometry.frame << ",\n";

		if (object->type == ACS_INPUT_FIELD_OBJ) {
			const auto *field = static_cast<const aciScreenInputField *>(object);
			out << pad2 << "  \"input\": {";
			out << "\"font\": " << field->font << ", \"iscreen_font\": "
				<< (field->flags & ACS_ISCREEN_FONT ? "true" : "false")
				<< ", \"string_len\": " << field->MaxStrLen << ", \"space\": "
				<< field->Space << ", \"align\": \""
				<< ((field->flags & ACS_ALIGN_CENTER) != 0 ? "center" : "left") << "\", "
				<< "\"colors\": [" << field->Color0 << ", " << field->Color1 << ", "
				<< field->Color2 << "], \"string\": " << json_string(field->string) << "},\n";
		} else if (object->type == ACS_SCROLLER_OBJ) {
			const auto *scroller = static_cast<const aciScreenScroller *>(object);
			out << pad2 << "  \"scroller\": {";
			out << "\"max_value\": " << scroller->MaxValue << ", \"colors\": ["
				<< scroller->Color << ", " << scroller->BackColor << "], \"resource\": "
				<< scroller->ScrResID << ", \"secondary_resource\": " << scroller->sResID
				<< ", \"active_w\": " << scroller->ActiveSX << ", \"active_h\": "
				<< scroller->ActiveSY << ", \"background\": "
				<< (scroller->flags & ACS_BACK_RES ? "true" : "false") << "},\n";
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
	if (acsScrD == nullptr) {
		std::cerr << "failed to parse ACS source: " << source << std::endl;
		return false;
	}

	std::ostringstream json;
	json << "{\n";
	json << "  \"dialect\": \"acs\",\n";
	json << "  \"source\": " << json_string(source) << ",\n";
	json << "  \"global_resources\": ";
	write_resources(json, acsScrD->resources, 2);
	json << ",\n";
	json << "  \"screens\": [";
	bool first = true;
	for (auto *screen = static_cast<aciScreen *>(acsScrD->scrList->fPtr); screen != nullptr;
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

void print_usage() {
	std::cerr << "usage: vangers_ui_content_ir --emit-ir acs <source.scr> <output.json>"
			  << std::endl;
}

} // namespace

int RunUiContentIr(int argc, char **argv) {
	if (argc != 5 || std::string_view(argv[1]) != "--emit-ir") {
		print_usage();
		return 2;
	}
	const std::string_view dialect = argv[2];
	if (dialect != "acs") {
		std::cerr << "unsupported dialect: " << dialect << std::endl;
		print_usage();
		return 2;
	}
	// The tool reuses the game entry point, which would otherwise run the
	// normal application shutdown path (server/socket cleanup) before the
	// process exits. This is a one-shot parser, so terminate right here.
	std::exit(emit_acs_ir(argv[3], argv[4]) ? 0 : 1);
}
