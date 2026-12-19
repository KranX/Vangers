#include "../legacy/legacy_state.h"
#include "ui/actint_panel_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/a_consts.h"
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

bool g_source_panels_active = false;
std::string g_panels_parity_report = "not checked";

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

struct PanelSource {
	std::string list;
	int type = 0;
	int interf = INF_PANEL;
	std::optional<int> x;
	std::optional<int> y;
	int anchor = 0;
	int offs_x = 0;
	int offs_y = 0;
	int size_x = 0;
	int size_y = 0;
	int max_str = 3;
	int bcol = -1;
	int flags = 0;
	int font = 0;
	int vspace = I_STR_SPACE;
	int hspace = I_STR_SPACE;
	std::optional<std::string> bml;
	std::optional<std::string> ibs;
};

bool BuildPanelSource(
	const TomlTable &record,
	std::size_t index,
	PanelSource *panel,
	std::string *error
) {
	const auto list = GetString(record, "list");
	const auto type = GetInteger(record, "type");
	const auto interf = GetInteger(record, "interf");
	const auto x = GetInteger(record, "x");
	const auto y = GetInteger(record, "y");
	const auto anchor = GetInteger(record, "anchor");
	const auto offs_x = GetInteger(record, "offs_x");
	const auto offs_y = GetInteger(record, "offs_y");
	const auto size_x = GetInteger(record, "size_x");
	const auto size_y = GetInteger(record, "size_y");
	const auto max_str = GetInteger(record, "max_str");
	const auto bcol = GetInteger(record, "bcol");
	const auto flags = GetInteger(record, "flags");
	const auto font = GetInteger(record, "font");
	const auto vspace = GetInteger(record, "vspace");
	const auto hspace = GetInteger(record, "hspace");
	if (!list || !type || !interf || !anchor || !offs_x || !offs_y || !size_x || !size_y ||
		!max_str || !bcol || !flags || !font || !vspace || !hspace) {
		return Fail(error, "InfoPanel " + std::to_string(index) + " is missing a field");
	}
	if (*list != "main" && *list != "info" && *list != "iscr_main" && *list != "iscreen") {
		return Fail(error, "InfoPanel " + std::to_string(index) + " has an unknown list");
	}
	panel->list = *list;
	panel->type = *type;
	panel->interf = *interf;
	panel->x = x;
	panel->y = y;
	panel->anchor = *anchor;
	panel->offs_x = *offs_x;
	panel->offs_y = *offs_y;
	panel->size_x = *size_x;
	panel->size_y = *size_y;
	panel->max_str = *max_str;
	panel->bcol = *bcol;
	panel->flags = *flags;
	panel->font = *font;
	panel->vspace = *vspace;
	panel->hspace = *hspace;
	if (const auto bml = GetString(record, "bml")) {
		panel->bml = *bml;
	}
	if (const auto ibs = GetString(record, "ibs")) {
		panel->ibs = *ibs;
	}
	return true;
}

InfoPanel *BuildPanel(const PanelSource &source) {
	auto *panel = new InfoPanel;
	panel->type = source.type;
	panel->interf_type = source.interf;
	if (source.x) {
		panel->PosX = *source.x;
	}
	if (source.y) {
		panel->PosY = *source.y;
	}
	panel->anchor = static_cast<unsigned int>(source.anchor);
	panel->OffsX = source.offs_x;
	panel->OffsY = source.offs_y;
	panel->SizeX = source.size_x;
	panel->SizeY = source.size_y;
	panel->MaxStr = source.max_str;
	panel->bCol = source.bcol;
	panel->flags = source.flags;
	panel->font = source.font;
	panel->vSpace = source.vspace;
	panel->hSpace = source.hspace;
	if (source.bml) {
		panel->bml_name = CopyString(*source.bml);
	}
	if (source.ibs) {
		panel->ibs_name = CopyString(*source.ibs);
	}
	return panel;
}

bool CreatePanels(const std::vector<PanelSource> &sources, std::string *error) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	std::set<std::pair<std::string, int>> keys;
	for (const PanelSource &source : sources) {
		if (!keys.insert({source.list, source.type}).second) {
			return Fail(
				error,
				"InfoPanel " + source.list + "[" + std::to_string(source.type) + "] is duplicated"
			);
		}
		InfoPanel *panel = BuildPanel(source);
		if (source.list == "main") {
			vangers::legacy::act_int_dispatcher()->iP = panel;
		} else if (source.list == "iscr_main") {
			vangers::legacy::act_int_dispatcher()->iscr_iP = panel;
		} else if (source.list == "info") {
			vangers::legacy::act_int_dispatcher()->infoPanels->connect(panel);
		} else if (source.list == "iscreen") {
			vangers::legacy::act_int_dispatcher()->i_infoPanels->connect(panel);
		} else {
			return Fail(error, "unknown InfoPanel list " + source.list);
		}
	}
	g_panels_parity_report = "ok";
	g_source_panels_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntPanels(bool russian, bool low_res, std::string *error) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const std::string variant = std::string(low_res ? "low_" : "high_") + (russian ? "ru" : "en");
	const std::string path = LayoutSourceRoot() + "/data/actint/info_panels/" + variant + ".lua";
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error,
			"cannot parse InfoPanel source " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "InfoPanel source root is not a table: " + path);
	}
	const auto *records = GetTableArray(document.as_table(std::nothrow), "panels");
	if (records == nullptr || records->empty()) {
		return Fail(error, "InfoPanel source has no panels: " + path);
	}
	std::vector<PanelSource> sources;
	sources.reserve(records->size());
	for (std::size_t index = 0; index < records->size(); ++index) {
		const TomlValue &entry = (*records)[index];
		if (!entry.is_table()) {
			return Fail(error, "InfoPanel entry is not a table: " + path);
		}
		PanelSource source;
		if (!BuildPanelSource(entry.as_table(std::nothrow), index, &source, error)) {
			return false;
		}
		sources.push_back(std::move(source));
	}
	return CreatePanels(sources, error);
}

bool SourceActIntPanelsActive() {
	return g_source_panels_active;
}

std::string SourceActIntPanelsParityReport() {
	return g_panels_parity_report;
}

} // namespace vangers::ui
