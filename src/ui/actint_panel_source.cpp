#include "ui/actint_panel_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/a_consts.h"
#include "actint/actint.h"
#include "actint/layout.h"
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

bool CheckInt(const std::string &path, int source, int compiled, std::string *report) {
	if (source == compiled) {
		return true;
	}
	*report =
		path + ": source " + std::to_string(source) + " != compiled " + std::to_string(compiled);
	return false;
}

bool CheckOptionalInt(
	const std::string &path,
	const std::optional<int> &source,
	int compiled,
	std::string *report
) {
	if (!source) {
		return true;
	}
	return CheckInt(path, *source, compiled, report);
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

bool ComparePanel(const PanelSource &source, const InfoPanel *compiled, std::string *report) {
	const std::string path = "panels." + source.list + "[" + std::to_string(source.type) + "]";
	return CheckInt(path + ".type", source.type, compiled->type, report) &&
		   CheckInt(path + ".interf", source.interf, compiled->interf_type, report) &&
		   CheckOptionalInt(path + ".x", source.x, compiled->PosX, report) &&
		   CheckOptionalInt(path + ".y", source.y, compiled->PosY, report) &&
		   CheckInt(path + ".anchor", source.anchor, static_cast<int>(compiled->anchor), report) &&
		   CheckInt(path + ".offs_x", source.offs_x, compiled->OffsX, report) &&
		   CheckInt(path + ".offs_y", source.offs_y, compiled->OffsY, report) &&
		   CheckInt(path + ".size_x", source.size_x, compiled->SizeX, report) &&
		   CheckInt(path + ".size_y", source.size_y, compiled->SizeY, report) &&
		   CheckInt(path + ".max_str", source.max_str, compiled->MaxStr, report) &&
		   CheckInt(path + ".bcol", source.bcol, compiled->bCol, report) &&
		   CheckInt(path + ".flags", source.flags, compiled->flags, report) &&
		   CheckInt(path + ".font", source.font, compiled->font, report) &&
		   CheckInt(path + ".vspace", source.vspace, compiled->vSpace, report) &&
		   CheckInt(path + ".hspace", source.hspace, compiled->hSpace, report) &&
		   CheckOptionalString(path + ".bml", source.bml, compiled->bml_name, report) &&
		   CheckOptionalString(path + ".ibs", source.ibs, compiled->ibs_name, report);
}

bool FindCompiledPanel(
	const std::string &list_name,
	int type,
	InfoPanel **panel,
	std::string *error
) {
	InfoPanel *single = nullptr;
	iList *list = nullptr;
	if (list_name == "main") {
		single = aScrDisp->iP;
	} else if (list_name == "iscr_main") {
		single = aScrDisp->iscr_iP;
	} else if (list_name == "info") {
		list = aScrDisp->infoPanels;
	} else if (list_name == "iscreen") {
		list = aScrDisp->i_infoPanels;
	} else {
		return Fail(error, "unknown InfoPanel list " + list_name);
	}
	if (list_name == "main" || list_name == "iscr_main") {
		if (single == nullptr) {
			return Fail(error, "compiled " + list_name + " InfoPanel is missing");
		}
		if (single->type != type) {
			return Fail(
				error,
				"compiled " + list_name + " InfoPanel type is " + std::to_string(single->type) +
					", expected " + std::to_string(type)
			);
		}
		*panel = single;
		return true;
	}
	if (list == nullptr) {
		return Fail(error, "compiled InfoPanel list " + list_name + " is missing");
	}
	InfoPanel *found = nullptr;
	int count = 0;
	int remaining = list->Size;
	for (auto *candidate = static_cast<InfoPanel *>(list->first);
		candidate != nullptr && remaining > 0;
		candidate = static_cast<InfoPanel *>(candidate->next), --remaining) {
		if (candidate->type != type) {
			continue;
		}
		found = candidate;
		++count;
	}
	if (count != 1) {
		return Fail(
			error,
			"compiled InfoPanel " + list_name + " type " + std::to_string(type) + " count is " +
				std::to_string(count)
		);
	}
	*panel = found;
	return true;
}

bool CreatePanels(const std::vector<PanelSource> &sources, std::string *error) {
	if (aScrDisp == nullptr) {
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
			aScrDisp->iP = panel;
		} else if (source.list == "iscr_main") {
			aScrDisp->iscr_iP = panel;
		} else if (source.list == "info") {
			aScrDisp->infoPanels->connect(panel);
		} else if (source.list == "iscreen") {
			aScrDisp->i_infoPanels->connect(panel);
		} else {
			return Fail(error, "unknown InfoPanel list " + source.list);
		}
	}
	g_panels_parity_report = "ok";
	g_source_panels_active = true;
	return true;
}

