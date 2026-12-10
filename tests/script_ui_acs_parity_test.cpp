#include "script/script_engine.h"
#include "script/script_host.h"
#include "script/ui_model.h"
#include "ui/layout_source.h"

#include <toml.hpp>

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

std::string FormatErrors(const std::vector<toml::error_info> &errors) {
	std::string message;
	for (const toml::error_info &error : errors) {
		message += toml::format_error(error);
	}
	return message;
}

std::optional<toml::ordered_value> LoadToml(const std::filesystem::path &path, const char *name) {
	if (!std::filesystem::is_regular_file(path)) {
		Check(false, std::string(name) + " exists", path.string());
		return std::nullopt;
	}
	auto parsed = toml::try_parse<toml::ordered_type_config>(path);
	if (parsed.is_err()) {
		Check(false, std::string("parse ") + name, FormatErrors(parsed.unwrap_err()));
		return std::nullopt;
	}
	return parsed.unwrap();
}

std::optional<std::string> FindString(const toml::ordered_table &table, const char *key) {
	const auto found = table.find(key);
	if (found == table.end() || !found->second.is_string()) {
		return std::nullopt;
	}
	return found->second.as_string(std::nothrow);
}

std::optional<long long> FindInteger(const toml::ordered_table &table, const char *key) {
	const auto found = table.find(key);
	if (found == table.end() || !found->second.is_integer()) {
		return std::nullopt;
	}
	return found->second.as_integer(std::nothrow);
}

bool IsAcsWidget(const vangers::script::UiWidgetModel &widget) {
	return widget.kind == "acs_input" || widget.kind == "acs_scroller" || widget.kind == "acs_base";
}

std::string BuildSignature(const vangers::script::UiScreenModel &screen) {
	std::ostringstream out;
	out << "id=" << screen.acs_screen_id;
	out << "|bg=" << screen.acs_background_id << ":" << screen.acs_background;

	std::vector<const vangers::script::UiWidgetModel *> widgets;
	for (const auto &widget : screen.widgets) {
		if (IsAcsWidget(widget)) {
			widgets.push_back(&widget);
		}
	}
	std::sort(widgets.begin(), widgets.end(), [](const auto *left, const auto *right) {
		return left->acs_id < right->acs_id;
	});

	for (const auto *widget : widgets) {
		out << "|obj=" << widget->acs_id;
		if (widget->kind == "acs_input") {
			out << ",input," << widget->x << ',' << widget->y << ',' << widget->w << ','
				<< widget->h << ",font=" << widget->acs_font
				<< ",iscreen=" << (widget->acs_iscreen_font ? 1 : 0)
				<< ",len=" << widget->acs_string_len << ",space=" << widget->acs_space
				<< ",align=" << widget->acs_align << ",colors=" << widget->acs_colors[0] << ','
				<< widget->acs_colors[1] << ',' << widget->acs_colors[2];
			if (!widget->text.empty()) {
				out << ",text=" << widget->label;
			}
			if (widget->acs_slot >= 0) {
				out << ",slot=" << widget->acs_slot;
			}
		} else if (widget->kind == "acs_scroller") {
			out << ",scroller," << widget->x << ',' << widget->y << ',' << widget->w << ','
				<< widget->h << ",max=" << widget->max_value << ",colors=" << widget->acs_colors[0]
				<< ',' << widget->acs_colors[1] << ",res=" << widget->acs_resource
				<< ",res2=" << widget->acs_secondary_resource << ",active=" << widget->acs_active_w
				<< ',' << widget->acs_active_h << ",bg=" << (widget->acs_background ? 1 : 0);
		} else {
			out << ",base," << widget->x << ',' << widget->y << ',' << widget->w << ',' << widget->h
				<< ",res=" << widget->acs_resource;
			if (widget->acs_sequence > 0) {
				out << ",seq=" << widget->acs_sequence << ':' << widget->acs_frame_start << ':'
					<< widget->acs_frame_end << ':' << widget->acs_frame_delta;
			}
		}
	}
	return out.str();
}

} // namespace

int main() {
	using namespace vangers::script;

	ScriptEngine engine;
	std::string error;
	Check(engine.Initialize(&error), "initialize engine", error);

	ScriptHost host(engine, TEST_SCRIPTS_DIR);
	Check(host.RequireModule("ui/renderer", &error), "load ui/renderer", error);

	const auto parsed = LoadToml(TEST_ACS_PARITY_FILE, "acs parity fixture");
	if (!parsed.has_value() || !parsed->is_table()) {
		return 1;
	}
	const auto &root = parsed->as_table(std::nothrow);
	Check(FindInteger(root, "version").value_or(0) == 1, "acs parity version must be 1");

	const auto found = root.find("screens");
	if (found == root.end() || !found->second.is_array()) {
		Check(false, "acs parity fixture screens must be an array");
		return 1;
	}

	std::set<std::string> covered;
	int compared = 0;
	for (const auto &entry : found->second.as_array(std::nothrow)) {
		if (!entry.is_table()) {
			Check(false, "acs parity screen must be a table");
			continue;
		}
		const auto &record = entry.as_table(std::nothrow);
		const auto language = FindString(record, "language");
		const auto layout = FindString(record, "layout");
		const auto expected = FindString(record, "signature");
		if (!language.has_value() || !layout.has_value() || !expected.has_value()) {
			Check(false, "acs parity screen needs language, layout and signature");
			continue;
		}
		Check(
			covered.insert(*language + "/" + *layout).second,
			"duplicate acs parity screen",
			*language + "/" + *layout
		);
		Check(SelectUiLanguage(engine, *language, &error), "select language", error);

		UiScreenModel screen;
		if (!LoadUiScreen(engine, *layout, &screen, &error)) {
			Check(false, "load acs layout " + *layout, error);
			continue;
		}
		const std::string actual = BuildSignature(screen);
		if (actual != *expected) {
			std::cerr << "FAIL: acs source graph " << *language << "/" << *layout << '\n';
			std::cerr << "  expected: " << *expected << '\n';
			std::cerr << "  actual:   " << actual << '\n';
			++failures;
		}

		UiScreenModel source_screen;
		const std::string source_path =
			std::string(TEST_SCRIPTS_DIR) + "/ui/layouts/" + *layout + ".lua";
		if (!vangers::ui::LoadLayoutSource(
				source_path, *language == "ru", &source_screen, &error
			)) {
			Check(false, "load acs layout source " + *layout, error);
			continue;
		}
		const std::string source_actual = BuildSignature(source_screen);
		if (source_actual != actual) {
			std::cerr << "FAIL: scripting-off source graph " << *language << "/" << *layout << '\n';
			std::cerr << "  lua: " << actual << '\n';
			std::cerr << "  cpp: " << source_actual << '\n';
			++failures;
		}
		++compared;
	}

	Check(compared == 10, "acs parity screen count", std::to_string(compared));
	engine.Shutdown();
	if (failures != 0) {
		std::cerr << failures << " failures\n";
		return 1;
	}
	std::cout << "acs source graph parity passed (" << compared << " screens)\n";
	return 0;
}
