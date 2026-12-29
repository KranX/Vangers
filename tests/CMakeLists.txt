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

ADD_EXECUTABLE(iscreen_cancel_timing_test
	iscreen_cancel_timing_test.cpp
)

TARGET_COMPILE_DEFINITIONS(iscreen_cancel_timing_test PRIVATE
	TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/data"
)

ADD_TEST(NAME iscreen_cancel_timing COMMAND iscreen_cancel_timing_test)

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
	vangers_settings
	vangers_text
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

ADD_EXECUTABLE(text_encoding_test
	text_encoding_test.cpp
)

TARGET_LINK_LIBRARIES(text_encoding_test PRIVATE
	vangers_settings
)

ADD_TEST(NAME text_encoding COMMAND text_encoding_test)
ADD_EXECUTABLE(network_text_test network_text_test.cpp)
TARGET_LINK_LIBRARIES(network_text_test PRIVATE vangers_settings vangers_text)
ADD_TEST(NAME network_text COMMAND network_text_test)

ADD_EXECUTABLE(actint_text_test
	actint_text_test.cpp
	../src/actint/text.cpp
)

TARGET_LINK_LIBRARIES(actint_text_test PRIVATE vangers_settings vangers_text)

ADD_TEST(NAME actint_text COMMAND actint_text_test)

ADD_EXECUTABLE(actint_mouse_prompt_test
	actint_mouse_prompt_test.cpp
	../lib/xgraph/xprompt.cpp
)

TARGET_INCLUDE_DIRECTORIES(actint_mouse_prompt_test PRIVATE
	${PROJECT_SOURCE_DIR}/lib/xtool
	${PROJECT_SOURCE_DIR}/lib/xgraph
)

TARGET_LINK_LIBRARIES(actint_mouse_prompt_test PRIVATE vangers_settings SDL3::SDL3)

ADD_TEST(NAME actint_mouse_prompt COMMAND actint_mouse_prompt_test)

ADD_TEST(NAME actint_script_roundtrip
	COMMAND ${CMAKE_COMMAND}
		"-DSOURCE_PARSER=$<TARGET_FILE:actint_script_source_test>"
		"-DBINARY_PARSER=$<TARGET_FILE:actint_script_binary_test>"
		"-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/actint-script-roundtrip"
		-P "${CMAKE_CURRENT_SOURCE_DIR}/actint_script_roundtrip.cmake"
)
SET_TESTS_PROPERTIES(actint_script_roundtrip PROPERTIES TIMEOUT 30)

ADD_TEST(NAME actint_runtime_regressions COMMAND actint_script_binary_test --runtime)
SET_TESTS_PROPERTIES(actint_runtime_regressions PROPERTIES TIMEOUT 15)

FOREACH(renderer bitmap ttf)
	FOREACH(widget menu counter)
		ADD_TEST(NAME actint_${widget}_${renderer}
			COMMAND actint_script_binary_test --render-${widget} ${renderer})
		SET_TESTS_PROPERTIES(actint_${widget}_${renderer} PROPERTIES TIMEOUT 15)
	ENDFOREACH()
ENDFOREACH()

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

ADD_EXECUTABLE(diagen_rubeecation_test
	diagen_rubeecation_test.cpp
	../src/uvs/diagen.cpp
)

TARGET_INCLUDE_DIRECTORIES(diagen_rubeecation_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
	${PROJECT_SOURCE_DIR}/lib/xtool
	${PROJECT_SOURCE_DIR}/lib/xgraph
	${PROJECT_SOURCE_DIR}/lib/xsound
	${PROJECT_SOURCE_DIR}/lib/utils
)

TARGET_COMPILE_DEFINITIONS(diagen_rubeecation_test PRIVATE
	TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/data"
)

TARGET_LINK_LIBRARIES(diagen_rubeecation_test PRIVATE
	vangers_localization
	vangers_settings
	xtool
	SDL3::SDL3
)

ADD_TEST(NAME diagen_rubeecation COMMAND diagen_rubeecation_test)
SET_TESTS_PROPERTIES(diagen_rubeecation PROPERTIES TIMEOUT 15)

ADD_EXECUTABLE(error_log_path_test
	error_log_path_test.cpp
	../lib/xtool/xerrhead.cpp
)

TARGET_INCLUDE_DIRECTORIES(error_log_path_test PRIVATE
	${PROJECT_SOURCE_DIR}/lib/xtool
)

