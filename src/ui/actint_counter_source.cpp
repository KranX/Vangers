#include "ui/actint_counter_source.h"

#include <toml.hpp>

#include "global.h"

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

bool g_source_counters_active = false;
std::string g_counters_parity_report = "not checked";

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

struct CounterSource {
	std::string list;
	int id = 0;
	int type = 0;
	int x = 0;
	int y = 0;
	int size_x = 0;
	int size_y = 0;
	int anchor = 0;
	int max_len = 6;
	int flags = 0;
	int font = 0;
	int color = 30;
	int hspace = I_STR_SPACE;
	std::string ibs;
};

bool BuildCounterSource(
	const TomlTable &record,
	std::size_t index,
	CounterSource *counter,
	std::string *error
) {
	const auto list = GetString(record, "list");
	const auto id = GetInteger(record, "id");
	const auto type = GetInteger(record, "type");
	const auto x = GetInteger(record, "x");
	const auto y = GetInteger(record, "y");
	const auto size_x = GetInteger(record, "size_x");
	const auto size_y = GetInteger(record, "size_y");
	const auto anchor = GetInteger(record, "anchor");
	const auto max_len = GetInteger(record, "max_len");
	const auto flags = GetInteger(record, "flags");
	const auto font = GetInteger(record, "font");
	const auto color = GetInteger(record, "color");
	const auto hspace = GetInteger(record, "hspace");
	if (!list || !id || !type || !x || !y || !size_x || !size_y || !anchor || !max_len || !flags ||
		!font || !color || !hspace) {
		return Fail(error, "HUD counter " + std::to_string(index) + " is missing a field");
	}
	if (*list != "int" && *list != "inf" && *list != "inv" && *list != "i") {
		return Fail(error, "HUD counter " + std::to_string(index) + " has an unknown list");
	}
	if (*max_len < 1 || *max_len > 32) {
		return Fail(error, "HUD counter " + std::to_string(*id) + " has an invalid max_len");
	}
	counter->list = *list;
	counter->id = *id;
	counter->type = *type;
	counter->x = *x;
	counter->y = *y;
	counter->size_x = *size_x;
	counter->size_y = *size_y;
	counter->anchor = *anchor;
	counter->max_len = *max_len;
	counter->flags = *flags;
	counter->font = *font;
	counter->color = *color;
	counter->hspace = *hspace;
	if (const auto ibs = GetString(record, "ibs")) {
		counter->ibs = *ibs;
	}
	return true;
}

iList *CounterList(const std::string &name) {
	if (name == "int") {
		return aScrDisp->intCounters;
	}
	if (name == "inf") {
		return aScrDisp->infCounters;
	}
	if (name == "i") {
		return aScrDisp->i_Counters;
	}
	return aScrDisp->invCounters;
}

