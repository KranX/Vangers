#include "ui/ml_source.h"

#include <toml.hpp>

#include "global.h"

#include "actint/actint.h"
#include "actint/mlstruct.h"
#include "ui/actint_source_mode.h"
#include "ui/embedded_source.h"
#include "ui/layout_source.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <optional>
#include <string_view>
#include <vector>
namespace vangers::ui {
namespace {

bool g_source_ml_active = false;
std::string g_parity_report = "not checked";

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

std::string FormatErrors(const std::vector<toml::error_info> &errors) {
	std::string message;
	for (const toml::error_info &error : errors) {
		message += toml::format_error(error);
	}
	return message;
}

std::optional<std::string> GetString(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_string()) {
		return std::nullopt;
	}
	return value->as_string(std::nothrow);
}

std::optional<std::vector<int>> GetIntegerArray(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_array()) {
		return std::nullopt;
	}
	std::vector<int> result;
	for (const TomlValue &entry : value->as_array(std::nothrow)) {
		if (!entry.is_integer()) {
			return std::nullopt;
		}
		result.push_back(static_cast<int>(entry.as_integer(std::nothrow)));
	}
	return result;
}

const toml::ordered_value::array_type *GetTableArray(const TomlTable &table, std::string_view key) {
	const TomlValue *value = Find(table, key);
	if (value == nullptr || !value->is_array()) {
		return nullptr;
	}
	return &value->as_array(std::nothrow);
}

char *CopyString(std::string_view text) {
	char *copy = new char[text.size() + 1];
	std::memcpy(copy, text.data(), text.size());
	copy[text.size()] = '\0';
	return copy;
}

bool BuildEvent(
	const TomlTable &record,
	std::size_t index,
	aciML_Event *event,
	std::string *error
) {
	const auto startup = GetInteger(record, "startup");
	const auto data = GetInteger(record, "data");
	const auto rnd_value = GetInteger(record, "rnd_value");
	const auto channel = GetInteger(record, "channel");
	const auto priority = GetInteger(record, "priority");
	const auto active_time = GetInteger(record, "active_time");
	const auto flags = GetInteger(record, "flags");
	if (!startup || !data || !rnd_value || !channel || !priority || !active_time || !flags) {
		return Fail(error, "ML event " + std::to_string(index) + " is missing a scalar field");
	}
	event->startupType = *startup;
	event->data = *data;
	event->rndValue = *rnd_value;
	event->ChannelID = *channel;
	event->priority = *priority;
	event->active_time = *active_time;
	event->flags = *flags;

	if (const auto keys = GetIntegerArray(record, "keys")) {
		for (const int key : *keys) {
			event->keys->add_key(key);
		}
	} else {
		return Fail(error, "ML event " + std::to_string(index) + " has invalid keys");
	}

	const auto *commands = GetTableArray(record, "commands");
	if (commands == nullptr) {
		return true;
	}
	for (std::size_t command_index = 0; command_index < commands->size(); ++command_index) {
		const TomlValue &entry = (*commands)[command_index];
		if (!entry.is_table()) {
			return Fail(error, "ML event command is not a table");
		}
		const TomlTable &command_record = entry.as_table(std::nothrow);
		const auto code = GetInteger(command_record, "code");
		const auto data0 = GetInteger(command_record, "data0");
		const auto data1 = GetInteger(command_record, "data1");
		const auto start_time = GetInteger(command_record, "start_time");
		if (!code || !data0 || !data1 || !start_time) {
			return Fail(error, "ML event command is missing a scalar field");
		}
		aciML_EventCommand *command = new aciML_EventCommand;
		command->code = *code;
		command->data0 = *data0;
		command->data1 = *data1;
		command->start_timer = *start_time;
		event->add_command(command);
	}
	return true;
}

