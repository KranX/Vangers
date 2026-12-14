#include "network_game_config.h"
#include "script/behavior_host.h"
#include "script/game_data.h"
#include "script/game_mode.h"
#include "script/live_session.h"
#include "script/scripted_runtime.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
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

std::vector<int> CheckpointChain(const vangers::script::GameModeDefinition &mode) {
	return vangers::script::GameModeCheckpointOrder(mode);
}

} // namespace

int main() {
	using namespace vangers;
	using namespace vangers::script;
	using namespace vangers::network;

	GameData data;
	std::string error;
	Check(data.LoadDirectory(std::string(TEST_DATA_DIR) + "/game_data", &error), "load data", error);

	std::vector<std::string> warnings;
	Check(
		data.LoadContentPacks(std::string(TEST_GAME_MODES_DIR) + "/mods", &warnings, &error),
		"load game modes",
		error
	);
	Check(data.GameModes().Count() == 4, "four game modes registered");
	if (data.GameModes().Count() != 4) {
		for (const std::string &warning : warnings) {
			std::cerr << "WARN: " << warning << '\n';
		}
	}
	// The turret mod is a side mod: it adds content types but no game mode, and
	// must load alongside the example modes.
	Check(
		data.Types().Find(TypeCategory::Object, "turret:turret") != nullptr,
		"turret side-mod object type"
	);
	Check(
		data.Types().Find(TypeCategory::Object, "turret:fireball") != nullptr,
		"turret side-mod fireball type"
	);

	const GameModeDefinition *snake = data.FindGameMode("example:snake");
	Check(snake != nullptr, "snake mode exists");
	if (snake == nullptr) {
		return 1;
	}
	Check(snake->title == "Snake", "snake title");
	Check(snake->version == 1, "snake version");
	Check(snake->compatibility.legacy_base == "passembloss", "snake legacy adapter");
	Check(snake->kind == "checkpoint_race", "snake rule kind");
	Check(snake->checkpoint_role == "checkpoint", "snake checkpoint role");
	Check(snake->progress_role == "progress", "snake progress role");
	Check(snake->progress_field == "expected", "snake progress field");
	Check(snake->role_field == "role", "snake role field");
	Check(snake->authority == GameModeAuthority::Self, "snake default authority");
	Check(snake->authority_rules.size() == 2, "snake authority rule count");
	const auto checkpoint_rule = std::find_if(
		snake->authority_rules.begin(),
		snake->authority_rules.end(),
		[](const GameModeAuthorityRule &rule) { return rule.role == "checkpoint"; }
	);
	Check(
		checkpoint_rule != snake->authority_rules.end() &&
			checkpoint_rule->create == GameModeAuthority::Host &&
			checkpoint_rule->update == GameModeAuthority::Host &&
			checkpoint_rule->remove == GameModeAuthority::Host,
		"snake checkpoint authority"
	);
	const auto progress_rule = std::find_if(
		snake->authority_rules.begin(),
		snake->authority_rules.end(),
		[](const GameModeAuthorityRule &rule) { return rule.role == "progress"; }
	);
	Check(
		progress_rule != snake->authority_rules.end() &&
			progress_rule->create == GameModeAuthority::Self &&
			progress_rule->update == GameModeAuthority::Self &&
			progress_rule->remove == GameModeAuthority::Self,
		"snake progress authority"
	);
	Check(snake->win_condition == "chain_complete", "snake win condition");
	Check(snake->pass_radius == 48, "snake pass radius");
	Check(snake->presentation.checkpoint_model == "Teleport", "snake checkpoint model");
	Check(snake->checkpoint_type == "example:snake_checkpoint", "snake checkpoint type");
	Check(snake->presentation.label_prefix.empty(), "snake label prefix");
	Check(snake->presentation.checkpoint_scale_percent == 250, "snake checkpoint scale");
	Check(
		snake->presentation.start_message == "This is snake game. Grab checkpoints as zig-zag",
		"snake start message"
	);
	Check(
		snake->presentation.pass_effect.sound == "success",
		"snake pass effect sound"
	);
	Check(snake->presentation.pass_effect.light_radius == 40, "snake pass light radius");
	Check(
		snake->presentation.pass_effect.light_intensity == 32,
		"snake pass light intensity"
	);
	Check(snake->presentation.pass_effect.deform_count == 5, "snake pass deform count");
	Check(snake->presentation.pass_effect.deform_radius == 40, "snake pass deform radius");
	Check(snake->presentation.finish.message == "Snake complete", "snake finish message");
	Check(snake->presentation.finish.action == "network_end", "snake finish action");
	Check(snake->spawn_radius == 400, "snake spawn radius");
	Check(snake->checkpoints.size() == 9, "snake checkpoint count");
	Check(snake->transitions.size() == 9, "snake transition count");
	Check(
		GameModeNextCheckpoint(*snake, 8) == -1,
		"snake last transition finishes"
	);
	Check(snake->fields.size() == 5, "snake field count");
	Check(snake->schema_hash != 0, "snake schema hash");

	const GameModeDefinition *timed = data.FindGameMode("example:timed_race");
	Check(timed != nullptr, "timed race mode exists");
	if (timed != nullptr) {
		Check(timed->kind == "timed_race", "timed race kind");
		Check(timed->win_condition == "time_expired", "timed race win condition");
		Check(timed->time_limit_seconds == 180, "timed race limit");
		Check(timed->timer_type == "example:race_timer", "timed race timer type");
		Check(timed->timer_role == "timer", "timed race timer role");
		Check(timed->timer_field == "remaining_ms", "timed race timer field");
		Check(timed->authority_rules.size() == 3, "timed race authority rule count");
		Check(timed->checkpoints.size() == 4, "timed race checkpoint count");
		Check(timed->schema_hash != 0, "timed race schema hash");
	}

	const GameModeDefinition *campaign = data.FindGameMode("example:snake_campaign");
	Check(campaign != nullptr, "campaign mode exists");
	if (campaign != nullptr) {
		Check(campaign->kind == "checkpoint_race", "campaign kind");
		Check(campaign->start_stage == "stage_1", "campaign start stage");
		Check(campaign->stages.size() == 2, "campaign stage count");
		Check(campaign->stage_transitions.size() == 1, "campaign stage transition count");
		Check(campaign->checkpoints.empty(), "campaign has no flat checkpoints");
		Check(campaign->transitions.empty(), "campaign has no flat transitions");
		if (campaign->stages.size() == 2) {
			Check(campaign->stages[0].name == "stage_1", "campaign first stage name");
			Check(campaign->stages[0].world == 3, "campaign first stage world");
			Check(campaign->stages[0].checkpoints.size() == 3, "campaign first stage checkpoints");
			Check(campaign->stages[1].name == "stage_2", "campaign second stage name");
			Check(campaign->stages[1].world == 0, "campaign second stage world");
			Check(campaign->stages[1].checkpoints.size() == 3, "campaign second stage checkpoints");
		}
		if (!campaign->stage_transitions.empty()) {
			Check(
				campaign->stage_transitions[0].from == "stage_1" &&
					campaign->stage_transitions[0].to == "stage_2" &&
					campaign->stage_transitions[0].on == "route_complete",
				"campaign stage transition"
			);
		}
		Check(campaign->schema_hash != 0, "campaign schema hash");
	}

	const GameModeDefinition *hot_zone = data.FindGameMode("example:hot_zone");
	Check(hot_zone != nullptr, "hot zone mode exists");
	if (hot_zone != nullptr) {
		Check(hot_zone->kind == "scripted", "hot zone rule kind");
		Check(hot_zone->win_condition == "scripted", "hot zone win condition");
		Check(hot_zone->checkpoints.empty(), "hot zone has no checkpoints");
		Check(hot_zone->stages.empty(), "hot zone has no stages");
		Check(hot_zone->checkpoint_type.empty(), "hot zone has no checkpoint type");
		Check(hot_zone->authority_rules.size() == 3, "hot zone authority rule count");
		Check(hot_zone->fields.size() == 5, "hot zone field count");
		Check(hot_zone->schema_hash != 0, "hot zone schema hash");
		const auto zone_rule = std::find_if(
			hot_zone->authority_rules.begin(),
			hot_zone->authority_rules.end(),
			[](const GameModeAuthorityRule &rule) { return rule.role == "zone"; }
		);
		Check(
			zone_rule != hot_zone->authority_rules.end() &&
				zone_rule->create == GameModeAuthority::Host &&
				zone_rule->update == GameModeAuthority::Host &&
				zone_rule->remove == GameModeAuthority::Host,
			"hot zone zone authority"
		);
		const auto score_rule = std::find_if(
			hot_zone->authority_rules.begin(),
			hot_zone->authority_rules.end(),
			[](const GameModeAuthorityRule &rule) { return rule.role == "score"; }
		);
		Check(
			score_rule != hot_zone->authority_rules.end() &&
				score_rule->create == GameModeAuthority::Self &&
				score_rule->update == GameModeAuthority::Self &&
				score_rule->remove == GameModeAuthority::Self,
			"hot zone score authority"
		);
		const auto result_rule = std::find_if(
			hot_zone->authority_rules.begin(),
			hot_zone->authority_rules.end(),
			[](const GameModeAuthorityRule &rule) { return rule.role == "result"; }
		);
		Check(
			result_rule != hot_zone->authority_rules.end() &&
				result_rule->create == GameModeAuthority::Host &&
				result_rule->update == GameModeAuthority::Shared &&
				result_rule->remove == GameModeAuthority::Host,
			"hot zone result authority"
		);
	}

	const TypeRecord *timer_type_record =
		data.Types().Find(TypeCategory::Object, "example:race_timer");
	Check(timer_type_record != nullptr, "timer type exists");
	Check(
		timer_type_record != nullptr && timer_type_record->version == 1,
		"timer type version"
	);
	Check(
		timer_type_record != nullptr && timer_type_record->state_schema.size() == 5,
		"timer state schema size"
	);

	const TypeRecord *zone_type =
		data.Types().Find(TypeCategory::Object, "example:hot_zone_zone");
	Check(zone_type != nullptr, "hot zone zone type exists");
	Check(
		zone_type != nullptr && zone_type->state_schema.size() == 7,
		"hot zone zone state schema size"
	);
	const TypeRecord *score_type =
		data.Types().Find(TypeCategory::Object, "example:hot_zone_score");
	Check(score_type != nullptr, "hot zone score type exists");
	Check(
		score_type != nullptr && score_type->state_schema.size() == 6,
		"hot zone score state schema size"
	);
	const TypeRecord *result_type =
		data.Types().Find(TypeCategory::Object, "example:hot_zone_result");
	Check(result_type != nullptr, "hot zone result type exists");
	Check(
		result_type != nullptr && result_type->state_schema.size() == 5,
		"hot zone result state schema size"
	);

	const TypeRecord *checkpoint_type =
		data.Types().Find(TypeCategory::Object, "example:snake_checkpoint");
	Check(checkpoint_type != nullptr, "snake checkpoint type exists");
	Check(
		checkpoint_type != nullptr && checkpoint_type->version == 3,
		"snake checkpoint type version"
	);
	Check(
		checkpoint_type != nullptr && checkpoint_type->state_schema.size() == 14,
		"snake checkpoint state schema size",
		checkpoint_type != nullptr ? std::to_string(checkpoint_type->state_schema.size()) : "null"
	);
	if (checkpoint_type != nullptr) {
		const auto mode_field = std::find_if(
			checkpoint_type->state_schema.begin(),
			checkpoint_type->state_schema.end(),
			[](const EntityStateFieldSchema &field) { return field.name == "mode"; }
		);
		const auto index_field = std::find_if(
			checkpoint_type->state_schema.begin(),
			checkpoint_type->state_schema.end(),
			[](const EntityStateFieldSchema &field) {
				return field.name == "checkpoint_index";
			}
		);
		const auto expected_field = std::find_if(
			checkpoint_type->state_schema.begin(),
			checkpoint_type->state_schema.end(),
			[](const EntityStateFieldSchema &field) {
				return field.name == "expected";
			}
		);
		const auto visibility_field = std::find_if(
			checkpoint_type->state_schema.begin(),
			checkpoint_type->state_schema.end(),
			[](const EntityStateFieldSchema &field) {
				return field.name == "visibility";
			}
		);
		const auto stage_field = std::find_if(
			checkpoint_type->state_schema.begin(),
			checkpoint_type->state_schema.end(),
			[](const EntityStateFieldSchema &field) {
				return field.name == "stage";
			}
		);
		Check(
			mode_field != checkpoint_type->state_schema.end() &&
				mode_field->type == EntityStateFieldType::Text && mode_field->required &&
				mode_field->opaque,
			"snake mode field schema"
		);
		Check(
			index_field != checkpoint_type->state_schema.end() &&
				index_field->type == EntityStateFieldType::Int &&
				index_field->min_value == 0 && index_field->max_value == 63,
			"snake checkpoint index schema"
		);
		Check(
			expected_field != checkpoint_type->state_schema.end() &&
				expected_field->type == EntityStateFieldType::Int &&
				expected_field->min_value <= -1 && expected_field->max_value >= 63,
			"snake finished sentinel schema"
		);
		Check(
			visibility_field != checkpoint_type->state_schema.end() &&
				visibility_field->type == EntityStateFieldType::Text,
			"snake visibility schema"
		);
		Check(
			stage_field != checkpoint_type->state_schema.end() &&
				stage_field->type == EntityStateFieldType::Text,
			"snake stage schema"
		);
	}

	const std::vector<int> chain = CheckpointChain(*snake);
	const std::vector<int> expected = {0, 1, 2, 3, 4, 5, 6, 7, 8};
	Check(chain == expected, "snake checkpoint order");

	Check(snake->spawn_ring_slots == 8, "snake spawn ring slots");
	std::vector<GameModeSpawnPoint> ring;
	for (int slot = 0; slot < snake->spawn_ring_slots; ++slot) {
		const GameModeSpawnPoint point = GameModeRingSpawn(*snake, slot);
		const int distance = point.x * point.x + point.y * point.y;
		Check(
			distance > 390 * 390 && distance < 410 * 410,
			"spawn ring radius"
		);
		Check(
			std::find_if(
				ring.begin(),
				ring.end(),
				[&](const GameModeSpawnPoint &existing) {
					return existing.x == point.x && existing.y == point.y;
				}
			) == ring.end(),
			"spawn ring positions are unique"
		);
		ring.push_back(point);
	}

	GameModeDefinition bad_chain = *snake;
	bad_chain.name = "example:bad_chain";
	bad_chain.transitions[2].to = 0; // cycle
	error.clear();
	Check(!ValidateGameMode(bad_chain, &error), "cycle rejected");
	Check(!error.empty(), "cycle error", error);

	GameModeDefinition missing_transition = *snake;
	missing_transition.name = "example:missing_transition";
	missing_transition.transitions.pop_back();
	error.clear();
	Check(
		!ValidateGameMode(missing_transition, &error),
		"checkpoint without a transition rejected"
	);

	GameModeDefinition duplicate_transition = *snake;
	duplicate_transition.name = "example:duplicate_transition";
	duplicate_transition.transitions[1].from = 0;
	error.clear();
	Check(
		!ValidateGameMode(duplicate_transition, &error),
		"duplicate transition source rejected"
	);

	GameModeDefinition dangling_transition = *snake;
	dangling_transition.name = "example:dangling_transition";
	dangling_transition.transitions[0].to = 42;
	error.clear();
	Check(
		!ValidateGameMode(dangling_transition, &error),
		"transition to a missing checkpoint rejected"
	);

	GameModeDefinition shortcut = *snake;
	shortcut.name = "example:shortcut";
	shortcut.transitions[4].to = -1;
	error.clear();
	Check(ValidateGameMode(shortcut, &error), "early finish transition accepted", error);
	const std::vector<int> shortcut_order = CheckpointChain(shortcut);
	const std::vector<int> shortcut_expected = {0, 1, 2, 3, 4};
	Check(shortcut_order == shortcut_expected, "early finish route order");
	shortcut.schema_hash = ComputeGameModeSchemaHash(shortcut);
	Check(
		shortcut.schema_hash != snake->schema_hash,
		"transition changes are part of the schema hash"
	);

	GameModeDefinition missing = *snake;
	missing.name = "example:missing";
	missing.checkpoints.pop_back();
	error.clear();
	Check(!ValidateGameMode(missing, &error), "incomplete chain rejected");

	GameModeDefinition bad_kind = *snake;
	bad_kind.kind = "deathmatch";
	error.clear();
	Check(!ValidateGameMode(bad_kind, &error), "unknown rule kind rejected");
	GameModeDefinition bad_win = *snake;
	bad_win.win_condition = "timer";
	error.clear();
	Check(!ValidateGameMode(bad_win, &error), "unknown win condition rejected");
	GameModeDefinition bad_role = *snake;
	bad_role.progress_role = "bad role";
	error.clear();
	Check(!ValidateGameMode(bad_role, &error), "unsafe progress role rejected");
	GameModeDefinition bad_radius = *snake;
	bad_radius.pass_radius = 0;
	error.clear();
	Check(!ValidateGameMode(bad_radius, &error), "pass radius rejected");
	GameModeDefinition bad_authority = *snake;
	bad_authority.authority = static_cast<GameModeAuthority>(99);
	error.clear();
	Check(!ValidateGameMode(bad_authority, &error), "unknown authority rejected");
	GameModeDefinition bad_authority_role = *snake;
	bad_authority_role.authority_rules[0].role = "bad role";
	error.clear();
	Check(!ValidateGameMode(bad_authority_role, &error), "unsafe authority role rejected");
	GameModeDefinition duplicate_authority_role = *snake;
	duplicate_authority_role.authority_rules[1].role = "checkpoint";
	error.clear();
	Check(
		!ValidateGameMode(duplicate_authority_role, &error),
		"duplicate authority role rejected"
	);

	GameModeDefinition wider_pass = *snake;
	wider_pass.pass_radius = 64;
	wider_pass.schema_hash = ComputeGameModeSchemaHash(wider_pass);
	Check(
		wider_pass.schema_hash != snake->schema_hash,
		"rule changes are part of the schema hash"
	);
	GameModeDefinition host_progress = *snake;
	host_progress.authority_rules[1].create = GameModeAuthority::Host;
	host_progress.schema_hash = ComputeGameModeSchemaHash(host_progress);
	Check(
		host_progress.schema_hash != snake->schema_hash,
		"authority changes are part of the schema hash"
	);
	GameModeDefinition renamed_message = *snake;
	renamed_message.presentation.start_message = "Go";
	renamed_message.schema_hash = ComputeGameModeSchemaHash(renamed_message);
	Check(
		renamed_message.schema_hash != snake->schema_hash,
		"presentation changes are part of the schema hash"
	);
	GameModeDefinition bad_effect_sound = *snake;
	bad_effect_sound.presentation.pass_effect.sound = "bass";
	error.clear();
	Check(!ValidateGameMode(bad_effect_sound, &error), "unknown pass effect sound rejected");
	GameModeDefinition bad_effect_radius = *snake;
	bad_effect_radius.presentation.pass_effect.light_radius = -1;
	error.clear();
	Check(!ValidateGameMode(bad_effect_radius, &error), "negative pass light radius rejected");
	GameModeDefinition bad_finish_action = *snake;
	bad_finish_action.presentation.finish.action = "explode";
	error.clear();
	Check(!ValidateGameMode(bad_finish_action, &error), "unknown finish action rejected");
	GameModeDefinition quiet_finish = *snake;
	quiet_finish.presentation.pass_effect.sound = "none";
	quiet_finish.presentation.pass_effect.deform_count = 0;
	quiet_finish.presentation.finish.action = "stay";
	quiet_finish.schema_hash = ComputeGameModeSchemaHash(quiet_finish);
	Check(
		quiet_finish.schema_hash != snake->schema_hash,
		"effect and finish changes are part of the schema hash"
	);
	GameModeDefinition bad_model = *snake;
	bad_model.presentation.checkpoint_model = "bad model";
	error.clear();
	Check(!ValidateGameMode(bad_model, &error), "unsafe presentation model rejected");

	GameModeRegistry registry;
	Check(registry.Add(*snake, &error), "registry add", error);
	Check(registry.Add(*snake, &error) == false, "registry duplicate rejected");
	Check(registry.CatalogHash() != 0, "registry catalog hash");

	std::vector<NetworkGameConfigField> overrides;
	NetworkGameConfigField cash;
	cash.name = "initial_cash";
	cash.type = 1;
	cash.int_value = 500;
	overrides.push_back(cash);

	const NetworkGameConfig config =
		BuildNetworkGameConfig(*snake, 12345, overrides, &error);
	Check(!config.mode_name.empty(), "config built", error);
	Check(config.mode_name == "example:snake", "config mode name");
	Check(config.mode_version == 1, "config mode version");
	Check(config.rng_seed == 12345, "config seed");
	Check(config.fields.size() == 14, "config field count");

	const auto cash_field = std::find_if(
		config.fields.begin(),
		config.fields.end(),
		[](const NetworkGameConfigField &field) {
			return field.name == "initial_cash";
		}
	);
	Check(
		cash_field != config.fields.end() && cash_field->int_value == 500,
		"config override applied"
	);
	const auto schema_field = std::find_if(
		config.fields.begin(),
		config.fields.end(),
		[](const NetworkGameConfigField &field) {
			return field.name == kGameModeSchemaHashField;
		}
	);
	Check(schema_field != config.fields.end(), "config schema hash field");
	Check(
		schema_field != config.fields.end() &&
			schema_field->int_value == static_cast<std::int64_t>(snake->schema_hash),
		"config schema hash value"
	);
	auto find_text_field = [&config](std::string_view name) {
		return std::find_if(
			config.fields.begin(),
			config.fields.end(),
			[name](const NetworkGameConfigField &field) {
				return field.name == name;
			}
		);
	};
	const auto authority_field = find_text_field(kAuthorityField);
	Check(
		authority_field != config.fields.end() && authority_field->type == 3 &&
			authority_field->text_value == "self",
		"config default authority"
	);
	const auto role_field = find_text_field(kAuthorityRoleField);
	Check(
		role_field != config.fields.end() && role_field->type == 3 &&
			role_field->text_value == "role",
		"config role field"
	);
	const auto checkpoint_create = find_text_field("authority.checkpoint.create");
	Check(
		checkpoint_create != config.fields.end() && checkpoint_create->type == 3 &&
			checkpoint_create->text_value == "host",
		"config checkpoint create authority"
	);
	const auto progress_update = find_text_field("authority.progress.update");
	Check(
		progress_update != config.fields.end() && progress_update->type == 3 &&
			progress_update->text_value == "self",
		"config progress update authority"
	);
	Check(IsReservedNetworkGameConfigField("authority.checkpoint.create"), "authority field reserved");
	Check(IsReservedNetworkGameConfigField(kGameModeSchemaHashField), "schema hash field reserved");
	Check(!IsReservedNetworkGameConfigField("initial_cash"), "mode field not reserved");

	const std::vector<std::uint8_t> bytes = SerializeNetworkGameConfig(config);
	NetworkGameConfig parsed;
	Check(
		ParseNetworkGameConfig(bytes.data(), bytes.size(), &parsed, &error),
		"config roundtrip",
		error
	);
	Check(SameNetworkGameConfig(config, parsed), "config content stable");

	GameModeDefinition moved = *snake;
	moved.name = "example:snake_moved";
	moved.checkpoints[0].x = 1;
	moved.schema_hash = ComputeGameModeSchemaHash(moved);
	const NetworkGameConfig moved_config = BuildNetworkGameConfig(moved, 12345, {}, &error);
	Check(!moved_config.mode_name.empty(), "moved config built", error);
	Check(moved_config.rules_hash != config.rules_hash, "layout changes the config hash");

	NetworkGameConfigField unknown;
	unknown.name = "not_a_field";
	unknown.type = 1;
	error.clear();
	Check(
		BuildNetworkGameConfig(*snake, 1, {unknown}, &error).mode_name.empty(),
		"unknown override rejected"
	);
	Check(!error.empty(), "unknown override error", error);

	GameData shipped;
	Check(
		shipped.LoadDirectory(std::string(TEST_DATA_DIR) + "/game_data", &error),
		"load shipped data",
		error
	);
	Check(
		shipped.LoadContentPacks(std::string(TEST_SCRIPTS_DIR) + "/mods", &warnings, &error),
		"load shipped schema 2 mods",
		error
	);
	Check(
		shipped.FindGameMode("example:snake") == nullptr,
		"schema 2 built-in mods add no legacy game modes"
	);
	Check(
		shipped.Types().Find(TypeCategory::Object, "turret:turret") == nullptr,
		"schema 2 built-in mods add no legacy types"
	);

	// Full live-session startup validates that the shipped mods compile through
	// the schema 2 path and register their behavior types and modes.
	std::error_code ec;
	if (std::filesystem::is_regular_file(
			std::filesystem::path(TEST_BIN_DIR) / "worlds.prm", ec
		)) {
		LiveScriptSession live(TEST_SCRIPTS_DIR, TEST_BIN_DIR);
		live.SetExtTypesEnabled(true);
		error.clear();
		Check(live.Initialize(&error), "initialize live session", error);
		Check(
			live.ModGameModes().Find("example:control_point") != nullptr,
			"schema 2 example control point mode is compiled"
		);
		Check(live.ScriptedObjects() != nullptr, "schema 2 object runtime is available");
		Check(
			live.ScriptedObjects() != nullptr &&
				live.ScriptedObjects()->Behaviors().Has("turret:turret"),
			"schema 2 turret type is registered"
		);
	}

	return failures == 0 ? 0 : 1;
}