CounterPanel *BuildCounter(const CounterSource &source) {
	auto *counter = new CounterPanel;
	counter->ID = source.id;
	counter->type = source.type;
	counter->PosX = source.x;
	counter->PosY = source.y;
	counter->SizeX = source.size_x;
	counter->SizeY = source.size_y;
	counter->anchor = static_cast<unsigned int>(source.anchor);
	counter->MaxLen = source.max_len;
	counter->flags = source.flags;
	counter->font = source.font;
	counter->color = source.color;
	counter->hSpace = source.hspace;
	if (!source.ibs.empty()) {
		counter->ibs_name = CopyString(source.ibs);
	}
	return counter;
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

bool CompareCounter(
	const CounterSource &source,
	const CounterPanel *compiled,
	std::string *report
) {
	const std::string path = "counters." + source.list + "[" + std::to_string(source.id) + "]";
	return CheckInt(path + ".id", source.id, compiled->ID, report) &&
		   CheckInt(path + ".type", source.type, compiled->type, report) &&
		   CheckInt(path + ".x", source.x, compiled->PosX, report) &&
		   CheckInt(path + ".y", source.y, compiled->PosY, report) &&
		   CheckInt(path + ".size_x", source.size_x, compiled->SizeX, report) &&
		   CheckInt(path + ".size_y", source.size_y, compiled->SizeY, report) &&
		   CheckInt(path + ".anchor", source.anchor, static_cast<int>(compiled->anchor), report) &&
		   CheckInt(path + ".max_len", source.max_len, compiled->MaxLen, report) &&
		   CheckInt(path + ".flags", source.flags, compiled->flags, report) &&
		   CheckInt(path + ".font", source.font, compiled->font, report) &&
		   CheckInt(path + ".color", source.color, compiled->color, report) &&
		   CheckInt(path + ".hspace", source.hspace, compiled->hSpace, report) &&
		   CheckString(path + ".ibs", source.ibs, compiled->ibs_name, report);
}

bool FindCompiledCounter(
	const std::string &list_name,
	int id,
	CounterPanel **counter,
	std::string *error
) {
	CounterPanel *found = nullptr;
	int count = 0;
	iList *list = CounterList(list_name);
	int remaining = list->Size;
	for (auto *candidate = static_cast<CounterPanel *>(list->first);
		candidate != nullptr && remaining > 0;
		candidate = static_cast<CounterPanel *>(candidate->next), --remaining) {
		if (candidate->ID != id) {
			continue;
		}
		found = candidate;
		++count;
	}
	if (count != 1) {
		return Fail(
			error,
			"compiled HUD " + list_name + " counter " + std::to_string(id) + " count is " +
				std::to_string(count)
		);
	}
	*counter = found;
	return true;
}

bool CreateCounters(const std::vector<CounterSource> &sources, std::string *error) {
	if (aScrDisp == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	std::set<std::pair<std::string, int>> keys;
	for (const CounterSource &source : sources) {
		if (!keys.insert({source.list, source.id}).second) {
			return Fail(
				error,
				"counter " + source.list + "[" + std::to_string(source.id) + "] is duplicated"
			);
		}
		CounterList(source.list)->connect(BuildCounter(source));
	}
	g_counters_parity_report = "ok";
	g_source_counters_active = true;
	return true;
}

bool ReplaceCounters(const std::vector<CounterSource> &sources, std::string *error) {
	if (aScrDisp == nullptr || aScrDisp->intCounters == nullptr ||
		aScrDisp->infCounters == nullptr || aScrDisp->invCounters == nullptr ||
		aScrDisp->i_Counters == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const int compiled_count = aScrDisp->intCounters->Size + aScrDisp->infCounters->Size +
							   aScrDisp->invCounters->Size + aScrDisp->i_Counters->Size;
	if (static_cast<int>(sources.size()) != compiled_count) {
		return Fail(
			error,
			"source counter count " + std::to_string(sources.size()) +
				" does not match the compiled count " + std::to_string(compiled_count)
		);
	}
	std::vector<std::unique_ptr<CounterPanel>> built;
	built.reserve(sources.size());
	std::vector<CounterPanel *> targets;
	targets.reserve(sources.size());
	std::set<const CounterPanel *> covered;
	std::set<std::pair<std::string, int>> keys;
	for (const CounterSource &source : sources) {
		if (!keys.insert({source.list, source.id}).second) {
			return Fail(
				error,
				"HUD counter " + source.list + "[" + std::to_string(source.id) + "] is duplicated"
			);
		}
		CounterPanel *counter = nullptr;
		if (!FindCompiledCounter(source.list, source.id, &counter, error)) {
			return false;
		}
		if (counter->ibs != nullptr) {
			return Fail(error, "HUD counters must be replaced before ActInt init");
		}
		if (counter->MaxLen != source.max_len) {
			return Fail(
				error,
				"HUD counter " + std::to_string(source.id) +
					" max_len must match the compiled allocation"
			);
		}
		covered.insert(counter);
		targets.push_back(counter);
		built.emplace_back(BuildCounter(source));
	}

	std::string parity = "ok";
	for (std::size_t index = 0; index < sources.size() && parity == "ok"; ++index) {
		CompareCounter(sources[index], targets[index], &parity);
	}

	using std::swap;
	for (std::size_t index = 0; index < sources.size(); ++index) {
		CounterPanel *counter = targets[index];
		CounterPanel *source = built[index].get();
		swap(counter->ID, source->ID);
		swap(counter->type, source->type);
		swap(counter->PosX, source->PosX);
		swap(counter->PosY, source->PosY);
		swap(counter->anchor, source->anchor);
		swap(counter->MaxLen, source->MaxLen);
		swap(counter->flags, source->flags);
		swap(counter->font, source->font);
		swap(counter->color, source->color);
		swap(counter->hSpace, source->hSpace);
		swap(counter->ibs_name, source->ibs_name);
	}
	built.clear();
	g_counters_parity_report = parity;
	g_source_counters_active = true;
	return true;
}

} // namespace

bool LoadSourceActIntCounters(bool russian, bool low_res, std::string *error) {
	if (aScrDisp == nullptr) {
		return Fail(error, "ActInt dispatcher is not initialized");
	}
	const std::string variant = std::string(low_res ? "low_" : "high_") + (russian ? "ru" : "en");
	const std::string path = LayoutSourceRoot() + "/data/actint/hud_counters/" + variant + ".lua";
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error,
			"cannot parse HUD counter source " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "HUD counter source root is not a table: " + path);
	}
	const auto *records = GetTableArray(document.as_table(std::nothrow), "counters");
	if (records == nullptr || records->empty()) {
		return Fail(error, "HUD counter source has no counters: " + path);
	}
	std::vector<CounterSource> sources;
	sources.reserve(records->size());
	for (std::size_t index = 0; index < records->size(); ++index) {
		const TomlValue &entry = (*records)[index];
		if (!entry.is_table()) {
			return Fail(error, "HUD counter entry is not a table: " + path);
		}
		CounterSource source;
		if (!BuildCounterSource(entry.as_table(std::nothrow), index, &source, error)) {
			return false;
		}
		sources.push_back(std::move(source));
	}
	if (ActIntSourceOnlyMode()) {
		return CreateCounters(sources, error);
	}
	return ReplaceCounters(sources, error);
}

bool SourceActIntCountersActive() {
	return g_source_counters_active;
}

std::string SourceActIntCountersParityReport() {
	return g_counters_parity_report;
}

} // namespace vangers::ui