bool BuildData(
	const TomlTable &record,
	std::size_t index,
	aciML_DataSet *dataset,
	std::string *error
) {
	const auto id = GetInteger(record, "id");
	const auto channel = GetInteger(record, "channel");
	const auto flags = GetInteger(record, "flags");
	const auto name = GetString(record, "name");
	if (!id || !channel || !flags || !name) {
		return Fail(error, "ML data " + std::to_string(index) + " is missing a scalar field");
	}
	aciML_Data *data = new aciML_Data;
	dataset->add_data(data);
	data->ID = *id;
	data->ChannelID = *channel;
	data->flags = *flags;
	data->name = CopyString(*name);

	const auto *events = GetTableArray(record, "events");
	if (events == nullptr) {
		return true;
	}
	for (std::size_t event_index = 0; event_index < events->size(); ++event_index) {
		const TomlValue &entry = (*events)[event_index];
		if (!entry.is_table()) {
			return Fail(error, "ML event is not a table");
		}
		if (event_index > 100000) {
			return Fail(error, "ML event count is unreasonable");
		}
		aciML_Event *event = new aciML_Event;
		data->add_event(event);
		if (!BuildEvent(entry.as_table(std::nothrow), event_index, event, error)) {
			return false;
		}
	}
	return true;
}

bool BuildItem(
	const TomlTable &record,
	std::size_t index,
	aciML_DataSet *dataset,
	std::string *error
) {
	const auto item = GetInteger(record, "item");
	const auto null_level = GetInteger(record, "null_level");
	const auto frame = GetString(record, "frame");
	if (!item || !null_level || !frame) {
		return Fail(error, "ML item " + std::to_string(index) + " is missing a scalar field");
	}
	aciML_ItemData *entry = new aciML_ItemData;
	dataset->add_item(entry);
	entry->ItemID = *item;
	entry->NullLevel = *null_level;
	entry->frameName = CopyString(*frame);
	return true;
}

bool BuildSequence(
	const TomlTable &record,
	std::size_t index,
	aciML_DataSet *dataset,
	std::string *error
) {
	const auto id = GetInteger(record, "id");
	const auto channel = GetInteger(record, "channel");
	const auto size = GetInteger(record, "size");
	if (!id || !channel || !size || *size < 0 || *size > 10000) {
		return Fail(error, "ML sequence " + std::to_string(index) + " is missing a scalar field");
	}
	aciML_EventSeq *sequence = new aciML_EventSeq;
	dataset->add_seq(sequence);
	sequence->ID = *id;
	sequence->ChannelID = *channel;
	sequence->alloc_mem(*size);

	const auto drop_level = GetIntegerArray(record, "drop_level");
	if (!drop_level || static_cast<int>(drop_level->size()) > AML_MAX_DROP_EVENT) {
		return Fail(error, "ML sequence " + std::to_string(index) + " has invalid drop levels");
	}
	for (std::size_t level = 0; level < drop_level->size(); ++level) {
		sequence->dropLevel[level] = (*drop_level)[level];
	}

	const auto members = GetIntegerArray(record, "members");
	if (!members) {
		return Fail(error, "ML sequence " + std::to_string(index) + " has invalid members");
	}
	for (const int member : *members) {
		sequence->add_id(member);
	}

	const auto ids = GetIntegerArray(record, "ids");
	const auto modes = GetIntegerArray(record, "modes");
	if (!ids || !modes || ids->size() != modes->size() || static_cast<int>(ids->size()) != *size) {
		return Fail(error, "ML sequence " + std::to_string(index) + " has invalid ids/modes");
	}
	for (std::size_t entry = 0; entry < ids->size(); ++entry) {
		sequence->SeqIDs[entry] = (*ids)[entry];
		sequence->SeqModes[entry] = (*modes)[entry];
	}
	return true;
}