bool ReplacePanels(const std::vector<PanelSource> &sources, std::string *error) {
	if (aScrDisp == nullptr || aScrDisp->infoPanels == nullptr ||
		aScrDisp->i_infoPanels == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const int compiled_count = aScrDisp->infoPanels->Size + (aScrDisp->iP != nullptr ? 1 : 0) +
							   aScrDisp->i_infoPanels->Size +
							   (aScrDisp->iscr_iP != nullptr ? 1 : 0);
	if (static_cast<int>(sources.size()) != compiled_count) {
		return Fail(
			error,
			"source InfoPanel count " + std::to_string(sources.size()) +
				" does not match the compiled count " + std::to_string(compiled_count)
		);
	}
	std::vector<std::unique_ptr<InfoPanel>> built;
	built.reserve(sources.size());
	std::vector<InfoPanel *> targets;
	targets.reserve(sources.size());
	std::set<const InfoPanel *> covered;
	std::set<std::pair<std::string, int>> keys;
	for (const PanelSource &source : sources) {
		if (!keys.insert({source.list, source.type}).second) {
			return Fail(
				error,
				"InfoPanel " + source.list + "[" + std::to_string(source.type) + "] is duplicated"
			);
		}
		InfoPanel *panel = nullptr;
		if (!FindCompiledPanel(source.list, source.type, &panel, error)) {
			return false;
		}
		if (panel->ibs != nullptr || panel->bml != nullptr || panel->iScreenOwner != nullptr) {
			return Fail(error, "InfoPanels must be replaced before ActInt init");
		}
		if ((panel->anchor & WIDGET_ANCHOR_INITIALIZED) != 0) {
			return Fail(error, "InfoPanels must be replaced before the layout pass");
		}
		covered.insert(panel);
		targets.push_back(panel);
		built.emplace_back(BuildPanel(source));
	}

	std::string parity = "ok";
	for (std::size_t index = 0; index < sources.size() && parity == "ok"; ++index) {
		ComparePanel(sources[index], targets[index], &parity);
	}

	using std::swap;
	for (std::size_t index = 0; index < sources.size(); ++index) {
		InfoPanel *panel = targets[index];
		InfoPanel *source = built[index].get();
		swap(panel->type, source->type);
		swap(panel->interf_type, source->interf_type);
		if (sources[index].x) {
			swap(panel->PosX, source->PosX);
		}
		if (sources[index].y) {
			swap(panel->PosY, source->PosY);
		}
		swap(panel->anchor, source->anchor);
		swap(panel->OffsX, source->OffsX);
		swap(panel->OffsY, source->OffsY);
		swap(panel->SizeX, source->SizeX);
		swap(panel->SizeY, source->SizeY);
		swap(panel->MaxStr, source->MaxStr);
		swap(panel->bCol, source->bCol);
		swap(panel->flags, source->flags);
		swap(panel->font, source->font);
		swap(panel->vSpace, source->vSpace);
		swap(panel->hSpace, source->hSpace);
		swap(panel->bml_name, source->bml_name);
		swap(panel->ibs_name, source->ibs_name);
	}
	built.clear();
	g_panels_parity_report = parity;
	g_source_panels_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntPanels(bool russian, bool low_res, std::string *error) {
	if (aScrDisp == nullptr) {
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
	if (ActIntSourceOnlyMode()) {
		return CreatePanels(sources, error);
	}
	return ReplacePanels(sources, error);
}

bool SourceActIntPanelsActive() {
	return g_source_panels_active;
}

std::string SourceActIntPanelsParityReport() {
	return g_panels_parity_report;
}

} // namespace vangers::ui
