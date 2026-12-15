INCLUDE("${CMAKE_CURRENT_LIST_DIR}/parser_fixture.cmake")
FILE(MAKE_DIRECTORY "${TEST_ROOT}")

STRING(ASCII 240 166 legacy_text) # CP866 Ёж, intentionally not UTF-8.
SET(unicode_text "Ёж 日本 😀")
SET(keyed_text "@l10n:menu.iSTR_NEW_GAME")
SET(legacy_flag "")
SET(unicode_flag "utf8_text\n")
SET(keyed_flag "")

FUNCTION(script_roundtrip seconds action input output)
 FILE(REMOVE "${TEST_ROOT}/${output}")
 run_parser("${TEST_ROOT}" "${seconds}" "${SOURCE_PARSER}" "${action}" "${input}" "${output}" ${ARGN})
 run_parser("${TEST_ROOT}" "${seconds}" "${BINARY_PARSER}" "${action}" "${output}" unused.scb ${ARGN})
ENDFUNCTION()

FUNCTION(parse_include encoding body)
 FILE(WRITE "${TEST_ROOT}/${encoding}.inc" "${body}")
 FILE(WRITE "${TEST_ROOT}/${encoding}.scr" "${${encoding}_flag}#include \"${encoding}.inc\"\n")
 script_roundtrip(10 --parse "${encoding}.scr" "${encoding}.scb" "${encoding}")
ENDFUNCTION()