bool BuildDataset(
	const TomlTable &record,
	std::size_t index,
	aciML_DataSet *dataset,
	std::string *error
) {
	const auto id = GetInteger(record, "id");
	const auto speech_channel = GetInteger(record, "speech_channel");
	const auto speech_priority = GetIntegerArray(record, "speech_priority");
	if (!id || !speech_channel || !speech_priority ||
		static_cast<int>(speech_priority->size()) != AML_MAX_SPEECH_MODE) {
		return Fail(error, "ML dataset " + std::to_string(index) + " has invalid scalar fields");
	}
	dataset->ID = *id;
	dataset->SpeechChannel = *speech_channel;
	for (std::size_t mode = 0; mode < speech_priority->size(); ++mode) {
		dataset->SpeechPriority[mode] = (*speech_priority)[mode];
	}

	if (const auto *data = GetTableArray(record, "data")) {
		for (std::size_t data_index = 0; data_index < data->size(); ++data_index) {
			const TomlValue &entry = (*data)[data_index];
			if (!entry.is_table()) {
				return Fail(error, "ML data is not a table");
			}
			if (!BuildData(entry.as_table(std::nothrow), data_index, dataset, error)) {
				return false;
			}
		}
	}
	if (const auto *items = GetTableArray(record, "items")) {
		for (std::size_t item_index = 0; item_index < items->size(); ++item_index) {
			const TomlValue &entry = (*items)[item_index];
			if (!entry.is_table()) {
				return Fail(error, "ML item is not a table");
			}
			if (!BuildItem(entry.as_table(std::nothrow), item_index, dataset, error)) {
				return false;
			}
		}
	}
	if (const auto *sequences = GetTableArray(record, "sequences")) {
		for (std::size_t sequence_index = 0; sequence_index < sequences->size(); ++sequence_index) {
			const TomlValue &entry = (*sequences)[sequence_index];
			if (!entry.is_table()) {
				return Fail(error, "ML sequence is not a table");
			}
			if (!BuildSequence(entry.as_table(std::nothrow), sequence_index, dataset, error)) {
				return false;
			}
		}
	}
	return true;
}

template<typename T> T *NextItem(T *item) {
	return static_cast<T *>(item->next);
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
	const char *source,
	const char *compiled,
	std::string *report
) {
	const std::string source_text = source != nullptr ? source : "";
	const std::string compiled_text = compiled != nullptr ? compiled : "";
	if (source_text == compiled_text) {
		return true;
	}
	*report = path + ": source \"" + source_text + "\" != compiled \"" + compiled_text + "\"";
	return false;
}

bool CheckIntArray(
	const std::string &path,
	const int *source,
	const int *compiled,
	int count,
	std::string *report
) {
	for (int index = 0; index < count; ++index) {
		if (!CheckInt(
				path + "[" + std::to_string(index) + "]", source[index], compiled[index], report
			)) {
			return false;
		}
	}
	return true;
}

bool CompareKeys(const std::string &path, aKeyObj *source, aKeyObj *compiled, std::string *report) {
	if (!CheckInt(path + ".size", source->codes->Size, compiled->codes->Size, report)) {
		return false;
	}
	iScanCode *source_key = static_cast<iScanCode *>(source->codes->first);
	iScanCode *compiled_key = static_cast<iScanCode *>(compiled->codes->first);
	for (int index = 0; index < source->codes->Size; ++index) {
		if (!CheckInt(
				path + "[" + std::to_string(index) + "]",
				source_key->code,
				compiled_key->code,
				report
			)) {
			return false;
		}
		source_key = NextItem(source_key);
		compiled_key = NextItem(compiled_key);
	}
	return true;
}

struct CommandExecutionEntry {
	int start_timer;
	int code;
	int data0;
	int data1;
	std::size_t index;
};

