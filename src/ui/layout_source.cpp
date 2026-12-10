#include "ui/layout_source.h"

#include "core/script_paths.h"

#include <toml.hpp>

#include <array>
#include <fstream>
#include <optional>
#include <sstream>
#include <string_view>
#include <utility>
#include <vector>

namespace vangers::ui {
namespace {

using TomlValue = toml::ordered_value;
using TomlTable = toml::ordered_table;

const TomlValue *Find(const TomlTable &table, std::string_view key) {
	const auto found = table.find(std::string(key));
	return found == table.end() ? nullptr : &found->second;
}

std::optional<std::string> GetString(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_string()) {
		return std::nullopt;
	}
	return value->as_string(std::nothrow);
}

std::optional<long long> GetInteger(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_integer()) {
		return std::nullopt;
	}
	return value->as_integer(std::nothrow);
}

std::optional<bool> GetBoolean(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_boolean()) {
		return std::nullopt;
	}
	return value->as_boolean(std::nothrow);
}

std::optional<std::array<int, 3>> GetColorTriple(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_array()) {
		return std::nullopt;
	}
	const auto &array = value->as_array(std::nothrow);
	std::array<int, 3> colors{-1, -1, -1};
	for (std::size_t index = 0; index < colors.size() && index < array.size(); ++index) {
		if (array[index].is_integer()) {
			colors[index] = static_cast<int>(array[index].as_integer(std::nothrow));
		}
	}
	return colors;
}

std::string FormatErrors(const std::vector<toml::error_info> &errors) {
	std::string message;
	for (const toml::error_info &error : errors) {
		message += toml::format_error(error);
	}
	return message;
}

bool Fail(std::string *error, std::string message) {
	if (error != nullptr) {
		*error = std::move(message);
	}
	return false;
}

std::optional<std::string> ExtractEmbeddedToml(const std::string &source, std::string *error) {
	const std::size_t return_pos = source.rfind("return");
	if (return_pos == std::string::npos) {
		Fail(error, "layout source has no return statement");
		return std::nullopt;
	}
	const std::size_t open = source.find('[', return_pos);
	if (open == std::string::npos) {
		Fail(error, "layout source has no long-string opener");
		return std::nullopt;
	}
	std::size_t equals = 0;
	while (open + 1 + equals < source.size() && source[open + 1 + equals] == '=') {
		++equals;
	}
	if (open + 1 + equals >= source.size() || source[open + 1 + equals] != '[') {
		Fail(error, "layout source does not use a long string");
		return std::nullopt;
	}
	const std::string closer = "]" + std::string(equals, '=') + "]";
	const std::size_t start = open + 2 + equals;
	const std::size_t end = source.find(closer, start);
	if (end == std::string::npos) {
		Fail(error, "layout source long string is not closed");
		return std::nullopt;
	}
	return source.substr(start, end - start);
}

void ApplyLanguageOverrides(script::UiWidgetModel *widget, const TomlTable &record, bool russian) {
	if (!russian) {
		return;
	}
	if (const auto value = GetInteger(record, "x_ru")) {
		widget->x = static_cast<int>(*value);
	}
	if (const auto value = GetInteger(record, "y_ru")) {
		widget->y = static_cast<int>(*value);
	}
	if (const auto value = GetInteger(record, "w_ru")) {
		widget->w = static_cast<int>(*value);
	}
	if (const auto value = GetInteger(record, "h_ru")) {
		widget->h = static_cast<int>(*value);
	}
}

bool LoadWidget(
	const TomlTable &record,
	bool russian,
	script::UiWidgetModel *widget,
	std::string *error
) {
	widget->id = GetString(record, "id").value_or("");
	widget->kind = GetString(record, "kind").value_or("");
	widget->action = GetString(record, "action").value_or("");
	widget->text = GetString(record, "text").value_or("");
	widget->x = static_cast<int>(GetInteger(record, "x").value_or(0));
	widget->y = static_cast<int>(GetInteger(record, "y").value_or(0));
	widget->w = static_cast<int>(GetInteger(record, "w").value_or(0));
	widget->h = static_cast<int>(GetInteger(record, "h").value_or(0));
	widget->font = static_cast<int>(GetInteger(record, "font").value_or(-1));
	widget->terrain = static_cast<int>(GetInteger(record, "terrain").value_or(-1));
	widget->level = static_cast<int>(GetInteger(record, "level").value_or(-1));
	widget->scale = static_cast<int>(GetInteger(record, "scale").value_or(0));
	widget->max_value = static_cast<int>(GetInteger(record, "max_value").value_or(0));
	widget->space = static_cast<int>(GetInteger(record, "space").value_or(-1));
	widget->file = GetString(record, "file").value_or("");
	widget->focusable = GetBoolean(record, "focusable").value_or(true);
	widget->visible = GetBoolean(record, "visible").value_or(true);

	widget->acs_id = static_cast<int>(GetInteger(record, "acs_id").value_or(0));
	widget->acs_font = static_cast<int>(GetInteger(record, "acs_font").value_or(0));
	widget->acs_iscreen_font = GetBoolean(record, "acs_iscreen_font").value_or(true);
	widget->acs_string_len = static_cast<int>(GetInteger(record, "acs_string_len").value_or(0));
	widget->acs_space = static_cast<int>(GetInteger(record, "acs_space").value_or(1));
	widget->acs_align = GetString(record, "acs_align").value_or("center");
	if (const auto colors = GetColorTriple(record, "acs_colors")) {
		widget->acs_colors[0] = (*colors)[0];
		widget->acs_colors[1] = (*colors)[1];
		widget->acs_colors[2] = (*colors)[2];
	}
	widget->acs_resource = GetString(record, "acs_resource").value_or("");
	widget->acs_secondary_resource = GetString(record, "acs_secondary_resource").value_or("");
	widget->acs_active_w = static_cast<int>(GetInteger(record, "acs_active_w").value_or(0));
	widget->acs_active_h = static_cast<int>(GetInteger(record, "acs_active_h").value_or(0));
	widget->acs_background = GetBoolean(record, "acs_background").value_or(false);
	widget->acs_slot = static_cast<int>(GetInteger(record, "acs_slot").value_or(-1));
	widget->acs_sequence = static_cast<int>(GetInteger(record, "acs_sequence").value_or(0));
	widget->acs_frame_start = static_cast<int>(GetInteger(record, "acs_frame_start").value_or(0));
	widget->acs_frame_end = static_cast<int>(GetInteger(record, "acs_frame_end").value_or(-1));
	widget->acs_frame_delta = static_cast<int>(GetInteger(record, "acs_frame_delta").value_or(1));

	ApplyLanguageOverrides(widget, record, russian);

	if (!widget->text.empty()) {
		std::string label;
		if (!LookupAcsFallbackText(widget->text, russian, &label)) {
			return Fail(error, "layout text key is not in the ACS fallback: " + widget->text);
		}
		widget->label = std::move(label);
	}
	return true;
}

} // namespace

