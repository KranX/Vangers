#include "ui/actint_indicator_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/actint.h"
#include "settings/text_encoding.h"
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

bool g_source_indicators_active = false;
std::string g_indicators_parity_report = "not checked";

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

struct IndicatorSource {
	int id = 0;
	int type = 0;
	int num_values = 1;
	int x = 0;
	int y = 0;
	int flags = 0;
	int corner = 0;
	std::string prompt;
	std::string bml;
};

bool BuildIndicatorSource(
	const TomlTable &record,
	std::size_t index,
	IndicatorSource *indicator,
	std::string *error
) {
	const auto id = GetInteger(record, "id");
	const auto type = GetInteger(record, "type");
	const auto num_values = GetInteger(record, "num_values");
	const auto x = GetInteger(record, "x");
	const auto y = GetInteger(record, "y");
	const auto flags = GetInteger(record, "flags");
	const auto corner = GetInteger(record, "corner");
	if (!id || !type || !num_values || !x || !y || !flags || !corner) {
		return Fail(error, "HUD indicator " + std::to_string(index) + " is missing a field");
	}
	if (*num_values < 1 || *num_values > 16) {
		return Fail(error, "HUD indicator " + std::to_string(*id) + " has an invalid num_values");
	}
	indicator->id = *id;
	indicator->type = *type;
	indicator->num_values = *num_values;
	indicator->x = *x;
	indicator->y = *y;
	indicator->flags = *flags;
	indicator->corner = *corner;
	if (const auto prompt = GetString(record, "prompt")) {
		indicator->prompt = *prompt;
	}
	if (const auto bml = GetString(record, "bml")) {
		indicator->bml = *bml;
	}
	return true;
}