std::vector<CommandExecutionEntry> CommandExecutionOrder(aciML_Event *event) {
	std::vector<CommandExecutionEntry> commands;
	commands.reserve(static_cast<std::size_t>(event->commands->Size));
	int remaining = event->commands->Size;
	std::size_t index = 0;
	for (auto *command = static_cast<aciML_EventCommand *>(event->commands->first);
		command != nullptr && remaining > 0;
		command = NextItem(command), --remaining, ++index) {
		commands.push_back(
			{command->start_timer, command->code, command->data0, command->data1, index}
		);
	}
	// aciML_Event::quant walks the list backwards and runs every command whose
	// timer matches the current tick: timer groups execute in ascending order,
	// while commands inside one group run in reverse list order.
	std::stable_sort(
		commands.begin(),
		commands.end(),
		[](const CommandExecutionEntry &left, const CommandExecutionEntry &right) {
			if (left.start_timer != right.start_timer) {
				return left.start_timer < right.start_timer;
			}
			return left.index > right.index;
		}
	);
	return commands;
}

bool CompareCommand(
	const std::string &path,
	const CommandExecutionEntry &source,
	const CommandExecutionEntry &compiled,
	std::string *report
) {
	return CheckInt(path + ".code", source.code, compiled.code, report) &&
		   CheckInt(path + ".data0", source.data0, compiled.data0, report) &&
		   CheckInt(path + ".data1", source.data1, compiled.data1, report) &&
		   CheckInt(path + ".start_time", source.start_timer, compiled.start_timer, report);
}

bool CompareEvent(
	const std::string &path,
	aciML_Event *source,
	aciML_Event *compiled,
	std::string *report
) {
	if (!CheckInt(path + ".startup", source->startupType, compiled->startupType, report) ||
		!CheckInt(path + ".data", source->data, compiled->data, report) ||
		!CheckInt(path + ".rnd_value", source->rndValue, compiled->rndValue, report) ||
		!CheckInt(path + ".channel", source->ChannelID, compiled->ChannelID, report) ||
		!CheckInt(path + ".priority", source->priority, compiled->priority, report) ||
		!CheckInt(path + ".active_time", source->active_time, compiled->active_time, report) ||
		!CheckInt(path + ".flags", source->flags, compiled->flags, report) ||
		!CompareKeys(path + ".keys", source->keys, compiled->keys, report)) {
		return false;
	}
	const std::vector<CommandExecutionEntry> source_commands = CommandExecutionOrder(source);
	const std::vector<CommandExecutionEntry> compiled_commands = CommandExecutionOrder(compiled);
	if (!CheckInt(
			path + ".commands.size",
			static_cast<int>(source_commands.size()),
			static_cast<int>(compiled_commands.size()),
			report
		)) {
		return false;
	}
	for (std::size_t index = 0; index < source_commands.size(); ++index) {
		if (!CompareCommand(
				path + ".commands[" + std::to_string(index) + "]",
				source_commands[index],
				compiled_commands[index],
				report
			)) {
			return false;
		}
	}
	return true;
}

bool CompareData(
	const std::string &path,
	aciML_Data *source,
	aciML_Data *compiled,
	std::string *report
) {
	if (!CheckInt(path + ".id", source->ID, compiled->ID, report) ||
		!CheckInt(path + ".channel", source->ChannelID, compiled->ChannelID, report) ||
		!CheckInt(path + ".flags", source->flags, compiled->flags, report) ||
		!CheckString(path + ".name", source->name, compiled->name, report)) {
		return false;
	}
	if (!CheckInt(
			path + ".events.size", source->event_list->Size, compiled->event_list->Size, report
		)) {
		return false;
	}
	aciML_Event *source_event = static_cast<aciML_Event *>(source->event_list->first);
	aciML_Event *compiled_event = static_cast<aciML_Event *>(compiled->event_list->first);
	for (int index = 0; index < source->event_list->Size; ++index) {
		if (!CompareEvent(
				path + ".events[" + std::to_string(index) + "]",
				source_event,
				compiled_event,
				report
			)) {
			return false;
		}
		source_event = NextItem(source_event);
		compiled_event = NextItem(compiled_event);
	}
	return true;
}

bool CompareItem(
	const std::string &path,
	aciML_ItemData *source,
	aciML_ItemData *compiled,
	std::string *report
) {
	return CheckInt(path + ".item", source->ItemID, compiled->ItemID, report) &&
		   CheckInt(path + ".null_level", source->NullLevel, compiled->NullLevel, report) &&
		   CheckString(path + ".frame", source->frameName, compiled->frameName, report);
}

