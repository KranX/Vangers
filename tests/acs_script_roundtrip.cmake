INCLUDE("${CMAKE_CURRENT_LIST_DIR}/ui_script_fixture.cmake")
FOREACH(encoding legacy unicode keyed)
 parse_include("${encoding}" "screen {\nid 1\nobject 2 {\nid 2\nstring_len 20\nifont 0\nstring \"${${encoding}_text}\"\n}\n}\n")
ENDFOREACH()

FILE(WRITE "${TEST_ROOT}/invalid.scr" "utf8_text\n#include \"legacy.inc\"\n")
expect_abort("${TEST_ROOT}" TIMEOUT 10 COMMAND "${SOURCE_PARSER}" --parse invalid.scr invalid.scb unicode
 DIAGNOSTICS "Invalid ACS display text" "invalid.scr: option string")
