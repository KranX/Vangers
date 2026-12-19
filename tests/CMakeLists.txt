ADD_EXECUTABLE(xsocket_test
	xsocket_test.cpp
	../src/xsocket.cpp
)

TARGET_INCLUDE_DIRECTORIES(xsocket_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

TARGET_LINK_LIBRARIES(xsocket_test PRIVATE
	SDL3::SDL3
	SDL3_net::SDL3_net
)

ADD_TEST(NAME xsocket_loopback COMMAND xsocket_test)
SET_TESTS_PROPERTIES(xsocket_loopback PROPERTIES TIMEOUT 15)

ADD_EXECUTABLE(legacy_data_compat_test
	legacy_data_compat_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(legacy_data_compat_test PRIVATE
	${PROJECT_SOURCE_DIR}/src/iscreen
	${PROJECT_SOURCE_DIR}/lib/xtool
)

TARGET_COMPILE_DEFINITIONS(legacy_data_compat_test PRIVATE
	TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/data"
)

TARGET_LINK_LIBRARIES(legacy_data_compat_test PRIVATE
	SDL3::SDL3
	ZLIB::ZLIB
)

ADD_TEST(NAME legacy_data_compat COMMAND legacy_data_compat_test)

ADD_EXECUTABLE(sdl_event_buffer_test
	sdl_event_buffer_test.cpp
	../src/iscreen/ikeys.cpp
)

TARGET_INCLUDE_DIRECTORIES(sdl_event_buffer_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
	${PROJECT_SOURCE_DIR}/src/iscreen
	${PROJECT_SOURCE_DIR}/lib/xtool
	${PROJECT_SOURCE_DIR}/lib/xgraph
)

TARGET_LINK_LIBRARIES(sdl_event_buffer_test PRIVATE SDL3::SDL3)

ADD_TEST(NAME sdl_event_buffer COMMAND sdl_event_buffer_test)

ADD_EXECUTABLE(renderer_aspect_test
	renderer_aspect_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(renderer_aspect_test PRIVATE
	${PROJECT_SOURCE_DIR}/lib/xtool
	${PROJECT_SOURCE_DIR}/lib/xgraph
)

TARGET_LINK_LIBRARIES(renderer_aspect_test PRIVATE SDL3::SDL3)

ADD_TEST(NAME renderer_aspect COMMAND renderer_aspect_test)
SET_TESTS_PROPERTIES(renderer_aspect PROPERTIES TIMEOUT 15)

ADD_EXECUTABLE(uvs_live_inventory_test
	uvs_live_inventory_test.cpp
	../src/uvs/live_inventory.cpp
)

TARGET_INCLUDE_DIRECTORIES(uvs_live_inventory_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

ADD_TEST(NAME uvs_live_inventory COMMAND uvs_live_inventory_test)

ADD_EXECUTABLE(uvs_live_resources_test
	uvs_live_resources_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(uvs_live_resources_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

ADD_TEST(NAME uvs_live_resources COMMAND uvs_live_resources_test)

ADD_EXECUTABLE(uvs_live_trade_test
	uvs_live_trade_test.cpp
	../src/uvs/live_trade.cpp
	../src/uvs/live_inventory.cpp
)

TARGET_INCLUDE_DIRECTORIES(uvs_live_trade_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
	${PROJECT_SOURCE_DIR}/lib/xtool
)

ADD_TEST(NAME uvs_live_trade COMMAND uvs_live_trade_test)

ADD_EXECUTABLE(uvs_live_content_test
	uvs_live_content_test.cpp
	../src/uvs/live_content.cpp
)

TARGET_INCLUDE_DIRECTORIES(uvs_live_content_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
	${PROJECT_SOURCE_DIR}/lib/xtool
)

ADD_TEST(NAME uvs_live_content COMMAND uvs_live_content_test)

ADD_EXECUTABLE(network_control_flags_test
	network_control_flags_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(network_control_flags_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
	${PROJECT_SOURCE_DIR}/lib/xtool
	${PROJECT_SOURCE_DIR}/lib/xgraph
)

TARGET_LINK_LIBRARIES(network_control_flags_test PRIVATE SDL3::SDL3)

ADD_TEST(NAME network_control_flags COMMAND network_control_flags_test)

ADD_EXECUTABLE(network_protocol_test
	network_protocol_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(network_protocol_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

ADD_TEST(NAME network_protocol COMMAND network_protocol_test)

ADD_EXECUTABLE(network_mod_manifest_test
	network_mod_manifest_test.cpp
	../src/network_mod_manifest.cpp
)

TARGET_INCLUDE_DIRECTORIES(network_mod_manifest_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

ADD_TEST(NAME network_mod_manifest COMMAND network_mod_manifest_test)

ADD_EXECUTABLE(network_game_settings_test
	network_game_settings_test.cpp
	../src/network_game_settings.cpp
	../src/script/game_mode.cpp
)

TARGET_INCLUDE_DIRECTORIES(network_game_settings_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

ADD_TEST(NAME network_game_settings COMMAND network_game_settings_test)

ADD_EXECUTABLE(network_object_test
	network_object_test.cpp
	../src/network_object.cpp
)

TARGET_INCLUDE_DIRECTORIES(network_object_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

ADD_TEST(NAME network_object COMMAND network_object_test)

ADD_EXECUTABLE(network_object_store_test
	network_object_store_test.cpp
	../src/network_object.cpp
	../src/network_object_store.cpp
)

TARGET_INCLUDE_DIRECTORIES(network_object_store_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

ADD_TEST(NAME network_object_store COMMAND network_object_store_test)

ADD_EXECUTABLE(network_game_mode_runtime_test
	network_game_mode_runtime_test.cpp
	../src/network_game_mode_runtime.cpp
	../src/script/game_mode.cpp
)

TARGET_INCLUDE_DIRECTORIES(network_game_mode_runtime_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

ADD_TEST(NAME network_game_mode_runtime COMMAND network_game_mode_runtime_test)

ADD_EXECUTABLE(iscreen_cancel_timing_test
	iscreen_cancel_timing_test.cpp
)

TARGET_COMPILE_DEFINITIONS(iscreen_cancel_timing_test PRIVATE
	TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/tests/fixtures/legacy_iscreen"
)

ADD_TEST(NAME iscreen_cancel_timing COMMAND iscreen_cancel_timing_test)

ADD_EXECUTABLE(actint_action_test
	actint_action_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(actint_action_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

ADD_TEST(NAME actint_action COMMAND actint_action_test)

ADD_EXECUTABLE(network_cancel_test
	network_cancel_test.cpp
	../src/network_cancel.cpp
	../src/xsocket.cpp
)

TARGET_INCLUDE_DIRECTORIES(network_cancel_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
	${PROJECT_SOURCE_DIR}/lib/xtool
)

TARGET_LINK_LIBRARIES(network_cancel_test PRIVATE
	xtool
	SDL3::SDL3
	SDL3_net::SDL3_net
)

ADD_TEST(NAME network_cancel COMMAND network_cancel_test)

ADD_EXECUTABLE(traction_control_cadence_test
	traction_control_cadence_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(traction_control_cadence_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

ADD_TEST(NAME traction_control_cadence COMMAND traction_control_cadence_test)

ADD_EXECUTABLE(settings_test
	settings_test.cpp
)

FIND_PACKAGE(Threads REQUIRED)

TARGET_LINK_LIBRARIES(settings_test PRIVATE
	vangers_settings
	Threads::Threads
)

IF(NOT MSVC)
	TARGET_COMPILE_OPTIONS(settings_test PRIVATE -fno-finite-math-only)
ENDIF()

ADD_TEST(NAME settings COMMAND settings_test)

ADD_EXECUTABLE(ui_content_manifest_test
	ui_content_manifest_test.cpp
)

TARGET_COMPILE_DEFINITIONS(ui_content_manifest_test PRIVATE
	TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	TEST_DATA_ROOT="${PROJECT_SOURCE_DIR}/data"
)

TARGET_LINK_LIBRARIES(ui_content_manifest_test PRIVATE
	toml11::toml11
)

ADD_TEST(NAME ui_content_manifest COMMAND ui_content_manifest_test)

ADD_EXECUTABLE(ui_content_guard_test
	ui_content_guard_test.cpp
)

TARGET_COMPILE_DEFINITIONS(ui_content_guard_test PRIVATE
	TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
)

TARGET_LINK_LIBRARIES(ui_content_guard_test PRIVATE
	toml11::toml11
)

ADD_TEST(NAME ui_screen_ownership COMMAND ui_content_guard_test ownership)
ADD_TEST(NAME ui_legacy_budget COMMAND ui_content_guard_test budget)
ADD_TEST(NAME ui_no_duplicate_definitions COMMAND ui_content_guard_test duplicates)

ADD_EXECUTABLE(architecture_guard_test
	architecture_guard_test.cpp
)

TARGET_COMPILE_DEFINITIONS(architecture_guard_test PRIVATE
	TEST_SRC_DIR="${PROJECT_SOURCE_DIR}/src"
	TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
)

TARGET_LINK_LIBRARIES(architecture_guard_test PRIVATE
	toml11::toml11
)

ADD_TEST(NAME architecture_includes COMMAND architecture_guard_test includes)
ADD_TEST(NAME architecture_externs COMMAND architecture_guard_test externs)
ADD_TEST(NAME architecture_globals COMMAND architecture_guard_test globals)
ADD_TEST(NAME architecture_clean_targets COMMAND architecture_guard_test clean-targets)

ADD_EXECUTABLE(text_encoding_test
	text_encoding_test.cpp
)

TARGET_LINK_LIBRARIES(text_encoding_test PRIVATE
	vangers_settings
)

ADD_TEST(NAME text_encoding COMMAND text_encoding_test)

ADD_EXECUTABLE(legacy_settings_migration_test
	legacy_settings_migration_test.cpp
)

TARGET_LINK_LIBRARIES(legacy_settings_migration_test PRIVATE
	vangers_settings
	SDL3::SDL3
)

ADD_TEST(NAME legacy_settings_migration COMMAND legacy_settings_migration_test)

ADD_EXECUTABLE(rle_test
	rle_test.cpp
	../src/rle.cpp
)

TARGET_INCLUDE_DIRECTORIES(rle_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
	${PROJECT_SOURCE_DIR}/lib/xtool
	${PROJECT_SOURCE_DIR}/lib/xgraph
)

TARGET_LINK_LIBRARIES(rle_test PRIVATE SDL3::SDL3)

ADD_TEST(NAME rle_roundtrip COMMAND rle_test)

ADD_EXECUTABLE(core_shop_test
	core_shop_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(core_shop_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

TARGET_LINK_LIBRARIES(core_shop_test PRIVATE
	vangers_core
)

ADD_TEST(NAME core_shop COMMAND core_shop_test)

ADD_EXECUTABLE(core_universe_test
	core_universe_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(core_universe_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

TARGET_LINK_LIBRARIES(core_universe_test PRIVATE
	vangers_core
)

ADD_TEST(NAME core_universe COMMAND core_universe_test)

ADD_EXECUTABLE(core_rng_test
	core_rng_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(core_rng_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

TARGET_LINK_LIBRARIES(core_rng_test PRIVATE
	vangers_core
)

ADD_TEST(NAME core_rng COMMAND core_rng_test)

ADD_EXECUTABLE(core_universe_scale_test
	core_universe_scale_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(core_universe_scale_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

TARGET_LINK_LIBRARIES(core_universe_scale_test PRIVATE
	vangers_core
)

ADD_TEST(NAME core_universe_scale COMMAND core_universe_scale_test)
SET_TESTS_PROPERTIES(core_universe_scale PROPERTIES TIMEOUT 60)

IF(VANGERS_SCRIPTING)
	ADD_EXECUTABLE(script_engine_test
		script_engine_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_engine_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_engine_test PRIVATE
		TEST_SCRIPT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
	)

	TARGET_LINK_LIBRARIES(script_engine_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_engine COMMAND script_engine_test)
	SET_TESTS_PROPERTIES(script_engine PROPERTIES TIMEOUT 30)

	ADD_EXECUTABLE(script_runtime_state_test
		script_runtime_state_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_runtime_state_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(script_runtime_state_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_runtime_state COMMAND script_runtime_state_test)

	ADD_EXECUTABLE(script_replay_metadata_test
		script_replay_metadata_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_replay_metadata_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_replay_metadata_test PRIVATE
		TEST_SCRIPT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
	)

	TARGET_LINK_LIBRARIES(script_replay_metadata_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_replay_metadata COMMAND script_replay_metadata_test)

	ADD_EXECUTABLE(script_shop_shadow_test
		script_shop_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_shop_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_shop_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_shop_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_shop_shadow COMMAND script_shop_shadow_test)

	ADD_EXECUTABLE(script_quest_shadow_test
		script_quest_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_quest_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_quest_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_quest_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_quest_shadow COMMAND script_quest_shadow_test)

	ADD_EXECUTABLE(script_theft_shadow_test
		script_theft_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_theft_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_theft_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_theft_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_theft_shadow COMMAND script_theft_shadow_test)

	ADD_EXECUTABLE(script_world_item_shadow_test
		script_world_item_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_world_item_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_world_item_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_world_item_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_world_item_shadow COMMAND script_world_item_shadow_test)

	ADD_EXECUTABLE(script_events_test
		script_events_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_events_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_events_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/game_data"
	)

	TARGET_LINK_LIBRARIES(script_events_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_events COMMAND script_events_test)

	ADD_EXECUTABLE(script_handle_test
		script_handle_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_handle_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(script_handle_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_handle COMMAND script_handle_test)

	ADD_EXECUTABLE(script_host_test
		script_host_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_host_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_host_test PRIVATE
		TEST_SCRIPT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
	)

	TARGET_LINK_LIBRARIES(script_host_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_host COMMAND script_host_test)

	ADD_EXECUTABLE(script_mod_manifest_test
		script_mod_manifest_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_mod_manifest_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(script_mod_manifest_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_mod_manifest COMMAND script_mod_manifest_test)

	ADD_EXECUTABLE(script_mod_schema_test
		script_mod_schema_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_mod_schema_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(script_mod_schema_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_mod_schema COMMAND script_mod_schema_test)

	ADD_EXECUTABLE(script_mod_schema_lua_test
		script_mod_schema_lua_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_mod_schema_lua_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(script_mod_schema_lua_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_mod_schema_lua COMMAND script_mod_schema_lua_test)

	ADD_EXECUTABLE(script_mod_schema_dump_test
		script_mod_schema_dump_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_mod_schema_dump_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(script_mod_schema_dump_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_mod_schema_dump COMMAND script_mod_schema_dump_test)

	ADD_EXECUTABLE(script_mod_schema_compile_test
		script_mod_schema_compile_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_mod_schema_compile_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(script_mod_schema_compile_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_mod_schema_compile COMMAND script_mod_schema_compile_test)

	ADD_EXECUTABLE(script_mod_behavior_test
		script_mod_behavior_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_mod_behavior_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(script_mod_behavior_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_mod_behavior COMMAND script_mod_behavior_test)

	ADD_EXECUTABLE(script_mod_limits_test
		script_mod_limits_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_mod_limits_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(script_mod_limits_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_mod_limits COMMAND script_mod_limits_test)

	ADD_EXECUTABLE(script_mod_tool_test
		script_mod_tool_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_mod_tool_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_mod_tool_test PRIVATE
		TEST_EXAMPLES_DIR="${PROJECT_SOURCE_DIR}/examples/mods"
	)

	TARGET_LINK_LIBRARIES(script_mod_tool_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_mod_tool COMMAND script_mod_tool_test)

	ADD_TEST(
		NAME mod_api_ci
		COMMAND "${CMAKE_COMMAND}"
			"-DVANGERS_MOD=$<TARGET_FILE:vangers_mod>"
			"-DSOURCE_DIR=${PROJECT_SOURCE_DIR}"
			-P "${CMAKE_CURRENT_SOURCE_DIR}/mod_api_ci.cmake"
	)

	ADD_EXECUTABLE(script_command_test
		script_command_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_command_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(script_command_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_command COMMAND script_command_test)

	ADD_EXECUTABLE(script_commands_test
		script_commands_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_commands_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_commands_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/game_data"
	)

	TARGET_LINK_LIBRARIES(script_commands_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_commands COMMAND script_commands_test)

	ADD_EXECUTABLE(script_game_data_test
		script_game_data_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_game_data_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_game_data_test PRIVATE
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
	)

	TARGET_LINK_LIBRARIES(script_game_data_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_game_data COMMAND script_game_data_test)

	ADD_EXECUTABLE(script_types_test
		script_types_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_types_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_types_test PRIVATE
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_types_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_types COMMAND script_types_test)

	ADD_EXECUTABLE(script_game_mode_test
		script_game_mode_test.cpp
		../src/network_game_settings.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_game_mode_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_game_mode_test PRIVATE
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
		TEST_GAME_MODES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/game_modes"
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_game_mode_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_game_mode COMMAND script_game_mode_test)

ADD_EXECUTABLE(script_full_game_catalog_test
script_full_game_catalog_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(script_full_game_catalog_test PRIVATE
${PROJECT_SOURCE_DIR}/src
)

TARGET_COMPILE_DEFINITIONS(script_full_game_catalog_test PRIVATE
TEST_FULL_GAME_DIR="${PROJECT_SOURCE_DIR}/vangers/bin"
)

TARGET_LINK_LIBRARIES(script_full_game_catalog_test PRIVATE
vangers_script
)

ADD_TEST(NAME script_full_game_catalog COMMAND script_full_game_catalog_test)
SET_TESTS_PROPERTIES(script_full_game_catalog PROPERTIES SKIP_RETURN_CODE 77)

ADD_EXECUTABLE(script_behavior_test
	script_behavior_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(script_behavior_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

TARGET_COMPILE_DEFINITIONS(script_behavior_test PRIVATE
	TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
)

TARGET_LINK_LIBRARIES(script_behavior_test PRIVATE
	vangers_script
)

ADD_TEST(NAME script_behavior COMMAND script_behavior_test)

ADD_EXECUTABLE(script_tabutask_test
	script_tabutask_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(script_tabutask_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

TARGET_COMPILE_DEFINITIONS(script_tabutask_test PRIVATE
	TEST_SCRIPTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
)

TARGET_LINK_LIBRARIES(script_tabutask_test PRIVATE
	vangers_script
)

ADD_TEST(NAME script_tabutask COMMAND script_tabutask_test)

ADD_EXECUTABLE(script_pack_fuzz_test
	script_pack_fuzz_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(script_pack_fuzz_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

TARGET_COMPILE_DEFINITIONS(script_pack_fuzz_test PRIVATE
	TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
)

TARGET_LINK_LIBRARIES(script_pack_fuzz_test PRIVATE
	vangers_script
)

ADD_TEST(NAME script_pack_fuzz COMMAND script_pack_fuzz_test)

ADD_EXECUTABLE(script_lua_object_test
	script_lua_object_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(script_lua_object_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

TARGET_COMPILE_DEFINITIONS(script_lua_object_test PRIVATE
	TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
)

TARGET_LINK_LIBRARIES(script_lua_object_test PRIVATE
	vangers_script
)

ADD_TEST(NAME script_lua_object COMMAND script_lua_object_test)

ADD_EXECUTABLE(script_lua_runtime_test
	script_lua_runtime_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(script_lua_runtime_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

TARGET_COMPILE_DEFINITIONS(script_lua_runtime_test PRIVATE
	TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
)

TARGET_LINK_LIBRARIES(script_lua_runtime_test PRIVATE
	vangers_script
)

ADD_TEST(NAME script_lua_runtime COMMAND script_lua_runtime_test)

	ADD_EXECUTABLE(script_rule_shadow_test
		script_rule_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_rule_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_rule_shadow_test PRIVATE
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_rule_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_rule_shadow COMMAND script_rule_shadow_test)

	ADD_EXECUTABLE(script_legacy_rules_test
		script_legacy_rules_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_legacy_rules_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_legacy_rules_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_legacy_rules_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_legacy_rules COMMAND script_legacy_rules_test)

	ADD_EXECUTABLE(script_economy_shadow_test
		script_economy_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_economy_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_economy_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_economy_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_economy_shadow COMMAND script_economy_shadow_test)

	ADD_EXECUTABLE(script_energy_shadow_test
		script_energy_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_energy_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_energy_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_energy_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_energy_shadow COMMAND script_energy_shadow_test)

	ADD_EXECUTABLE(script_combat_shadow_test
		script_combat_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_combat_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_combat_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_combat_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_combat_shadow COMMAND script_combat_shadow_test)

	ADD_EXECUTABLE(script_combat_replay_test
		script_combat_replay_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_combat_replay_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_combat_replay_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_combat_replay_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_combat_replay COMMAND script_combat_replay_test)

	ADD_EXECUTABLE(script_armor_shadow_test
		script_armor_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_armor_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_armor_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_armor_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_armor_shadow COMMAND script_armor_shadow_test)

	ADD_EXECUTABLE(script_devices_shadow_test
		script_devices_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_devices_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_devices_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_devices_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_devices_shadow COMMAND script_devices_shadow_test)

	ADD_EXECUTABLE(script_diagnostics_test
		script_diagnostics_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_diagnostics_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_diagnostics_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_diagnostics_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_diagnostics COMMAND script_diagnostics_test)

	ADD_EXECUTABLE(script_module_test
		script_module_test.cpp
		../src/network_mod_manifest.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_module_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_module_test PRIVATE
		TEST_MODULE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/modules"
	)

	TARGET_LINK_LIBRARIES(script_module_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_module COMMAND script_module_test)

	ADD_EXECUTABLE(script_reward_shadow_test
		script_reward_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_reward_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_reward_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_reward_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_reward_shadow COMMAND script_reward_shadow_test)

	ADD_EXECUTABLE(script_items_shadow_test
		script_items_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_items_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_items_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_items_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_items_shadow COMMAND script_items_shadow_test)

	ADD_EXECUTABLE(script_save_schema_test
		script_save_schema_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_save_schema_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_save_schema_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_save_schema_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_save_schema COMMAND script_save_schema_test)

	ADD_EXECUTABLE(script_sensor_shadow_test
		script_sensor_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_sensor_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_sensor_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_sensor_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_sensor_shadow COMMAND script_sensor_shadow_test)

	ADD_EXECUTABLE(script_bunch_shadow_test
		script_bunch_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_bunch_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_bunch_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_bunch_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_bunch_shadow COMMAND script_bunch_shadow_test)

	ADD_EXECUTABLE(script_dolly_shadow_test
		script_dolly_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_dolly_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_dolly_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_dolly_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_dolly_shadow COMMAND script_dolly_shadow_test)

	ADD_EXECUTABLE(script_fly_farmer_shadow_test
		script_fly_farmer_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_fly_farmer_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_fly_farmer_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_fly_farmer_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_fly_farmer_shadow COMMAND script_fly_farmer_shadow_test)

	ADD_EXECUTABLE(script_world_shadow_test
		script_world_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_world_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_world_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_world_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_world_shadow COMMAND script_world_shadow_test)

	ADD_EXECUTABLE(script_dialog_shadow_test
		script_dialog_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_dialog_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_dialog_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_dialog_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_dialog_shadow COMMAND script_dialog_shadow_test)

	ADD_EXECUTABLE(script_diagen_shadow_test
		script_diagen_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_diagen_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_diagen_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_diagen_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_diagen_shadow COMMAND script_diagen_shadow_test)

	ADD_EXECUTABLE(script_diagen_snapshot_test
		script_diagen_snapshot_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_diagen_snapshot_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_diagen_snapshot_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_diagen_snapshot_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_diagen_snapshot COMMAND script_diagen_snapshot_test)

	ADD_EXECUTABLE(script_vanger_shadow_test
		script_vanger_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_vanger_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_vanger_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_vanger_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_vanger_shadow COMMAND script_vanger_shadow_test)

	ADD_EXECUTABLE(script_bullet_shadow_test
		script_bullet_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_bullet_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_bullet_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_bullet_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_bullet_shadow COMMAND script_bullet_shadow_test)

	ADD_EXECUTABLE(script_effect_shadow_test
		script_effect_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_effect_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_effect_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_effect_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_effect_shadow COMMAND script_effect_shadow_test)

	ADD_EXECUTABLE(script_perception_test
		script_perception_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_perception_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_perception_test PRIVATE
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
	)

	TARGET_LINK_LIBRARIES(script_perception_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_perception COMMAND script_perception_test)

	ADD_EXECUTABLE(script_live_reload_test
		script_live_reload_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_live_reload_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_live_reload_test PRIVATE
		TEST_RELOAD_SCRIPTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/live_reload"
	)

	TARGET_LINK_LIBRARIES(script_live_reload_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_live_reload COMMAND script_live_reload_test)

	ADD_EXECUTABLE(script_headless_test
		script_headless_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_headless_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_headless_test PRIVATE
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_headless_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_headless COMMAND script_headless_test)

	ADD_EXECUTABLE(script_phases_test
		script_phases_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_phases_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_phases_test PRIVATE
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
	)

	TARGET_LINK_LIBRARIES(script_phases_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_phases COMMAND script_phases_test)

	ADD_EXECUTABLE(script_replay_test
		script_replay_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_replay_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_replay_test PRIVATE
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_replay_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_replay COMMAND script_replay_test)

	ADD_EXECUTABLE(script_headless_save_test
		script_headless_save_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_headless_save_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_headless_save_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
	)

	TARGET_LINK_LIBRARIES(script_headless_save_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_headless_save COMMAND script_headless_save_test)

	ADD_EXECUTABLE(script_ai_headless_test
		script_ai_headless_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_ai_headless_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_ai_headless_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
	)

	TARGET_LINK_LIBRARIES(script_ai_headless_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_ai_headless COMMAND script_ai_headless_test)

	ADD_EXECUTABLE(script_ai_profile_test
		script_ai_profile_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_ai_profile_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_ai_profile_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_ai_profile_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_ai_profile COMMAND script_ai_profile_test)

	ADD_EXECUTABLE(script_headless_probe
		script_headless_probe.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_headless_probe PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(script_headless_probe PRIVATE
		vangers_script
	)

	ADD_EXECUTABLE(script_world_api_test
		script_world_api_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_world_api_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_world_api_test PRIVATE
		TEST_SCRIPTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/game_data"
	)

	TARGET_LINK_LIBRARIES(script_world_api_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_world_api COMMAND script_world_api_test)

	ADD_EXECUTABLE(script_live_session_test
		script_live_session_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_live_session_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_live_session_test PRIVATE
		TEST_SCRIPTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/game_data"
	)

	TARGET_LINK_LIBRARIES(script_live_session_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_live_session COMMAND script_live_session_test)

	ADD_EXECUTABLE(script_live_network_test
		script_live_network_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_live_network_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_live_network_test PRIVATE
		TEST_SCRIPTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/game_data"
	)

	TARGET_LINK_LIBRARIES(script_live_network_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_live_network COMMAND script_live_network_test)

	ADD_EXECUTABLE(script_live_bootstrap_test
		script_live_bootstrap_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_live_bootstrap_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_live_bootstrap_test PRIVATE
		TEST_SCRIPT_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
		TEST_PROJECT_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/game_data"
	)

	TARGET_LINK_LIBRARIES(script_live_bootstrap_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_live_bootstrap COMMAND script_live_bootstrap_test)

	ADD_EXECUTABLE(script_live_decisions_test
		script_live_decisions_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_live_decisions_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_live_decisions_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/game_data"
	)

	TARGET_LINK_LIBRARIES(script_live_decisions_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_live_decisions COMMAND script_live_decisions_test)

	ADD_EXECUTABLE(script_live_shadow_test
		script_live_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_live_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_live_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/game_data"
	)

	TARGET_LINK_LIBRARIES(script_live_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_live_shadow COMMAND script_live_shadow_test)

	ADD_EXECUTABLE(script_live_replay_test
		script_live_replay_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_live_replay_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_live_replay_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/game_data"
	)

	TARGET_LINK_LIBRARIES(script_live_replay_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_live_replay COMMAND script_live_replay_test)

	ADD_EXECUTABLE(script_data_probe
		script_data_probe.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_data_probe PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(script_data_probe PRIVATE
		vangers_script
	)

	ADD_EXECUTABLE(core_scripting_config_test
		core_scripting_config_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(core_scripting_config_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(core_scripting_config_test PRIVATE
		vangers_core
	)

	ADD_TEST(NAME core_scripting_config COMMAND core_scripting_config_test)

	ADD_EXECUTABLE(core_legacy_import_test
		core_legacy_import_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(core_legacy_import_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(core_legacy_import_test PRIVATE
		vangers_core
	)

	ADD_TEST(NAME core_legacy_import COMMAND core_legacy_import_test)

	ADD_EXECUTABLE(core_world_generation_test
		core_world_generation_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(core_world_generation_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(core_world_generation_test PRIVATE
		vangers_core
	)

	ADD_TEST(NAME core_world_generation COMMAND core_world_generation_test)

	ADD_EXECUTABLE(script_clock_shadow_test
		script_clock_shadow_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_clock_shadow_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_clock_shadow_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_clock_shadow_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_clock_shadow COMMAND script_clock_shadow_test)

	ADD_EXECUTABLE(script_fuzz_test
		script_fuzz_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_fuzz_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(script_fuzz_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_fuzz COMMAND script_fuzz_test)

	ADD_EXECUTABLE(script_gc_benchmark_test
		script_gc_benchmark_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_gc_benchmark_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_LINK_LIBRARIES(script_gc_benchmark_test PRIVATE
		vangers_script
		vangers_lua
	)

	ADD_TEST(NAME script_gc_benchmark COMMAND script_gc_benchmark_test)

	ADD_EXECUTABLE(script_lua_rules_test
		script_lua_rules_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_lua_rules_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_lua_rules_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
	)

	TARGET_LINK_LIBRARIES(script_lua_rules_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_lua_rules COMMAND script_lua_rules_test)

	ADD_EXECUTABLE(script_ui_renderer_test
		script_ui_renderer_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_ui_renderer_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_ui_renderer_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_ui_renderer_test PRIVATE
		vangers_script
		vangers_lua
	)

	ADD_TEST(NAME script_ui_renderer COMMAND script_ui_renderer_test)

	ADD_EXECUTABLE(script_ui_acs_parity_test
		script_ui_acs_parity_test.cpp
		../src/ui/embedded_source.cpp
		../src/ui/layout_source.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_ui_acs_parity_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_ui_acs_parity_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
		TEST_ACS_PARITY_FILE="${CMAKE_CURRENT_LIST_DIR}/fixtures/acs/parity.toml"
	)

	TARGET_LINK_LIBRARIES(script_ui_acs_parity_test PRIVATE
		vangers_script
		vangers_lua
		toml11::toml11
	)

	ADD_TEST(NAME script_ui_acs_parity COMMAND script_ui_acs_parity_test)

	ADD_EXECUTABLE(script_net_desync_test
		script_net_desync_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_net_desync_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_net_desync_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/game_data"
	)

	TARGET_LINK_LIBRARIES(script_net_desync_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_net_desync COMMAND script_net_desync_test)

	ADD_EXECUTABLE(script_ai_destination_test
		script_ai_destination_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_ai_destination_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_ai_destination_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_ai_destination_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_ai_destination COMMAND script_ai_destination_test)

	ADD_EXECUTABLE(script_live_save_test
		script_live_save_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_live_save_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_live_save_test PRIVATE
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
	)

	TARGET_LINK_LIBRARIES(script_live_save_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_live_save COMMAND script_live_save_test)

	ADD_EXECUTABLE(script_fx_test
		script_fx_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_fx_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_fx_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
	)

	TARGET_LINK_LIBRARIES(script_fx_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_fx COMMAND script_fx_test)

	ADD_EXECUTABLE(script_perf_gate_test
		script_perf_gate_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_perf_gate_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_perf_gate_test PRIVATE
		TEST_SCRIPTS_DIR="${PROJECT_SOURCE_DIR}/scripts"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/game_data"
	)

	TARGET_LINK_LIBRARIES(script_perf_gate_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_perf_gate COMMAND script_perf_gate_test)

	ADD_EXECUTABLE(mod_perf_gate_test
		script_mod_perf_gate_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(mod_perf_gate_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(mod_perf_gate_test PRIVATE
		TEST_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
	)

	TARGET_LINK_LIBRARIES(mod_perf_gate_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME mod_perf_gate COMMAND mod_perf_gate_test)

	ADD_EXECUTABLE(script_mod_content_test
		script_mod_content_test.cpp
	)

	TARGET_INCLUDE_DIRECTORIES(script_mod_content_test PRIVATE
		${PROJECT_SOURCE_DIR}/src
	)

	TARGET_COMPILE_DEFINITIONS(script_mod_content_test PRIVATE
		TEST_MODULE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures/modules"
		TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/script_fixtures"
	)

	TARGET_LINK_LIBRARIES(script_mod_content_test PRIVATE
		vangers_script
	)

	ADD_TEST(NAME script_mod_content COMMAND script_mod_content_test)

	IF(EXISTS "${PROJECT_SOURCE_DIR}/.git")
		ADD_TEST(
			NAME migration_gates
			COMMAND ${CMAKE_COMMAND} -P "${CMAKE_CURRENT_LIST_DIR}/migration_gates.cmake"
		)
	ENDIF()

	IF(WIN32 AND TARGET vangers AND
	   EXISTS "${PROJECT_SOURCE_DIR}/vangers/bin/scripts" AND
	   EXISTS "${PROJECT_SOURCE_DIR}/vangers/bin/resource")
		ADD_TEST(
			NAME ui_harness
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_ui_harness.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-test"
		)
		SET_TESTS_PROPERTIES(ui_harness PROPERTIES TIMEOUT 180 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_escave_pause
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_pause_harness.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-pause-test"
		)
		SET_TESTS_PROPERTIES(ui_escave_pause PROPERTIES TIMEOUT 150 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_game_pause
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_pause_harness.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-game-pause-test"
				-GamePause
		)
		SET_TESTS_PROPERTIES(ui_game_pause PROPERTIES TIMEOUT 150 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_save
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_save_harness.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-save-test"
		)
		SET_TESTS_PROPERTIES(ui_save PROPERTIES TIMEOUT 150 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_inventory
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_inventory_harness.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-inventory-test"
		)
		SET_TESTS_PROPERTIES(ui_inventory PROPERTIES TIMEOUT 150 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_shop
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_shop_harness.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-shop-test"
		)
		SET_TESTS_PROPERTIES(ui_shop PROPERTIES TIMEOUT 150 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_dialog
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_dialog_harness.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-dialog-test"
		)
		SET_TESTS_PROPERTIES(ui_dialog PROPERTIES TIMEOUT 180 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_hud
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_hud_harness.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-hud-test"
		)
		SET_TESTS_PROPERTIES(ui_hud PROPERTIES TIMEOUT 180 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_hud_desktop
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_hud_harness.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-hud-desktop-test"
				-Resolution "1280x720"
				-LayoutOnly
		)
		SET_TESTS_PROPERTIES(ui_hud_desktop PROPERTIES TIMEOUT 180 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_lan_page
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_page_harness.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-lan-page-test"
				-Page "Multiplayer screen"
				-Scenario "${CMAKE_CURRENT_LIST_DIR}/ui/lan_page.txt"
				-Name lan
		)
		SET_TESTS_PROPERTIES(ui_lan_page PROPERTIES TIMEOUT 120 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_lan_page_ru
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_page_harness.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-lan-page-ru-test"
				-Page "Multiplayer screen"
				-Scenario "${CMAKE_CURRENT_LIST_DIR}/ui/lan_page_ru.txt"
				-Name lan_ru
				-ExtraArgs "-russian"
		)
		SET_TESTS_PROPERTIES(ui_lan_page_ru PROPERTIES TIMEOUT 120 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_identification_page
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_page_harness.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-identification-page-test"
				-Page "Identification screen"
				-Scenario "${CMAKE_CURRENT_LIST_DIR}/ui/identification_page.txt"
				-Name identification
		)
		SET_TESTS_PROPERTIES(ui_identification_page PROPERTIES TIMEOUT 120 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_identification_page_ru
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_page_harness.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-identification-page-ru-test"
				-Page "Identification screen"
				-Scenario "${CMAKE_CURRENT_LIST_DIR}/ui/identification_page_ru.txt"
				-Name identification_ru
				-ExtraArgs "-russian"
		)
		SET_TESTS_PROPERTIES(ui_identification_page_ru PROPERTIES TIMEOUT 120 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_server_pages
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_server_pages.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-server-pages-test"
		)
		SET_TESTS_PROPERTIES(ui_server_pages PROPERTIES TIMEOUT 300 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_server_pages_ru
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_server_pages.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-server-pages-ru-test"
				-Russian
		)
		SET_TESTS_PROPERTIES(ui_server_pages_ru PROPERTIES TIMEOUT 300 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_mod_mode_menu
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_mod_mode_menu.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-mod-mode-test"
		)
		SET_TESTS_PROPERTIES(ui_mod_mode_menu PROPERTIES TIMEOUT 120 RESOURCE_LOCK ui_bin)
		ADD_TEST(
			NAME ui_page_ab
			COMMAND powershell -NoProfile -ExecutionPolicy Bypass
				-File "${CMAKE_CURRENT_LIST_DIR}/ui/run_page_ab.ps1"
				-Exe "$<TARGET_FILE:vangers>"
				-Bin "${PROJECT_SOURCE_DIR}/vangers/bin"
				-Out "${CMAKE_CURRENT_BINARY_DIR}/ui-page-ab-test"
		)
		SET_TESTS_PROPERTIES(ui_page_ab PROPERTIES TIMEOUT 300 RESOURCE_LOCK ui_bin)
	ENDIF()
ENDIF()