# Keep the real error handler but replace the blocking dialog with an assertion stub.
TARGET_COMPILE_DEFINITIONS(error_log_path_test PRIVATE
	SDL_ShowSimpleMessageBox=VangersTest_ShowSimpleMessageBox
)

TARGET_LINK_LIBRARIES(error_log_path_test PRIVATE xtool)

FOREACH(path_case relative nested absolute)
	ADD_TEST(NAME error_log_path_${path_case} COMMAND error_log_path_test ${path_case})
	SET_TESTS_PROPERTIES(error_log_path_${path_case} PROPERTIES TIMEOUT 15)
ENDFOREACH()

IF(UNIX)
	ADD_TEST(NAME error_log_path_missing_cwd COMMAND error_log_path_test missing-cwd)
	SET_TESTS_PROPERTIES(error_log_path_missing_cwd PROPERTIES TIMEOUT 15)
ENDIF()

ADD_EXECUTABLE(diagen_clear_test
	diagen_clear_test.cpp
	../src/uvs/diagen.cpp
)

TARGET_INCLUDE_DIRECTORIES(diagen_clear_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
	${PROJECT_SOURCE_DIR}/lib/xtool
	${PROJECT_SOURCE_DIR}/lib/xgraph
	${PROJECT_SOURCE_DIR}/lib/xsound
	${PROJECT_SOURCE_DIR}/lib/utils
)

TARGET_COMPILE_DEFINITIONS(diagen_clear_test PRIVATE
	TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/data"
)

TARGET_LINK_LIBRARIES(diagen_clear_test PRIVATE
	vangers_localization
	vangers_settings
	xtool
	SDL3::SDL3
)

ADD_TEST(NAME diagen_clear COMMAND diagen_clear_test)
SET_TESTS_PROPERTIES(diagen_clear PROPERTIES TIMEOUT 15)