bool CompareSequence(
	const std::string &path,
	aciML_EventSeq *source,
	aciML_EventSeq *compiled,
	std::string *report
) {
	if (!CheckInt(path + ".id", source->ID, compiled->ID, report) ||
		!CheckInt(path + ".channel", source->ChannelID, compiled->ChannelID, report) ||
		!CheckInt(path + ".size", source->size, compiled->size, report) ||
		!CheckIntArray(
			path + ".drop_level", source->dropLevel, compiled->dropLevel, AML_MAX_DROP_EVENT, report
		) ||
		!CompareKeys(path + ".members", source->listID, compiled->listID, report) ||
		!CheckIntArray(path + ".ids", source->SeqIDs, compiled->SeqIDs, source->size, report) ||
		!CheckIntArray(
			path + ".modes", source->SeqModes, compiled->SeqModes, source->size, report
		)) {
		return false;
	}
	return true;
}

bool CompareDataset(
	const std::string &path,
	aciML_DataSet *source,
	aciML_DataSet *compiled,
	std::string *report
) {
	if (!CheckInt(path + ".id", source->ID, compiled->ID, report) ||
		!CheckInt(
			path + ".speech_channel", source->SpeechChannel, compiled->SpeechChannel, report
		) ||
		!CheckIntArray(
			path + ".speech_priority",
			source->SpeechPriority,
			compiled->SpeechPriority,
			AML_MAX_SPEECH_MODE,
			report
		)) {
		return false;
	}
	if (!CheckInt(path + ".data.size", source->ml_data->Size, compiled->ml_data->Size, report)) {
		return false;
	}
	aciML_Data *source_data = static_cast<aciML_Data *>(source->ml_data->first);
	aciML_Data *compiled_data = static_cast<aciML_Data *>(compiled->ml_data->first);
	for (int index = 0; index < source->ml_data->Size; ++index) {
		if (!CompareData(
				path + ".data[" + std::to_string(index) + "]", source_data, compiled_data, report
			)) {
			return false;
		}
		source_data = NextItem(source_data);
		compiled_data = NextItem(compiled_data);
	}

	if (!CheckInt(path + ".items.size", source->items->Size, compiled->items->Size, report)) {
		return false;
	}
	aciML_ItemData *source_item = static_cast<aciML_ItemData *>(source->items->first);
	aciML_ItemData *compiled_item = static_cast<aciML_ItemData *>(compiled->items->first);
	for (int index = 0; index < source->items->Size; ++index) {
		if (!CompareItem(
				path + ".items[" + std::to_string(index) + "]", source_item, compiled_item, report
			)) {
			return false;
		}
		source_item = NextItem(source_item);
		compiled_item = NextItem(compiled_item);
	}

	if (!CheckInt(
			path + ".sequences.size", source->seq_list->Size, compiled->seq_list->Size, report
		)) {
		return false;
	}
	aciML_EventSeq *source_sequence = static_cast<aciML_EventSeq *>(source->seq_list->first);
	aciML_EventSeq *compiled_sequence = static_cast<aciML_EventSeq *>(compiled->seq_list->first);
	for (int index = 0; index < source->seq_list->Size; ++index) {
		if (!CompareSequence(
				path + ".sequences[" + std::to_string(index) + "]",
				source_sequence,
				compiled_sequence,
				report
			)) {
			return false;
		}
		source_sequence = NextItem(source_sequence);
		compiled_sequence = NextItem(compiled_sequence);
	}
	return true;
}

