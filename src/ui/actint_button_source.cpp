#include "../legacy/legacy_state.h"
#include "ui/actint_button_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/actint.h"
#include "actint/layout.h"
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

bool g_source_buttons_active = false;
std::string g_buttons_parity_report = "not checked";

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

struct ButtonSource {
	std::string list;
	int id = 0;
	int type = 0;
	int x = 0;
	int y = 0;
	int anchor = 0;
	int control = 0;
	int flags = 0;
	ActIntAction action = ActIntAction::none;
	int event = 0;
	int active = 0;
	std::optional<std::string> prompt;
	std::string fname;
	int frame_w = 0;
	int frame_h = 0;
	int frames = 0;
};

bool BuildButtonSource(
	const TomlTable &record,
	std::size_t index,
	ButtonSource *button,
	std::string *error
) {
	const auto list = GetString(record, "list");
	const auto id = GetInteger(record, "id");
	const auto type = GetInteger(record, "type");
	const auto x = GetInteger(record, "x");
	const auto y = GetInteger(record, "y");
	const auto anchor = GetInteger(record, "anchor");
	const auto control = GetInteger(record, "control");
	const auto flags = GetInteger(record, "flags");
	const auto action_name = GetString(record, "action");
	const auto event = GetInteger(record, "event");
	const auto active = GetInteger(record, "active");
	const auto fname = GetString(record, "fname");
	const auto frame_w = GetInteger(record, "frame_w");
	const auto frame_h = GetInteger(record, "frame_h");
	const auto frames = GetInteger(record, "frames");
	if (!list || !id || !type || !x || !y || !anchor || !control || !flags || !action_name ||
		!event || !active || !fname || !frame_w || !frame_h || !frames) {
		return Fail(error, "HUD button " + std::to_string(index) + " is missing a field");
	}
	if (*list != "int" && *list != "inv" && *list != "inf") {
		return Fail(error, "HUD button " + std::to_string(index) + " has an unknown list");
	}
	ActIntAction action = ActIntAction::none;
	if (!ActIntActionFromName(action_name->c_str(), &action)) {
		return Fail(error, "HUD button " + std::to_string(*id) + " has an unknown action");
	}
	if (*frame_w < 1 || *frame_w > 4096 || *frame_h < 1 || *frame_h > 4096 || *frames < 1 ||
		*frames > 256) {
		return Fail(
			error, "HUD button " + std::to_string(*id) + " has an invalid frame sequence header"
		);
	}
	button->list = *list;
	button->id = *id;
	button->type = *type;
	button->x = *x;
	button->y = *y;
	button->anchor = *anchor;
	button->control = *control;
	button->flags = *flags;
	button->action = action;
	button->event = *event;
	button->active = *active;
	if (const auto prompt = GetString(record, "prompt")) {
		button->prompt = *prompt;
	}
	button->fname = *fname;
	button->frame_w = *frame_w;
	button->frame_h = *frame_h;
	button->frames = *frames;
	return true;
}

iList *ButtonList(const std::string &name) {
	if (name == "int") {
		return vangers::legacy::act_int_dispatcher()->intButtons;
	}
	if (name == "inv") {
		return vangers::legacy::act_int_dispatcher()->invButtons;
	}
	return vangers::legacy::act_int_dispatcher()->infButtons;
}

aButton *BuildButton(const ButtonSource &source) {
	auto *button = new aButton;
	button->ID = source.id;
	button->ControlID = source.control;
	button->PosX = source.x;
	button->PosY = source.y;
	button->anchor = static_cast<unsigned int>(source.anchor);
	button->type = source.type;
	button->flags = source.flags;
	button->activeCount = source.active;
	button->action = source.action;
	button->eventData = source.event;
	button->fname = CopyString(source.fname);
	if (source.prompt) {
		button->promptData = CopyString(*source.prompt);
	}
	return button;
}

bool CreateButtons(const std::vector<ButtonSource> &sources, std::string *error) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	std::set<std::pair<std::string, int>> keys;
	for (const ButtonSource &source : sources) {
		if (!keys.insert({source.list, source.id}).second) {
			return Fail(
				error, "button " + source.list + "[" + std::to_string(source.id) + "] is duplicated"
			);
		}
		ButtonList(source.list)->connect(BuildButton(source));
	}
	g_buttons_parity_report = "ok";
	g_source_buttons_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntButtons(bool russian, bool low_res, std::string *error) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const std::string variant = std::string(low_res ? "low_" : "high_") + (russian ? "ru" : "en");
	const std::string path = LayoutSourceRoot() + "/data/actint/hud_buttons/" + variant + ".lua";
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error,
			"cannot parse HUD button source " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "HUD button source root is not a table: " + path);
	}
	const auto *records = GetTableArray(document.as_table(std::nothrow), "buttons");
	if (records == nullptr || records->empty()) {
		return Fail(error, "HUD button source has no buttons: " + path);
	}
	std::vector<ButtonSource> sources;
	sources.reserve(records->size());
	for (std::size_t index = 0; index < records->size(); ++index) {
		const TomlValue &entry = (*records)[index];
		if (!entry.is_table()) {
			return Fail(error, "HUD button entry is not a table: " + path);
		}
		ButtonSource source;
		if (!BuildButtonSource(entry.as_table(std::nothrow), index, &source, error)) {
			return false;
		}
		sources.push_back(std::move(source));
	}
	return CreateButtons(sources, error);
}

bool SourceActIntButtonsActive() {
	return g_source_buttons_active;
}

std::string SourceActIntButtonsParityReport() {
	return g_buttons_parity_report;
}

} // namespace vangers::ui
