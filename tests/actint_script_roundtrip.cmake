INCLUDE("${CMAKE_CURRENT_LIST_DIR}/ui_script_fixture.cmake")

SET(unicode_text "Тест 日本 😀")
STRING(ASCII 255 invalid_byte)
FOREACH(encoding unicode legacy keyed)
	SET(text "${${encoding}_text}")
	SET(body "world_map {\nworld_data 0 0 0 {\nname \"${text}\"\n}\n}\ninvItem \"${text}\" {\nprm_template \"${text}\"\nprompt_text \"${text}\"\n}\nfncMenu {\nfncMenuItem {\nstring \"${text}\"\n}\n}\n")
	STRING(APPEND body "location_data 3 {\nname \"lookup.id\" \"${text}\"\n}\n")
	parse_include("${encoding}" "${body}")
	STRING(REGEX REPLACE "\n$" "" no_newline "${body}")
	FILE(WRITE "${TEST_ROOT}/${encoding}-no-newline.scr" "${${encoding}_flag}${no_newline}")
	script_roundtrip(10 --parse "${encoding}-no-newline.scr" "${encoding}-no-newline.scb" "${encoding}")
ENDFOREACH()

FUNCTION(reject_actint parser input output option)
	FILE(REMOVE "${TEST_ROOT}/logfile.txt")
	expect_abort("${TEST_ROOT}" TIMEOUT 10 COMMAND "${parser}" --parse "${input}" "${output}" unicode
		DIAGNOSTICS "ERROR_DIALOG:" "Invalid actint display text" "${input}: option ${option}")
	FILE(READ "${TEST_ROOT}/logfile.txt" log)
	STRING(FIND "${log}" "${input}: option ${option}" pos)
	IF(pos LESS 0)
		MESSAGE(FATAL_ERROR "Log lacks resource/option context: ${log}")
	ENDIF()
ENDFUNCTION()

# The flag deliberately applies to included files as well; reject a mixed legacy include.
FILE(WRITE "${TEST_ROOT}/mixed.scr" "utf8_text\n#include \"legacy.inc\"\n")
reject_actint("${SOURCE_PARSER}" mixed.scr mixed.scb name)

# Exercise every source-parser decoding path, not just the allocating read_text helper.
SET(name "world_map {\nworld_data 0 0 0 {\nname \"${invalid_byte}\"\n}\n}\n")
SET(invItem "invItem \"${invalid_byte}\" {\n}\n")
SET(prm_template "invItem good {\nprm_template \"${invalid_byte}\"\n}\n")
SET(string "fncMenu {\nfncMenuItem {\nstring \"${invalid_byte}\"\n}\n}\n")
FOREACH(option name invItem prm_template string)
	FILE(WRITE "${TEST_ROOT}/bad-${option}.scr" "utf8_text\n${${option}}")
	reject_actint("${SOURCE_PARSER}" "bad-${option}.scr" "bad-${option}.scb" "${option}")
ENDFOREACH()

run_parser("${TEST_ROOT}" 0 "${BINARY_PARSER}" --corrupt unicode.scb bad-binary.scb)
reject_actint("${BINARY_PARSER}" bad-binary.scb unused.scb name)
expect_abort("${TEST_ROOT}" TIMEOUT 10 COMMAND "${BINARY_PARSER}" --invalid-api screen
	DIAGNOSTICS "ERROR_DIALOG:" "aciScreenText::alloc_utf8")
expect_abort("${TEST_ROOT}" TIMEOUT 10 COMMAND "${BINARY_PARSER}" --invalid-api prompt
	DIAGNOSTICS "ERROR_DIALOG:" "aciPromptData::add_utf8_str")