std::string
CompareDatasets(const std::vector<aciML_DataSet *> &source, int startup_time, int shutdown_time) {
	std::string report;
	if (aciML_D == nullptr || aciML_D->ml_data_sets == nullptr) {
		return "compiled datasets unavailable";
	}
	if (!CheckInt("startup_time", startup_time, aciML_D->startup_timer, &report) ||
		!CheckInt("shutdown_time", shutdown_time, aciML_D->shutdown_timer, &report) ||
		!CheckInt(
			"datasets", static_cast<int>(source.size()), aciML_D->ml_data_sets->Size, &report
		)) {
		return report;
	}
	aciML_DataSet *compiled = static_cast<aciML_DataSet *>(aciML_D->ml_data_sets->first);
	for (std::size_t index = 0; index < source.size(); ++index) {
		if (!CompareDataset(
				"datasets[" + std::to_string(index) + "]", source[index], compiled, &report
			)) {
			return report;
		}
		compiled = NextItem(compiled);
	}
	return "ok";
}

bool ReplaceDatasets(const TomlTable &root, std::string *error) {
	const auto *records = GetTableArray(root, "datasets");
	if (records == nullptr) {
		return Fail(error, "ML source has no datasets array");
	}
	const auto startup_time = GetInteger(root, "startup_time");
	const auto shutdown_time = GetInteger(root, "shutdown_time");
	if (!startup_time || !shutdown_time) {
		return Fail(error, "ML source is missing startup/shutdown time");
	}

	std::vector<aciML_DataSet *> datasets;
	datasets.reserve(records->size());
	for (std::size_t index = 0; index < records->size(); ++index) {
		const TomlValue &entry = (*records)[index];
		if (!entry.is_table()) {
			for (aciML_DataSet *dataset : datasets) {
				delete dataset;
			}
			return Fail(error, "ML dataset is not a table");
		}
		aciML_DataSet *dataset = new aciML_DataSet;
		datasets.push_back(dataset);
		if (!BuildDataset(entry.as_table(std::nothrow), index, dataset, error)) {
			for (aciML_DataSet *created : datasets) {
				delete created;
			}
			return false;
		}
	}

	// Parsing succeeded; replace the compiled datasets as one step so a bad
	// source file leaves the native fallback in place.
	if (aciML_D == nullptr || aciML_D->ml_data_sets == nullptr) {
		for (aciML_DataSet *dataset : datasets) {
			delete dataset;
		}
		return Fail(error, "ActInt ML dispatcher is not initialized");
	}
	if (ActIntSourceOnlyMode()) {
		g_parity_report = "ok";
	} else {
		g_parity_report = CompareDatasets(datasets, *startup_time, *shutdown_time);
	}
	while (aciML_D->ml_data_sets->last != nullptr) {
		auto *old = static_cast<aciML_DataSet *>(aciML_D->ml_data_sets->last);
		aciML_D->ml_data_sets->dconnect(old);
		delete old;
	}
	aciML_D->startup_timer = *startup_time;
	aciML_D->shutdown_timer = *shutdown_time;
	for (aciML_DataSet *dataset : datasets) {
		aciML_D->add_data_set(dataset);
	}
	g_source_ml_active = true;
	return true;
}

} // namespace

bool LoadSourceMlDatasets(std::string *error) {
	if (aciML_D == nullptr) {
		return Fail(error, "ActInt ML dispatcher is not initialized");
	}
	const std::string path = LayoutSourceRoot() + "/data/ml/escaves.lua";
	std::string toml_text;
	if (!ReadEmbeddedTomlSource(path, &toml_text, error)) {
		return false;
	}
	auto parsed = toml::try_parse_str<toml::ordered_type_config>(toml_text);
	if (parsed.is_err()) {
		return Fail(
			error, "cannot parse ML source " + path + ": " + FormatErrors(parsed.unwrap_err())
		);
	}
	const TomlValue document = parsed.unwrap();
	if (!document.is_table()) {
		return Fail(error, "ML source root is not a table: " + path);
	}
	return ReplaceDatasets(document.as_table(std::nothrow), error);
}

bool SourceMlDatasetsActive() {
	return g_source_ml_active;
}

std::string SourceMlParityReport() {
	return g_parity_report;
}

} // namespace vangers::ui
