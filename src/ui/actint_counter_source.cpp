#include "../legacy/legacy_state.h"
#include "ui/actint_counter_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/actint.h"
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
		return vangers::legacy::act_int_dispatcher()->intCounters;
	}
	if (name == "inf") {
		return vangers::legacy::act_int_dispatcher()->infCounters;
	}
	if (name == "i") {
		return vangers::legacy::act_int_dispatcher()->i_Counters;
	}
	return vangers::legacy::act_int_dispatcher()->invCounters;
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

bool CreateCounters(const std::vector<CounterSource> &sources, std::string *error) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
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

} // namespace

bool LoadSourceActIntCounters(bool russian, bool low_res, std::string *error) {
	if (vangers::legacy::act_int_dispatcher() == nullptr) {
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
	return CreateCounters(sources, error);
}

bool SourceActIntCountersActive() {
	return g_source_counters_active;
}

std::string SourceActIntCountersParityReport() {
	return g_counters_parity_report;
}

} // namespace vangers::ui