std::string LayoutSourceRoot() {
	static const std::string root = vangers::core::ResolveScriptsRoot("ui/layouts/main_menu.lua");
	return root;
}

bool LookupAcsFallbackText(const std::string &key, bool russian, std::string *text) {
	struct Entry {
		const char *key;
		const char *en;
		const char *ru;
	};
	static constexpr Entry kEntries[] = {
		{"pause.game_paused", "GAME PAUSED", "ПАУЗА"},
		{"pause.sound", "SOUND", "ЗВУК"},
		{"pause.music", "MUSIC", "МУЗЫКА"},
		{"pause.tips", "TIPS", "ПОДСКАЗКИ"},
		{"pause.autorun", "AUTO ACC.", "АВТОУСКОРЕНИЕ"},
		{"pause.resume_game", "RESUME GAME", "ПРОДОЛЖИТЬ ИГРУ"},
		{"pause.abort_game", "ABORT GAME", "ПРЕРВАТЬ ИГРУ"},
		{"save.title", "SAVE GAME", "СОХРАНИТЬ ИГРУ"},
		{"load.empty", "Empty slot", "Пустой слот"},
		{"load.unnamed", "Unnamed save", "Без названия"},
		{"graphics.on", "ON", "ДА"},
		{"graphics.off", "OFF", "НЕТ"},
		{"controls.on", "ON", "ВКЛ."},
		{"controls.off", "OFF", "ВЫКЛ."},
	};
	for (const Entry &entry : kEntries) {
		if (key == entry.key) {
			if (text != nullptr) {
				*text = russian ? entry.ru : entry.en;
			}
			return true;
		}
	}
	return false;
}

bool LoadLayoutSource(
	const std::string &path,
	bool russian,
	script::UiScreenModel *screen,
	std::string *error
) {
	if (screen == nullptr) {
		return Fail(error, "layout source output is null");
	}
	std::ifstream stream(path, std::ios::binary);
	if (!stream) {
		return Fail(error, "cannot open layout source: " + path);
	}
	std::ostringstream buffer;
	buffer << stream.rdbuf();
	const std::string source = buffer.str();

	const auto toml_text = ExtractEmbeddedToml(source, error);
	if (!toml_text.has_value()) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(*toml_text);
	if (parsed.is_err()) {
		return Fail(
			error, "cannot parse layout source " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	const TomlTable &root = document.as_table(std::nothrow);

	script::UiScreenModel model;
	model.name = GetString(root, "name").value_or("");
	model.width = static_cast<int>(GetInteger(root, "width").value_or(0));
	model.height = static_cast<int>(GetInteger(root, "height").value_or(0));
	model.acs_screen_id = static_cast<int>(GetInteger(root, "acs_screen_id").value_or(0));
	model.acs_background_id = static_cast<int>(GetInteger(root, "acs_background_id").value_or(0));
	model.acs_background = GetString(root, "acs_background").value_or("");
	if (model.name.empty() || model.width <= 0 || model.height <= 0) {
		return Fail(error, "layout source is missing name/width/height: " + path);
	}

	const TomlValue *widgets = Find(root, "widgets");
	if (widgets == nullptr || !widgets->is_array()) {
		return Fail(error, "layout source has no widgets array: " + path);
	}
	for (const TomlValue &entry : widgets->as_array(std::nothrow)) {
		if (!entry.is_table()) {
			return Fail(error, "layout widget is not a table: " + path);
		}
		script::UiWidgetModel widget;
		if (!LoadWidget(entry.as_table(std::nothrow), russian, &widget, error)) {
			return false;
		}
		model.widgets.push_back(std::move(widget));
	}

	*screen = std::move(model);
	return true;
}

} // namespace vangers::ui