aIndData *BuildIndicator(const IndicatorSource &source) {
	auto *indicator = new aIndData;
	indicator->ID = source.id;
	indicator->type = source.type;
	if (indicator->NumVals != source.num_values) {
		indicator->NumVals = source.num_values;
		indicator->alloc_mem();
	}
	indicator->PosX = source.x;
	indicator->PosY = source.y;
	indicator->flags = source.flags;
	indicator->CornerNum = source.corner;
	if (!source.prompt.empty()) {
		const std::string prompt = vangers::settings::utf8_to_cp866(source.prompt);
		indicator->promptData = CopyString(prompt);
	}
	if (!source.bml.empty()) {
		indicator->bml = new bmlObject;
		const std::string name = vangers::settings::utf8_to_cp866(source.bml);
		indicator->bml->init_name(const_cast<char *>(name.c_str()));
	}
	return indicator;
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

bool CompareIndicator(
	const IndicatorSource &source,
	const aIndData *compiled,
	std::string *report
) {
	const std::string path = "indicators[" + std::to_string(source.id) + "]";
	const std::string prompt = vangers::settings::utf8_to_cp866(source.prompt);
	const std::string bml =
		compiled->bml != nullptr && compiled->bml->name != nullptr ? compiled->bml->name : "";
	return CheckInt(path + ".id", source.id, compiled->ID, report) &&
		   CheckInt(path + ".type", source.type, compiled->type, report) &&
		   CheckInt(path + ".num_values", source.num_values, compiled->NumVals, report) &&
		   CheckInt(path + ".x", source.x, compiled->PosX, report) &&
		   CheckInt(path + ".y", source.y, compiled->PosY, report) &&
		   CheckInt(path + ".flags", source.flags, compiled->flags, report) &&
		   CheckInt(path + ".corner", source.corner, compiled->CornerNum, report) &&
		   CheckString(path + ".prompt", prompt, compiled->promptData, report) &&
		   CheckString(path + ".bml", source.bml, bml.c_str(), report);
}

bool FindCompiledIndicator(int id, aIndData **indicator, std::string *error) {
	aIndData *found = nullptr;
	int count = 0;
	int remaining = aScrDisp->indList->Size;
	for (auto *candidate = static_cast<aIndData *>(aScrDisp->indList->first);
		candidate != nullptr && remaining > 0;
		candidate = static_cast<aIndData *>(candidate->next), --remaining) {
		if (candidate->ID != id) {
			continue;
		}
		found = candidate;
		++count;
	}
	if (count != 1) {
		return Fail(
			error,
			"compiled HUD indicator " + std::to_string(id) + " count is " + std::to_string(count)
		);
	}
	*indicator = found;
	return true;
}

bool CreateIndicators(const std::vector<IndicatorSource> &sources, std::string *error) {
	if (aScrDisp == nullptr || aScrDisp->indList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	for (const IndicatorSource &source : sources) {
		aScrDisp->indList->connect(BuildIndicator(source));
	}
	g_indicators_parity_report = "ok";
	g_source_indicators_active = true;
	return true;
}

bool ReplaceIndicators(const std::vector<IndicatorSource> &sources, std::string *error) {
	if (aScrDisp == nullptr || aScrDisp->indList == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	if (static_cast<int>(sources.size()) != aScrDisp->indList->Size) {
		return Fail(
			error,
			"source indicator count " + std::to_string(sources.size()) +
				" does not match the compiled count " + std::to_string(aScrDisp->indList->Size)
		);
	}
	std::vector<std::unique_ptr<aIndData>> built;
	built.reserve(sources.size());
	std::vector<aIndData *> targets;
	targets.reserve(sources.size());
	for (const IndicatorSource &source : sources) {
		aIndData *indicator = nullptr;
		if (!FindCompiledIndicator(source.id, &indicator, error)) {
			return false;
		}
		if (indicator->pict_buf != nullptr || indicator->SizeX != 0 || indicator->SizeY != 0) {
			return Fail(error, "HUD indicators must be replaced before ActInt init");
		}
		if (indicator->NumVals != source.num_values) {
			return Fail(
				error,
				"HUD indicator " + std::to_string(source.id) +
					" num_values must match the compiled allocation"
			);
		}
		targets.push_back(indicator);
		built.emplace_back(BuildIndicator(source));
	}

	std::string parity = "ok";
	for (std::size_t index = 0; index < sources.size() && parity == "ok"; ++index) {
		CompareIndicator(sources[index], targets[index], &parity);
	}

	using std::swap;
	for (std::size_t index = 0; index < sources.size(); ++index) {
		aIndData *indicator = targets[index];
		aIndData *source = built[index].get();
		swap(indicator->ID, source->ID);
		swap(indicator->type, source->type);
		swap(indicator->NumVals, source->NumVals);
		swap(indicator->PosX, source->PosX);
		swap(indicator->PosY, source->PosY);
		swap(indicator->flags, source->flags);
		swap(indicator->CornerNum, source->CornerNum);
		swap(indicator->promptData, source->promptData);
		swap(indicator->bml, source->bml);
	}
	built.clear();
	g_indicators_parity_report = parity;
	g_source_indicators_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntIndicators(bool russian, bool low_res, std::string *error) {
	if (aScrDisp == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const std::string variant = std::string(low_res ? "low_" : "high_") + (russian ? "ru" : "en");
	const std::string path = LayoutSourceRoot() + "/data/actint/hud_indicators/" + variant + ".lua";
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error,
			"cannot parse HUD indicator source " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "HUD indicator source root is not a table: " + path);
	}
	const auto *records = GetTableArray(document.as_table(std::nothrow), "indicators");
	if (records == nullptr || records->empty()) {
		return Fail(error, "HUD indicator source has no indicators: " + path);
	}
	std::vector<IndicatorSource> sources;
	sources.reserve(records->size());
	std::set<int> ids;
	for (std::size_t index = 0; index < records->size(); ++index) {
		const TomlValue &entry = (*records)[index];
		if (!entry.is_table()) {
			return Fail(error, "HUD indicator entry is not a table: " + path);
		}
		IndicatorSource source;
		if (!BuildIndicatorSource(entry.as_table(std::nothrow), index, &source, error)) {
			return false;
		}
		if (!ids.insert(source.id).second) {
			return Fail(error, "HUD indicator id is duplicated: " + path);
		}
		sources.push_back(std::move(source));
	}
	if (ActIntSourceOnlyMode()) {
		return CreateIndicators(sources, error);
	}
	return ReplaceIndicators(sources, error);
}

bool SourceActIntIndicatorsActive() {
	return g_source_indicators_active;
}

std::string SourceActIntIndicatorsParityReport() {
	return g_indicators_parity_report;
}

} // namespace vangers::ui