ADD_EXECUTABLE(gamepad_menu_stick_test
	gamepad_menu_stick_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(gamepad_menu_stick_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

TARGET_LINK_LIBRARIES(gamepad_menu_stick_test PRIVATE
	SDL3::SDL3
)

ADD_TEST(NAME gamepad_menu_stick COMMAND gamepad_menu_stick_test)
SET_TESTS_PROPERTIES(gamepad_menu_stick PROPERTIES TIMEOUT 15)

ADD_EXECUTABLE(gamepad_inventory_context_test
	gamepad_inventory_context_test.cpp
)

TARGET_INCLUDE_DIRECTORIES(gamepad_inventory_context_test PRIVATE
	${PROJECT_SOURCE_DIR}/src
)

ADD_TEST(NAME gamepad_inventory_context COMMAND gamepad_inventory_context_test)
SET_TESTS_PROPERTIES(gamepad_inventory_context PROPERTIES TIMEOUT 15)

ADD_EXECUTABLE(actint_ttf_test actint_ttf_test.cpp)
TARGET_LINK_LIBRARIES(actint_ttf_test PRIVATE vangers_ttf SDL3_ttf::SDL3_ttf)
TARGET_COMPILE_DEFINITIONS(actint_ttf_test PRIVATE
	TEST_FONT="${PROJECT_SOURCE_DIR}/data/resource/actint/fonts/VangersText-Regular.ttf"
)
ADD_TEST(NAME actint_ttf COMMAND actint_ttf_test)

ADD_EXECUTABLE(font_language_test font_language_test.cpp)
TARGET_LINK_LIBRARIES(font_language_test PRIVATE vangers_ttf SDL3_ttf::SDL3_ttf)
TARGET_COMPILE_DEFINITIONS(font_language_test PRIVATE FONT_DIR="${PROJECT_SOURCE_DIR}/data/resource/actint/fonts")
ADD_TEST(NAME font_languages COMMAND font_language_test)
FILE(GLOB font_locale_manifests CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/data/locales/*/manifest.toml")
FOREACH(manifest ${font_locale_manifests})
 GET_FILENAME_COMPONENT(package "${manifest}" DIRECTORY)
 GET_FILENAME_COMPONENT(locale "${package}" NAME)
 ADD_TEST(NAME font_coverage_${locale} COMMAND vangers_font_check "${PROJECT_SOURCE_DIR}/data/locales" ${locale})
ENDFOREACH()
ADD_TEST(NAME font_coverage_diagnostics COMMAND ${CMAKE_COMMAND}
 "-DCHECKER=$<TARGET_FILE:vangers_font_check>"
 "-DLOCALES=${PROJECT_SOURCE_DIR}/data/locales"
 "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/font-coverage"
 -P "${CMAKE_CURRENT_SOURCE_DIR}/font_coverage.cmake")
ADD_TEST(NAME font_dialogue_coverage COMMAND ${CMAKE_COMMAND}
 "-DCHECKER=$<TARGET_FILE:vangers_font_check>"
 "-DLOCALES=${PROJECT_SOURCE_DIR}/data/locales"
 "-DDIALOGUE_SOURCE=${PROJECT_SOURCE_DIR}/data/data"
 -P "${CMAKE_CURRENT_SOURCE_DIR}/font_dialogue_coverage.cmake")
SET_TESTS_PROPERTIES(font_languages font_coverage_diagnostics PROPERTIES TIMEOUT 30)

ADD_EXECUTABLE(description_test description_test.cpp)
TARGET_LINK_LIBRARIES(description_test PRIVATE vangers_descriptions vangers_localization SDL3_ttf::SDL3_ttf)
TARGET_COMPILE_DEFINITIONS(description_test PRIVATE
 TEST_FONT="${PROJECT_SOURCE_DIR}/data/resource/actint/fonts/VangersText-Regular.ttf")
ADD_TEST(NAME item_descriptions COMMAND description_test "${PROJECT_SOURCE_DIR}/data/locales")
SET_TESTS_PROPERTIES(item_descriptions PROPERTIES TIMEOUT 60)
ADD_TEST(NAME item_description_lifecycle COMMAND iscreen_binary_test --description)
ADD_TEST(NAME item_description_switch COMMAND actint_script_binary_test --description-switch)
ADD_TEST(NAME item_description_map COMMAND ${CMAKE_COMMAND}
 "-DSOURCE_PARSER=$<TARGET_FILE:actint_script_source_test>"
 "-DBINARY_PARSER=$<TARGET_FILE:actint_script_binary_test>"
 "-DDATA_ROOT=${PROJECT_SOURCE_DIR}/data"
 "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/description-map"
 -P "${CMAKE_CURRENT_SOURCE_DIR}/description_map.cmake")
SET_TESTS_PROPERTIES(item_description_map PROPERTIES TIMEOUT 60)

ADD_EXECUTABLE(iscreen_text_test iscreen_text_test.cpp)
TARGET_LINK_LIBRARIES(iscreen_text_test PRIVATE vangers_iscreen_text)
ADD_TEST(NAME iscreen_text COMMAND iscreen_text_test)

ADD_TEST(NAME iscreen_script_roundtrip COMMAND ${CMAKE_COMMAND}
	"-DSOURCE_PARSER=$<TARGET_FILE:iscreen_source_test>"
	"-DBINARY_PARSER=$<TARGET_FILE:iscreen_binary_test>"
	"-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/iscreen-script-roundtrip"
	-P "${CMAKE_CURRENT_SOURCE_DIR}/iscreen_script_roundtrip.cmake")
SET_TESTS_PROPERTIES(iscreen_script_roundtrip PROPERTIES TIMEOUT 30)

# Runtime fixtures create resources, logs and saves relative to their working directory.
FUNCTION(add_isolated_test name directory timeout)
 SET(dir "${CMAKE_CURRENT_BINARY_DIR}/${directory}")
 FILE(MAKE_DIRECTORY "${dir}")
 ADD_TEST(NAME ${name} COMMAND ${ARGN} WORKING_DIRECTORY "${dir}")
 SET_TESTS_PROPERTIES(${name} PROPERTIES TIMEOUT ${timeout})
ENDFUNCTION()

add_isolated_test(iscreen_input iscreen-input 15 iscreen_binary_test --input)
IF(BINARY_SCRIPT)
 SET(cursor_test iscreen_binary_test)
ELSE()
 SET(cursor_test iscreen_source_test)
ENDIF()
add_isolated_test(iscreen_cursor iscreen-cursor 15 ${cursor_test} --cursor)
add_isolated_test(iscreen_hover iscreen-hover 15 ${cursor_test} --hover)
add_isolated_test(iscreen_shop_click iscreen-shop-click 15 ${cursor_test} --shop-click)
add_isolated_test(iscreen_pause_drag iscreen-pause-drag 15 ${cursor_test} --pause-drag)
add_isolated_test(iscreen_pickup_preview iscreen-pickup-preview 15 ${cursor_test} --pickup-preview)
ADD_TEST(NAME iscreen_cadence COMMAND ${cursor_test} --cadence)
FOREACH(renderer bitmap ttf procedural)
 add_isolated_test(iscreen_relief_${renderer} iscreen-relief-${renderer} 15 iscreen_binary_test --relief ${renderer})
ENDFOREACH()
add_isolated_test(iscreen_shadow_damage iscreen-shadow-damage 15 iscreen_binary_test --shadow)

ADD_EXECUTABLE(relief_cache_test relief_cache_test.cpp)
TARGET_LINK_LIBRARIES(relief_cache_test PRIVATE vangers_iscreen_text)
ADD_TEST(NAME iscreen_relief_cache COMMAND relief_cache_test)

ADD_EXECUTABLE(glyph_surface_test glyph_surface_test.cpp)
TARGET_INCLUDE_DIRECTORIES(glyph_surface_test PRIVATE "${PROJECT_SOURCE_DIR}/src")
ADD_TEST(NAME glyph_surface COMMAND glyph_surface_test)

ADD_TEST(NAME acs_script_roundtrip COMMAND ${CMAKE_COMMAND}
 "-DSOURCE_PARSER=$<TARGET_FILE:acs_source_test>"
 "-DBINARY_PARSER=$<TARGET_FILE:acs_binary_test>"
 "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/acs-script-roundtrip"
 -P "${CMAKE_CURRENT_SOURCE_DIR}/acs_script_roundtrip.cmake")
add_isolated_test(acs_runtime acs-runtime 30 acs_binary_test --runtime)
ADD_EXECUTABLE(save_text_test save_text_test.cpp)
TARGET_LINK_LIBRARIES(save_text_test PRIVATE vangers_save_text)
FILE(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/save-text")
ADD_TEST(NAME save_text COMMAND save_text_test)
SET_TESTS_PROPERTIES(save_text PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/save-text")

FOREACH(renderer bitmap ttf)
 add_isolated_test(acs_render_${renderer} acs-${renderer} 30 acs_binary_test --render ${renderer})
 add_isolated_test(loading_${renderer} loading-${renderer} 30 acs_binary_test --loading ${renderer})
ENDFOREACH()
add_isolated_test(acs_save_format acs-save 30 acs_binary_test --save)

FOREACH(encoding legacy utf8 ids)
 FOREACH(language ru en)
  add_isolated_test(diagen_${encoding}_${language} diagen-${encoding}-${language} 30
   diagen_runtime_test ${encoding} ${language})
 ENDFOREACH()
ENDFOREACH()
ADD_TEST(NAME diagen_resource_roundtrip COMMAND ${CMAKE_COMMAND}
 "-DSOURCE_PARSER=$<TARGET_FILE:diagen_source_test>"
 "-DBINARY_PARSER=$<TARGET_FILE:diagen_runtime_test>"
 "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/diagen-resources"
 -P "${CMAKE_CURRENT_SOURCE_DIR}/diagen_resources.cmake")
SET_TESTS_PROPERTIES(diagen_resource_roundtrip PROPERTIES TIMEOUT 90)
ADD_TEST(NAME diagen_shipped_roundtrip COMMAND ${CMAKE_COMMAND}
 "-DSOURCE_PARSER=$<TARGET_FILE:diagen_source_test>"
 "-DSOURCE_ROOT=${PROJECT_SOURCE_DIR}/data/data"
 "-DARCHIVE_ROOT=${PROJECT_SOURCE_DIR}/data"
 "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/diagen-shipped-source"
 -P "${CMAKE_CURRENT_SOURCE_DIR}/diagen_shipped_roundtrip.cmake")
SET_TESTS_PROPERTIES(diagen_shipped_roundtrip PROPERTIES TIMEOUT 90)
SET(diagen_legacy_dir "${CMAKE_CURRENT_BINARY_DIR}/diagen-legacy")
FILE(ARCHIVE_EXTRACT INPUT "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/diagen-legacy.zip" DESTINATION "${diagen_legacy_dir}")
FILE(ARCHIVE_EXTRACT INPUT "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/diagen-en-progress.zip" DESTINATION "${diagen_legacy_dir}")

FUNCTION(add_shipped_diagen_test name directory timeout)
 add_isolated_test(${name} "${directory}" ${timeout} diagen_runtime_test ${ARGN} "${diagen_legacy_dir}")
 FOREACH(archive diagen.text diagen_eng.text)
  CONFIGURE_FILE("${PROJECT_SOURCE_DIR}/data/${archive}" "${CMAKE_CURRENT_BINARY_DIR}/${directory}/${archive}" COPYONLY)
 ENDFOREACH()
ENDFUNCTION()
FOREACH(language ru en)
 add_shipped_diagen_test(diagen_shipped_${language} diagen-shipped-${language} 30 shipped ${language})
ENDFOREACH()
FOREACH(mode canonical legacy-indices)
 add_shipped_diagen_test(diagen_${mode} diagen-${mode} 90 ${mode})
ENDFOREACH()
FOREACH(mode empty empty-legacy empty-all empty-all-legacy)
 add_isolated_test(diagen_${mode} diagen-${mode} 30 diagen_runtime_test ${mode})
ENDFOREACH()

ADD_EXECUTABLE(text_layout_test text_layout_test.cpp)
TARGET_LINK_LIBRARIES(text_layout_test PRIVATE vangers_text vangers_settings)
ADD_TEST(NAME text_layout COMMAND text_layout_test)
FOREACH(renderer bitmap ttf)
 ADD_TEST(NAME actint_flow_${renderer} COMMAND actint_script_binary_test --flow ${renderer})
 SET_TESTS_PROPERTIES(actint_flow_${renderer} PROPERTIES TIMEOUT 30)
ENDFOREACH()

FOREACH(renderer bitmap ttf)
 add_isolated_test(iscreen_flow_${renderer} iscreen-flow-${renderer} 30 iscreen_binary_test --flow ${renderer})
ENDFOREACH()

GET_PROPERTY(locale_tests DIRECTORY PROPERTY TESTS)
FOREACH(test IN LISTS locale_tests)
 SET_PROPERTY(TEST "${test}" APPEND PROPERTY ENVIRONMENT "VANGERS_LOCALES=${PROJECT_SOURCE_DIR}/data/locales")
ENDFOREACH()

# Exercise identical ON/OFF translations through the real catalog, not mutable globals.
SET(acs_locales "${CMAKE_CURRENT_BINARY_DIR}/acs-runtime/locales")
FOREACH(locale en ru)
 FOREACH(file manifest.toml strings.toml)
  CONFIGURE_FILE("${PROJECT_SOURCE_DIR}/data/locales/${locale}/${file}" "${acs_locales}/${locale}/${file}" COPYONLY)
 ENDFOREACH()
ENDFOREACH()
FILE(WRITE "${acs_locales}/collision/manifest.toml" "[resources]\n")
FILE(WRITE "${acs_locales}/collision/strings.toml" [=[[strings]
"actint.aciSTR_ON" = "同じ"
"actint.aciSTR_OFF" = "同じ"
"actint.aciSTR_EMPTY_SLOT" = "空き枠"
"actint.aciSTR_UNNAMED_SAVE" = "無題"
]=])
SET_TESTS_PROPERTIES(acs_runtime PROPERTIES ENVIRONMENT "VANGERS_LOCALES=locales")

TARGET_LINK_LIBRARIES(actint_text_test PRIVATE vangers_localization)
TARGET_LINK_LIBRARIES(actint_mouse_prompt_test PRIVATE vangers_localization)

ADD_EXECUTABLE(localization_test localization_test.cpp)
TARGET_LINK_LIBRARIES(localization_test PRIVATE vangers_localization toml11::toml11 ZLIB::ZLIB)
ADD_TEST(NAME localization COMMAND localization_test "${PROJECT_SOURCE_DIR}/data/locales")
SET_TESTS_PROPERTIES(localization PROPERTIES ENVIRONMENT "VANGERS_LOCALES=${PROJECT_SOURCE_DIR}/data/locales")
ADD_TEST(NAME localization_cli COMMAND ${CMAKE_COMMAND}
 "-DGAME=$<TARGET_FILE:vangers>" -P "${CMAKE_CURRENT_SOURCE_DIR}/localization_cli.cmake")
SET_TESTS_PROPERTIES(localization_cli PROPERTIES TIMEOUT 45)
ADD_TEST(NAME diagen_locale_source COMMAND ${CMAKE_COMMAND}
 "-DSOURCE_PARSER=$<TARGET_FILE:diagen_source_test>"
 "-DSOURCE_ROOT=${PROJECT_SOURCE_DIR}/data/data"
 "-DENGLISH_ARCHIVE=${PROJECT_SOURCE_DIR}/data/diagen_eng.text"
 "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/diagen-third-source"
 -P "${CMAKE_CURRENT_SOURCE_DIR}/diagen_locale_source.cmake")
SET_TESTS_PROPERTIES(diagen_locale_source PROPERTIES TIMEOUT 45
 ENVIRONMENT "VANGERS_LOCALES=${PROJECT_SOURCE_DIR}/data/locales")
ADD_TEST(NAME localization_japanese_pilot COMMAND ${CMAKE_COMMAND}
 "-DSOURCE_PARSER=$<TARGET_FILE:diagen_source_test>"
 "-DRUNTIME_PARSER=$<TARGET_FILE:diagen_runtime_test>"
 "-DDATA_ROOT=${PROJECT_SOURCE_DIR}/data"
 "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/japanese-pilot"
 -P "${CMAKE_CURRENT_SOURCE_DIR}/localization_japanese_pilot.cmake")
SET_TESTS_PROPERTIES(localization_japanese_pilot PROPERTIES TIMEOUT 45)
ADD_TEST(NAME localization_installed COMMAND ${CMAKE_COMMAND}
 "-DPROBE=$<TARGET_FILE:localization_test>" "-DLOCALES=${PROJECT_SOURCE_DIR}/data/locales"
 "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/localization-install"
 -P "${CMAKE_CURRENT_SOURCE_DIR}/localization_installed.cmake")
SET_TESTS_PROPERTIES(localization_installed PROPERTIES TIMEOUT 30)
IF(UNIX)
 FIND_PROGRAM(DEPLOY_BASH bash)
 IF(DEPLOY_BASH)
  ADD_TEST(NAME localization_deploy_msys2 COMMAND ${CMAKE_COMMAND}
   "-DHELPER=msys2" "-DSHELL=${DEPLOY_BASH}" "-DPROBE=$<TARGET_FILE:localization_test>"
   "-DSOURCE_ROOT=${PROJECT_SOURCE_DIR}" "-DLOCALES=${PROJECT_SOURCE_DIR}/data/locales"
   "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/locale deploy" -P "${CMAKE_CURRENT_SOURCE_DIR}/localization_deploy.cmake")
  SET_TESTS_PROPERTIES(localization_deploy_msys2 PROPERTIES TIMEOUT 30)
 ENDIF()
ENDIF()
IF(WIN32)
 FIND_PROGRAM(DEPLOY_POWERSHELL NAMES pwsh powershell REQUIRED)
 ADD_TEST(NAME localization_deploy_msvc COMMAND ${CMAKE_COMMAND}
  "-DHELPER=msvc" "-DSHELL=${DEPLOY_POWERSHELL}" "-DPROBE=$<TARGET_FILE:localization_test>"
  "-DSOURCE_ROOT=${PROJECT_SOURCE_DIR}" "-DLOCALES=${PROJECT_SOURCE_DIR}/data/locales"
  "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/locale deploy" -P "${CMAKE_CURRENT_SOURCE_DIR}/localization_deploy.cmake")
 SET_TESTS_PROPERTIES(localization_deploy_msvc PROPERTIES TIMEOUT 60)
ENDIF()
ADD_TEST(NAME actint_comments COMMAND ${CMAKE_COMMAND}
 "-DSOURCE_PARSER=$<TARGET_FILE:actint_script_source_test>"
 "-DBINARY_PARSER=$<TARGET_FILE:actint_script_binary_test>"
 "-DITEMS=${PROJECT_SOURCE_DIR}/data/actint/items.inc"
 "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/actint-comments"
 -P "${CMAKE_CURRENT_SOURCE_DIR}/actint_comments.cmake")
SET_TESTS_PROPERTIES(actint_comments PROPERTIES TIMEOUT 30
 ENVIRONMENT "VANGERS_LOCALES=${PROJECT_SOURCE_DIR}/data/locales")

FOREACH(locale en ru ja)
 ADD_TEST(NAME compass_${locale} COMMAND compass_runtime_test ${locale})
 SET_TESTS_PROPERTIES(compass_${locale} PROPERTIES ENVIRONMENT "VANGERS_LOCALES=${PROJECT_SOURCE_DIR}/data/locales")
ENDFOREACH()
ADD_TEST(NAME compass_unicode COMMAND ${CMAKE_COMMAND}
 "-DEXECUTABLE=$<TARGET_FILE:compass_runtime_test>"
 "-DLOCALES=${PROJECT_SOURCE_DIR}/data/locales"
 "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/compass-unicode"
 -P "${CMAKE_CURRENT_SOURCE_DIR}/compass_unicode.cmake")
SET_TESTS_PROPERTIES(compass_en compass_ru compass_ja compass_unicode PROPERTIES TIMEOUT 30)
