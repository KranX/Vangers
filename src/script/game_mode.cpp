#include "game_mode.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <set>

namespace vangers::script {

namespace {

constexpr std::size_t kMaxModeNameBytes = 64;
constexpr std::size_t kMaxFieldNameBytes = 64;
constexpr std::size_t kMaxTextBytes = 256;
constexpr std::size_t kMaxFields = 64;
constexpr std::size_t kMaxCheckpoints = 256;
constexpr std::size_t kMaxStages = 64;
constexpr std::size_t kMaxAuthorityRules = 16;
// Schema 2 mode limits from appendix B.2.
constexpr std::size_t kMaxSchemaSlots = 32;
constexpr std::size_t kMaxSchemaAccessRules = 32;
// Bounded so the reserved config field name
// "authority.<role>.<operation>" stays under the 64-byte wire limit.
constexpr std::size_t kMaxAuthorityRoleBytes = 32;
constexpr int kMaxCoordinate = 1'000'000;
constexpr int kMaxSpawnRadius = 1'000'000;
constexpr std::uint16_t kMaxVersion = 0xffff;

constexpr std::uint64_t kFnvOffset = 0xcbf29ce484222325ull;
constexpr std::uint64_t kFnvPrime = 0x100000001b3ull;

void HashBytes(std::uint64_t *hash, const void *data, std::size_t size) {
	const auto *bytes = static_cast<const std::uint8_t *>(data);
	for (std::size_t i = 0; i < size; ++i) {
		*hash ^= static_cast<std::uint64_t>(bytes[i]);
		*hash *= kFnvPrime;
	}
}

void HashU8(std::uint64_t *hash, std::uint8_t value) {
	HashBytes(hash, &value, 1);
}

void HashU16(std::uint64_t *hash, std::uint16_t value) {
	const std::uint8_t bytes[2] = {
		static_cast<std::uint8_t>(value & 0xff),
		static_cast<std::uint8_t>((value >> 8) & 0xff),
	};
	HashBytes(hash, bytes, sizeof(bytes));
}

void HashU64(std::uint64_t *hash, std::uint64_t value) {
	std::uint8_t bytes[8];
	for (int i = 0; i < 8; ++i) {
		bytes[i] = static_cast<std::uint8_t>((value >> (i * 8)) & 0xff);
	}
	HashBytes(hash, bytes, sizeof(bytes));
}

void HashString(std::uint64_t *hash, const std::string &value) {
	HashU16(hash, static_cast<std::uint16_t>(value.size()));
	HashBytes(hash, value.data(), value.size());
}

bool IsSafeIdentifier(std::string_view text) {
	if (text.empty() || text.size() > kMaxFieldNameBytes) {
		return false;
	}
	for (unsigned char character : text) {
		if (!std::isalnum(character) && character != '_') {
			return false;
		}
	}
	return true;
}

bool IsSafeModeName(std::string_view text) {
	if (text.empty() || text.size() > kMaxModeNameBytes) {
		return false;
	}
	const std::size_t colon = text.find(':');
	if (colon == std::string_view::npos || colon == 0 || colon + 1 >= text.size()) {
		return false;
	}
	const std::string_view namespace_part = text.substr(0, colon);
	const std::string_view leaf = text.substr(colon + 1);
	if (!IsSafeIdentifier(namespace_part) || leaf.empty()) {
		return false;
	}
	for (unsigned char character : leaf) {
		if (!std::isalnum(character) && character != '_' && character != '-' &&
			character != '.') {
			return false;
		}
	}
	return true;
}

bool IsSafeModel(std::string_view text) {
	if (text.empty() || text.size() > 64) {
		return false;
	}
	for (unsigned char character : text) {
		if (!std::isalnum(character) && character != '_' && character != '-') {
			return false;
		}
	}
	return true;
}

bool IsValidAuthority(GameModeAuthority authority) {
	return authority == GameModeAuthority::Self || authority == GameModeAuthority::Host ||
		   authority == GameModeAuthority::Shared;
}

bool ValidateCheckpoints(
	const std::vector<GameModeCheckpoint> &checkpoints,
	const std::vector<GameModeTransition> &transitions,
	std::string *error
) {
	if (checkpoints.size() > kMaxCheckpoints) {
		if (error != nullptr) {
			*error = "game mode declares too many checkpoints";
		}
		return false;
	}
	std::set<int> indices;
	for (const GameModeCheckpoint &checkpoint : checkpoints) {
		if (checkpoint.index < 0 ||
			static_cast<std::size_t>(checkpoint.index) >= kMaxCheckpoints) {
			if (error != nullptr) {
				*error = "checkpoint index is out of range";
			}
			return false;
		}
		if (!indices.insert(checkpoint.index).second) {
			if (error != nullptr) {
				*error = "duplicate checkpoint index";
			}
			return false;
		}
		if (checkpoint.x < -kMaxCoordinate || checkpoint.x > kMaxCoordinate ||
			checkpoint.y < -kMaxCoordinate || checkpoint.y > kMaxCoordinate) {
			if (error != nullptr) {
				*error = "checkpoint position is out of range";
			}
			return false;
		}
		if (checkpoint.next < -1 ||
			checkpoint.next >= static_cast<int>(kMaxCheckpoints)) {
			if (error != nullptr) {
				*error = "checkpoint next index is out of range";
			}
			return false;
		}
	}
	if (checkpoints.empty()) {
		return true;
	}
	if (indices.count(0) == 0) {
		if (error != nullptr) {
			*error = "checkpoint chain must start at index 0";
		}
		return false;
	}

	if (!transitions.empty()) {
		if (transitions.size() > kMaxCheckpoints) {
			if (error != nullptr) {
				*error = "game mode declares too many transitions";
			}
			return false;
		}
		std::vector<int> next(kMaxCheckpoints, -2);
		for (const GameModeTransition &transition : transitions) {
			if (transition.from < 0 ||
				static_cast<std::size_t>(transition.from) >= kMaxCheckpoints ||
				indices.count(transition.from) == 0) {
				if (error != nullptr) {
					*error = "transition source is not a declared checkpoint";
				}
				return false;
			}
			if (transition.to < -1 ||
				transition.to >= static_cast<int>(kMaxCheckpoints)) {
				if (error != nullptr) {
					*error = "transition target is out of range";
				}
				return false;
			}
			if (transition.to != -1 && indices.count(transition.to) == 0) {
				if (error != nullptr) {
					*error = "transition target is not a declared checkpoint";
				}
				return false;
			}
			int &slot = next[static_cast<std::size_t>(transition.from)];
			if (slot != -2) {
				if (error != nullptr) {
					*error = "duplicate transition source";
				}
				return false;
			}
			slot = transition.to;
		}
		for (int index : indices) {
			if (next[static_cast<std::size_t>(index)] == -2) {
				if (error != nullptr) {
					*error = "checkpoint is missing a transition";
				}
				return false;
			}
		}
		// Every checkpoint has one outgoing edge; reject cycles in any
		// component, including routes unreachable from checkpoint 0.
		for (int start : indices) {
			std::set<int> seen;
			int current = start;
			while (current != -1) {
				if (!seen.insert(current).second) {
					if (error != nullptr) {
						*error = "checkpoint transitions contain a cycle";
					}
					return false;
				}
				current = next[static_cast<std::size_t>(current)];
			}
		}
		return true;
	}

	std::set<int> visited;
	int current = 0;
	while (current != -1) {
		if (!visited.insert(current).second) {
			if (error != nullptr) {
				*error = "checkpoint chain contains a cycle";
			}
			return false;
		}
		const auto found = std::find_if(
			checkpoints.begin(),
			checkpoints.end(),
			[current](const GameModeCheckpoint &checkpoint) {
				return checkpoint.index == current;
			}
		);
		if (found == checkpoints.end()) {
			if (error != nullptr) {
				*error = "checkpoint chain references a missing index";
			}
			return false;
		}
		current = found->next;
	}
	if (visited.size() != checkpoints.size()) {
		if (error != nullptr) {
			*error = "checkpoint chain does not visit every checkpoint";
		}
		return false;
	}
	return true;
}

bool ValidateStages(const GameModeDefinition &mode, std::string *error) {
	if (mode.stages.empty()) {
		return true;
	}
	if (!mode.checkpoints.empty() || !mode.transitions.empty()) {
		if (error != nullptr) {
			*error = "game mode cannot mix top-level checkpoints with stages";
		}
		return false;
	}
	if (mode.stages.size() > kMaxStages) {
		if (error != nullptr) {
			*error = "game mode declares too many stages";
		}
		return false;
	}
	const GameModeStage *start_stage = GameModeStartStage(mode);
	std::set<std::string> names;
	for (const GameModeStage &stage : mode.stages) {
		if (!IsSafeIdentifier(stage.name) || stage.name.size() > 32) {
			if (error != nullptr) {
				*error = "game mode stage name must be a safe identifier";
			}
			return false;
		}
		if (!names.insert(stage.name).second) {
			if (error != nullptr) {
				*error = "duplicate game mode stage name: " + stage.name;
			}
			return false;
		}
		if (stage.world < 0 || stage.world > 65535) {
			if (error != nullptr) {
				*error = "game mode stage world is out of range";
			}
			return false;
		}
		if (!ValidateCheckpoints(stage.checkpoints, stage.transitions, error)) {
			return false;
		}
	}
	if (!mode.start_stage.empty() && start_stage == nullptr) {
		if (error != nullptr) {
			*error = "game mode start_stage is not a declared stage";
		}
		return false;
	}
	std::set<std::string> transition_sources;
	for (const GameModeStageTransition &transition : mode.stage_transitions) {
		if (!IsSafeIdentifier(transition.from) || !IsSafeIdentifier(transition.to) ||
			transition.on != "route_complete") {
			if (error != nullptr) {
				*error = "game mode stage transition is invalid";
			}
			return false;
		}
		if (FindGameModeStage(mode, transition.from) == nullptr ||
			FindGameModeStage(mode, transition.to) == nullptr) {
			if (error != nullptr) {
				*error = "game mode stage transition references an unknown stage";
			}
			return false;
		}
		if (!transition_sources.insert(transition.from).second) {
			if (error != nullptr) {
				*error = "duplicate game mode stage transition source";
			}
			return false;
		}
	}
	std::set<std::string> visited;
	const GameModeStage *stage = start_stage;
	while (stage != nullptr) {
		if (!visited.insert(stage->name).second) {
			if (error != nullptr) {
				*error = "game mode stage transitions contain a cycle";
			}
			return false;
		}
		const GameModeStageTransition *transition = nullptr;
		for (const GameModeStageTransition &candidate : mode.stage_transitions) {
			if (candidate.from == stage->name) {
				transition = &candidate;
				break;
			}
		}
		stage = transition != nullptr ? FindGameModeStage(mode, transition->to) : nullptr;
	}
	return true;
}

} // namespace

const char *GameModeFieldTypeName(GameModeFieldType type) {
	switch (type) {
	case GameModeFieldType::Int:
		return "int";
	case GameModeFieldType::Bool:
		return "bool";
	case GameModeFieldType::Text:
		return "text";
	}
	return "int";
}

bool ParseGameModeFieldType(std::string_view text, GameModeFieldType *type) {
	if (type == nullptr) {
		return false;
	}
	if (text == "int") {
		*type = GameModeFieldType::Int;
		return true;
	}
	if (text == "bool") {
		*type = GameModeFieldType::Bool;
		return true;
	}
	if (text == "text") {
		*type = GameModeFieldType::Text;
		return true;
	}
	return false;
}

const char *GameModeAuthorityName(GameModeAuthority authority) {
	switch (authority) {
	case GameModeAuthority::Self:
		return "self";
	case GameModeAuthority::Host:
		return "host";
	case GameModeAuthority::Shared:
		return "shared";
	}
	return "self";
}

bool ParseGameModeAuthority(std::string_view text, GameModeAuthority *authority) {
	if (authority == nullptr) {
		return false;
	}
	if (text == "self") {
		*authority = GameModeAuthority::Self;
		return true;
	}
	if (text == "host") {
		*authority = GameModeAuthority::Host;
		return true;
	}
	if (text == "shared") {
		*authority = GameModeAuthority::Shared;
		return true;
	}
	return false;
}

bool ValidateGameMode(const GameModeDefinition &mode, std::string *error) {
	if (!IsSafeModeName(mode.name)) {
		if (error != nullptr) {
			*error = "game mode name must be a safe <namespace>:<name>";
		}
		return false;
	}
	if (mode.title.size() > 64 || mode.title.find('\0') != std::string::npos) {
		if (error != nullptr) {
			*error = "game mode title must be 0..64 bytes without NUL";
		}
		return false;
	}
	if (mode.version == 0 || mode.version > kMaxVersion) {
		if (error != nullptr) {
			*error = "game mode version is out of range";
		}
		return false;
	}
	if (!mode.compatibility.legacy_base.empty() &&
		!IsSafeIdentifier(mode.compatibility.legacy_base)) {
		if (error != nullptr) {
			*error = "game mode legacy_base must be a safe identifier";
		}
		return false;
	}
	if (mode.kind != "checkpoint_race" && mode.kind != "timed_race" &&
		mode.kind != "scripted") {
		if (error != nullptr) {
			*error = "unsupported game mode kind: " + mode.kind;
		}
		return false;
	}
	const bool timed_race = mode.kind == "timed_race";
	const bool scripted = mode.kind == "scripted";
	if (!IsSafeIdentifier(mode.checkpoint_role) ||
		!IsSafeIdentifier(mode.progress_role) ||
		!IsSafeIdentifier(mode.progress_field) ||
		!IsSafeIdentifier(mode.role_field) ||
		!IsSafeIdentifier(mode.timer_role) ||
		!IsSafeIdentifier(mode.timer_field)) {
		if (error != nullptr) {
			*error = "game mode entity roles, progress field and role field must be safe identifiers";
		}
		return false;
	}
	if (!IsValidAuthority(mode.authority)) {
		if (error != nullptr) {
			*error = "game mode authority is out of range";
		}
		return false;
	}
	if (mode.authority_rules.size() > kMaxAuthorityRules) {
		if (error != nullptr) {
			*error = "game mode declares too many authority rules";
		}
		return false;
	}
	std::set<std::string> authority_roles;
	for (const GameModeAuthorityRule &rule : mode.authority_rules) {
		if (!IsSafeIdentifier(rule.role) || rule.role.size() > kMaxAuthorityRoleBytes) {
			if (error != nullptr) {
				*error = "game mode authority rule role must be a safe identifier";
			}
			return false;
		}
		if (!authority_roles.insert(rule.role).second) {
			if (error != nullptr) {
				*error = "duplicate game mode authority rule role: " + rule.role;
			}
			return false;
		}
		if (!IsValidAuthority(rule.create) || !IsValidAuthority(rule.update) ||
			!IsValidAuthority(rule.remove)) {
			if (error != nullptr) {
				*error = "game mode authority rule is out of range";
			}
			return false;
		}
	}
	if (mode.object_slots.size() > kMaxSchemaSlots) {
		if (error != nullptr) {
			*error = "game mode declares too many object slots";
		}
		return false;
	}
	if (mode.access_rules.size() > kMaxSchemaAccessRules) {
		if (error != nullptr) {
			*error = "game mode declares too many access rules";
		}
		return false;
	}
	std::set<std::string> slot_names;
	for (const GameModeObjectSlot &slot : mode.object_slots) {
		if (!IsSafeIdentifier(slot.slot)) {
			if (error != nullptr) {
				*error = "game mode object slot name must be a safe identifier";
			}
			return false;
		}
		if (!slot_names.insert(slot.slot).second) {
			if (error != nullptr) {
				*error = "duplicate game mode object slot: " + slot.slot;
			}
			return false;
		}
		if (slot.object_type.empty() || slot.object_type.size() > 96 ||
			slot.object_type.find('\0') != std::string::npos ||
			slot.object_type.find(' ') != std::string::npos) {
			if (error != nullptr) {
				*error = "game mode object slot type must be a safe type name";
			}
			return false;
		}
	}
	std::set<std::string> access_slots;
	for (const GameModeAccessRule &rule : mode.access_rules) {
		if (!access_slots.insert(rule.slot).second) {
			if (error != nullptr) {
				*error = "duplicate game mode access rule: " + rule.slot;
			}
			return false;
		}
		if (slot_names.find(rule.slot) == slot_names.end()) {
			if (error != nullptr) {
				*error = "game mode access rule references an unknown slot";
			}
			return false;
		}
		if (!IsValidAuthority(rule.create) || !IsValidAuthority(rule.update) ||
			!IsValidAuthority(rule.remove)) {
			if (error != nullptr) {
				*error = "game mode access rule is out of range";
			}
			return false;
		}
	}
	if (timed_race) {
		if (mode.win_condition != "time_expired") {
			if (error != nullptr) {
				*error = "timed_race win condition must be time_expired";
			}
			return false;
		}
		if (mode.time_limit_seconds < 1 || mode.time_limit_seconds > 86400) {
			if (error != nullptr) {
				*error = "timed_race time limit is out of range";
			}
			return false;
		}
		if (mode.timer_type.empty() || mode.timer_type.size() > 96 ||
			mode.timer_type.find('\0') != std::string::npos ||
			mode.timer_type.find(' ') != std::string::npos) {
			if (error != nullptr) {
				*error = "timed_race needs a safe timer type";
			}
			return false;
		}
		if (mode.checkpoint_type.empty()) {
			if (error != nullptr) {
				*error = "timed_race needs a progress entity type";
			}
			return false;
		}
	} else if (scripted) {
		if (mode.win_condition != "scripted") {
			if (error != nullptr) {
				*error = "scripted win condition must be scripted";
			}
			return false;
		}
		if (mode.time_limit_seconds != 0 || !mode.timer_type.empty()) {
			if (error != nullptr) {
				*error = "timer fields are only valid for timed_race";
			}
			return false;
		}
	} else {
		if (mode.win_condition != "chain_complete") {
			if (error != nullptr) {
				*error = "unsupported game mode win condition: " + mode.win_condition;
			}
			return false;
		}
		if (mode.time_limit_seconds != 0 || !mode.timer_type.empty()) {
			if (error != nullptr) {
				*error = "timer fields are only valid for timed_race";
			}
			return false;
		}
	}
	if (mode.pass_radius < 1 || mode.pass_radius > 512) {
		if (error != nullptr) {
			*error = "game mode pass radius is out of range";
		}
		return false;
	}
	if (!mode.presentation.checkpoint_model.empty() &&
		!IsSafeModel(mode.presentation.checkpoint_model)) {
		if (error != nullptr) {
			*error = "game mode checkpoint model must be a safe model name";
		}
		return false;
	}
	if (mode.checkpoint_type.size() > 96 ||
		mode.checkpoint_type.find('\0') != std::string::npos ||
		mode.checkpoint_type.find(' ') != std::string::npos) {
		if (error != nullptr) {
			*error = "game mode checkpoint type must be a safe type name";
		}
		return false;
	}
	bool has_checkpoints = !mode.checkpoints.empty();
	for (const GameModeStage &stage : mode.stages) {
		if (!stage.checkpoints.empty()) {
			has_checkpoints = true;
			break;
		}
	}
	if (has_checkpoints && mode.checkpoint_type.empty()) {
		if (error != nullptr) {
			*error = "game mode with checkpoints needs a checkpoint type";
		}
		return false;
	}
	if (mode.presentation.label_prefix.size() > 32 ||
		mode.presentation.label_prefix.find('\0') != std::string::npos) {
		if (error != nullptr) {
			*error = "game mode label prefix is too long";
		}
		return false;
	}
	if (mode.presentation.start_message.size() > 256 ||
		mode.presentation.start_message.find('\0') != std::string::npos) {
		if (error != nullptr) {
			*error = "game mode start message is too long";
		}
		return false;
	}
	if (mode.presentation.pass_effect.sound != "success" &&
		mode.presentation.pass_effect.sound != "none") {
		if (error != nullptr) {
			*error = "game mode pass effect sound must be success or none";
		}
		return false;
	}
	if (mode.presentation.pass_effect.light_radius < 0 ||
		mode.presentation.pass_effect.light_radius > 2048) {
		if (error != nullptr) {
			*error = "game mode pass effect light radius is out of range";
		}
		return false;
	}
	if (mode.presentation.pass_effect.light_intensity < 0 ||
		mode.presentation.pass_effect.light_intensity > 255) {
		if (error != nullptr) {
			*error = "game mode pass effect light intensity is out of range";
		}
		return false;
	}
	if (mode.presentation.pass_effect.deform_count < 0 ||
		mode.presentation.pass_effect.deform_count > 64) {
		if (error != nullptr) {
			*error = "game mode pass effect deform count is out of range";
		}
		return false;
	}
	if (mode.presentation.pass_effect.deform_radius < 0 ||
		mode.presentation.pass_effect.deform_radius > 2048) {
		if (error != nullptr) {
			*error = "game mode pass effect deform radius is out of range";
		}
		return false;
	}
	if (mode.presentation.finish.message.size() > 256 ||
		mode.presentation.finish.message.find('\0') != std::string::npos) {
		if (error != nullptr) {
			*error = "game mode finish message is too long";
		}
		return false;
	}
	if (mode.presentation.finish.action != "network_end" &&
		mode.presentation.finish.action != "stay") {
		if (error != nullptr) {
			*error = "game mode finish action must be network_end or stay";
		}
		return false;
	}
	if (mode.presentation.checkpoint_scale_percent < 10 ||
		mode.presentation.checkpoint_scale_percent > 1000) {
		if (error != nullptr) {
			*error = "game mode checkpoint scale is out of range";
		}
		return false;
	}
	if (mode.spawn_radius < 0 || mode.spawn_radius > kMaxSpawnRadius) {
		if (error != nullptr) {
			*error = "game mode spawn radius is out of range";
		}
		return false;
	}
	if (mode.spawn_ring_slots < 1 || mode.spawn_ring_slots > 64) {
		if (error != nullptr) {
			*error = "game mode spawn ring slots are out of range";
		}
		return false;
	}
	if (mode.fields.size() > kMaxFields) {
		if (error != nullptr) {
			*error = "game mode declares too many fields";
		}
		return false;
	}
	// The typed game config caps all fields at 64. Reserve the schema hash, the
	// two authority defaults and three fields per authority rule.
	if (mode.fields.size() + 3 + mode.authority_rules.size() * 3 > kMaxFields) {
		if (error != nullptr) {
			*error = "game mode fields and authority rules exceed the game config limit";
		}
		return false;
	}
	std::set<std::string> names;
	for (const GameModeField &field : mode.fields) {
		if (!IsSafeIdentifier(field.name)) {
			if (error != nullptr) {
				*error = "game mode field name must be a safe identifier";
			}
			return false;
		}
		if (field.name == "mode_schema_hash" || field.name == "authority") {
			if (error != nullptr) {
				*error = "game mode field name is reserved";
			}
			return false;
		}
		if (!names.insert(field.name).second) {
			if (error != nullptr) {
				*error = "duplicate game mode field name: " + field.name;
			}
			return false;
		}
		if (field.type == GameModeFieldType::Bool &&
			field.int_value != 0 && field.int_value != 1) {
			if (error != nullptr) {
				*error = "boolean game mode field must be 0 or 1";
			}
			return false;
		}
		if (field.type == GameModeFieldType::Int && field.min_value > field.max_value) {
			if (error != nullptr) {
				*error = "game mode integer field range is inverted";
			}
			return false;
		}
		if (field.type == GameModeFieldType::Text &&
			(field.max_text_bytes < 1 || field.max_text_bytes > kMaxTextBytes)) {
			if (error != nullptr) {
				*error = "game mode text field limit is out of range";
			}
			return false;
		}
		if (field.text_value.size() > kMaxTextBytes ||
			field.text_value.find('\0') != std::string::npos) {
			if (error != nullptr) {
				*error = "game mode text field is too long";
			}
			return false;
		}
	}
	if (scripted) {
		// A scripted mode owns its rules and may ship no checkpoints at all.
		// Its host-side Lua module is validated when it registers and when the
		// relay validates the entities it creates.
		return true;
	}
	if (mode.stages.empty()) {
		if (!mode.start_stage.empty() || !mode.stage_transitions.empty()) {
			if (error != nullptr) {
				*error = "stage fields require declared stages";
			}
			return false;
		}
		return ValidateCheckpoints(mode.checkpoints, mode.transitions, error);
	}
	return ValidateStages(mode, error);
}

int GameModeNextCheckpoint(const GameModeStage &stage, int checkpoint_index) {
	if (!stage.transitions.empty()) {
		for (const GameModeTransition &transition : stage.transitions) {
			if (transition.from == checkpoint_index) {
				return transition.to;
			}
		}
		return -1;
	}
	for (const GameModeCheckpoint &checkpoint : stage.checkpoints) {
		if (checkpoint.index == checkpoint_index) {
			return checkpoint.next;
		}
	}
	return -1;
}

std::vector<int> GameModeCheckpointOrder(const GameModeStage &stage) {
	std::vector<int> order;
	if (stage.checkpoints.empty()) {
		return order;
	}
	std::set<int> visited;
	int current = 0;
	while (current != -1) {
		if (!visited.insert(current).second) {
			break;
		}
		const auto found = std::find_if(
			stage.checkpoints.begin(),
			stage.checkpoints.end(),
			[current](const GameModeCheckpoint &checkpoint) {
				return checkpoint.index == current;
			}
		);
		if (found == stage.checkpoints.end()) {
			break;
		}
		order.push_back(current);
		current = GameModeNextCheckpoint(stage, current);
	}
	if (stage.transitions.empty()) {
		// Keep malformed or disconnected legacy chains visible instead of
		// silently dropping their rows.
		for (const GameModeCheckpoint &checkpoint : stage.checkpoints) {
			if (visited.count(checkpoint.index) == 0) {
				order.push_back(checkpoint.index);
			}
		}
	}
	return order;
}

int GameModeNextCheckpoint(const GameModeDefinition &mode, int checkpoint_index) {
	return GameModeNextCheckpoint(GameModeFlatStage(mode, -1), checkpoint_index);
}

std::vector<int> GameModeCheckpointOrder(const GameModeDefinition &mode) {
	return GameModeCheckpointOrder(GameModeFlatStage(mode, -1));
}

GameModeStage GameModeFlatStage(const GameModeDefinition &mode, int context_world) {
	GameModeStage stage;
	stage.world = context_world;
	stage.checkpoints = mode.checkpoints;
	stage.transitions = mode.transitions;
	return stage;
}

const GameModeStage *FindGameModeStage(
	const GameModeDefinition &mode,
	std::string_view name
) {
	for (const GameModeStage &stage : mode.stages) {
		if (stage.name == name) {
			return &stage;
		}
	}
	return nullptr;
}

const GameModeStage *GameModeStartStage(const GameModeDefinition &mode) {
	if (mode.stages.empty()) {
		return nullptr;
	}
	if (!mode.start_stage.empty()) {
		return FindGameModeStage(mode, mode.start_stage);
	}
	return &mode.stages.front();
}

std::uint64_t ComputeGameModeSchemaHash(const GameModeDefinition &mode) {
	std::uint64_t hash = kFnvOffset;
	HashString(&hash, mode.name);
	HashString(&hash, mode.title);
	HashU16(&hash, mode.version);
	HashString(&hash, mode.compatibility.legacy_base);
	HashString(&hash, mode.kind);
	HashString(&hash, mode.checkpoint_role);
	HashString(&hash, mode.progress_role);
	HashString(&hash, mode.progress_field);
	HashString(&hash, mode.role_field);
	HashU8(&hash, static_cast<std::uint8_t>(mode.authority));
	HashU16(&hash, static_cast<std::uint16_t>(mode.authority_rules.size()));
	for (const GameModeAuthorityRule &rule : mode.authority_rules) {
		HashString(&hash, rule.role);
		HashU8(&hash, static_cast<std::uint8_t>(rule.create));
		HashU8(&hash, static_cast<std::uint8_t>(rule.update));
		HashU8(&hash, static_cast<std::uint8_t>(rule.remove));
	}
	HashU16(&hash, static_cast<std::uint16_t>(mode.object_slots.size()));
	for (const GameModeObjectSlot &slot : mode.object_slots) {
		HashString(&hash, slot.slot);
		HashString(&hash, slot.object_type);
	}
	HashU16(&hash, static_cast<std::uint16_t>(mode.access_rules.size()));
	for (const GameModeAccessRule &rule : mode.access_rules) {
		HashString(&hash, rule.slot);
		HashU8(&hash, static_cast<std::uint8_t>(rule.create));
		HashU8(&hash, static_cast<std::uint8_t>(rule.update));
		HashU8(&hash, static_cast<std::uint8_t>(rule.remove));
	}
	HashString(&hash, mode.win_condition);
	HashU64(&hash, static_cast<std::uint64_t>(static_cast<std::int64_t>(mode.pass_radius)));
	HashString(&hash, mode.presentation.checkpoint_model);
	HashString(&hash, mode.checkpoint_type);
	HashString(&hash, mode.presentation.label_prefix);
	HashU64(
		&hash,
		static_cast<std::uint64_t>(
			static_cast<std::int64_t>(mode.presentation.checkpoint_scale_percent)
		)
	);
	HashString(&hash, mode.presentation.start_message);
	HashString(&hash, mode.presentation.pass_effect.sound);
	HashU64(
		&hash,
		static_cast<std::uint64_t>(
			static_cast<std::int64_t>(mode.presentation.pass_effect.light_radius)
		)
	);
	HashU64(
		&hash,
		static_cast<std::uint64_t>(
			static_cast<std::int64_t>(mode.presentation.pass_effect.light_intensity)
		)
	);
	HashU64(
		&hash,
		static_cast<std::uint64_t>(
			static_cast<std::int64_t>(mode.presentation.pass_effect.deform_count)
		)
	);
	HashU64(
		&hash,
		static_cast<std::uint64_t>(
			static_cast<std::int64_t>(mode.presentation.pass_effect.deform_radius)
		)
	);
	HashString(&hash, mode.presentation.finish.message);
	HashString(&hash, mode.presentation.finish.action);
	HashU64(&hash, static_cast<std::uint64_t>(static_cast<std::int64_t>(mode.spawn_radius)));
	HashU64(
		&hash, static_cast<std::uint64_t>(static_cast<std::int64_t>(mode.spawn_ring_slots))
	);
	HashU16(&hash, static_cast<std::uint16_t>(mode.fields.size()));
	for (const GameModeField &field : mode.fields) {
		HashString(&hash, field.name);
		HashU8(&hash, static_cast<std::uint8_t>(field.type));
		HashU64(&hash, static_cast<std::uint64_t>(field.int_value));
		HashString(&hash, field.text_value);
		HashU64(&hash, static_cast<std::uint64_t>(field.min_value));
		HashU64(&hash, static_cast<std::uint64_t>(field.max_value));
		HashU64(&hash, static_cast<std::uint64_t>(field.max_text_bytes));
	}
	HashU16(&hash, static_cast<std::uint16_t>(mode.checkpoints.size()));
	for (const GameModeCheckpoint &checkpoint : mode.checkpoints) {
		HashU64(&hash, static_cast<std::uint64_t>(static_cast<std::int64_t>(checkpoint.index)));
		HashU64(&hash, static_cast<std::uint64_t>(static_cast<std::int64_t>(checkpoint.x)));
		HashU64(&hash, static_cast<std::uint64_t>(static_cast<std::int64_t>(checkpoint.y)));
		HashU64(&hash, static_cast<std::uint64_t>(static_cast<std::int64_t>(checkpoint.next)));
	}
	HashU16(&hash, static_cast<std::uint16_t>(mode.transitions.size()));
	for (const GameModeTransition &transition : mode.transitions) {
		HashU64(&hash, static_cast<std::uint64_t>(static_cast<std::int64_t>(transition.from)));
		HashU64(&hash, static_cast<std::uint64_t>(static_cast<std::int64_t>(transition.to)));
	}
	HashU16(&hash, static_cast<std::uint16_t>(mode.stages.size()));
	for (const GameModeStage &stage : mode.stages) {
		HashString(&hash, stage.name);
		HashU64(&hash, static_cast<std::uint64_t>(static_cast<std::int64_t>(stage.world)));
		HashU16(&hash, static_cast<std::uint16_t>(stage.checkpoints.size()));
		for (const GameModeCheckpoint &checkpoint : stage.checkpoints) {
			HashU64(
				&hash,
				static_cast<std::uint64_t>(static_cast<std::int64_t>(checkpoint.index))
			);
			HashU64(&hash, static_cast<std::uint64_t>(static_cast<std::int64_t>(checkpoint.x)));
			HashU64(&hash, static_cast<std::uint64_t>(static_cast<std::int64_t>(checkpoint.y)));
			HashU64(
				&hash,
				static_cast<std::uint64_t>(static_cast<std::int64_t>(checkpoint.next))
			);
		}
		HashU16(&hash, static_cast<std::uint16_t>(stage.transitions.size()));
		for (const GameModeTransition &transition : stage.transitions) {
			HashU64(
				&hash,
				static_cast<std::uint64_t>(static_cast<std::int64_t>(transition.from))
			);
			HashU64(
				&hash,
				static_cast<std::uint64_t>(static_cast<std::int64_t>(transition.to))
			);
		}
	}
	HashU16(&hash, static_cast<std::uint16_t>(mode.stage_transitions.size()));
	for (const GameModeStageTransition &transition : mode.stage_transitions) {
		HashString(&hash, transition.from);
		HashString(&hash, transition.to);
		HashString(&hash, transition.on);
	}
	HashString(&hash, mode.start_stage);
	HashU64(
		&hash,
		static_cast<std::uint64_t>(static_cast<std::int64_t>(mode.time_limit_seconds))
	);
	HashString(&hash, mode.timer_type);
	HashString(&hash, mode.timer_role);
	HashString(&hash, mode.timer_field);
	return hash == 0 ? 1 : hash;
}

GameModeSpawnPoint GameModeRingSpawn(const GameModeDefinition &mode, int slot) {
	constexpr double kPi = 3.14159265358979323846;
	GameModeSpawnPoint point;
	if (mode.spawn_radius <= 0 || mode.spawn_ring_slots <= 0) {
		return point;
	}
	const int normalized = ((slot % mode.spawn_ring_slots) + mode.spawn_ring_slots) %
						   mode.spawn_ring_slots;
	const double angle =
		2.0 * kPi * static_cast<double>(normalized) / static_cast<double>(mode.spawn_ring_slots);
	point.x = static_cast<int>(std::lround(std::cos(angle) * mode.spawn_radius));
	point.y = static_cast<int>(std::lround(std::sin(angle) * mode.spawn_radius));
	return point;
}

bool GameModeRegistry::Add(GameModeDefinition mode, std::string *error) {
	if (!ValidateGameMode(mode, error)) {
		return false;
	}
	if (modes_.find(mode.name) != modes_.end()) {
		if (error != nullptr) {
			*error = "game mode already exists: " + mode.name;
		}
		return false;
	}
	mode.schema_hash = ComputeGameModeSchemaHash(mode);
	modes_.emplace(mode.name, std::move(mode));
	return true;
}

void GameModeRegistry::Clear() {
	modes_.clear();
}

const GameModeDefinition *GameModeRegistry::Find(std::string_view name) const {
	const auto found = modes_.find(std::string(name));
	return found == modes_.end() ? nullptr : &found->second;
}

std::vector<GameModeDefinition> GameModeRegistry::Modes() const {
	std::vector<GameModeDefinition> result;
	result.reserve(modes_.size());
	for (const auto &[name, mode] : modes_) {
		(void)name;
		result.push_back(mode);
	}
	return result;
}

std::uint64_t GameModeRegistry::CatalogHash() const {
	std::uint64_t hash = kFnvOffset;
	HashU16(&hash, static_cast<std::uint16_t>(modes_.size()));
	for (const auto &[name, mode] : modes_) {
		(void)name;
		HashString(&hash, mode.name);
		HashU64(&hash, mode.schema_hash);
	}
	return hash == 0 ? 1 : hash;
}

} // namespace vangers::script
