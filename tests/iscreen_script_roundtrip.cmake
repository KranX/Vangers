INCLUDE("${CMAKE_CURRENT_LIST_DIR}/ui_script_fixture.cmake")
FOREACH(encoding unicode legacy keyed)
	SET(text "${${encoding}_text}")
	# FILE(WRITE) uses text mode on Windows: explicit CRLF would become CRCRLF.
	# Native LF/CRLF both describe three lines, with no final terminator.
	SET(body_text "${text}")
	SET(resource "${encoding}.txt")
	IF(encoding STREQUAL "keyed")
		SET(body_text "NEW GAME")
		FILE(MAKE_DIRECTORY "${TEST_ROOT}/resource/iscreen/text/eng")
		FILE(WRITE "${TEST_ROOT}/resource/iscreen/text/eng/credits1.txt" "${body_text}\n\n${body_text}")
		SET(resource "@resource:credits.A")
	ENDIF()
	FILE(WRITE "${TEST_ROOT}/${encoding}.txt" "${body_text}\n\n${body_text}")
	SET(body "text_object 1 \"${text}\" \"${resource}\"\nScreen \"screen\" {\ndefault_obj \"obj\"\nObject \"obj\" {\nprompt_text \"${text}\"\ntext \"${resource}\"\ns_text \"${resource}\"\nElement STRING {\nid \"large\"\nstring \"${text}\"\n}\nElement S_STRING {\nstring \"${text}\"\n}\n}\n}\ndefault_scr \"screen\"\n")
	parse_include("${encoding}" "${body}")
	STRING(REPLACE "Screen \"screen\"" "text_flow 0\nScreen \"screen\"" flow_inc "${body}")
	FILE(WRITE "${TEST_ROOT}/flow-${encoding}.inc" "${flow_inc}")
	FILE(WRITE "${TEST_ROOT}/flow-${encoding}.scr" "${${encoding}_flag}text_flow 240\n#include \"flow-${encoding}.inc\"\n")
	script_roundtrip(10 --parse "flow-${encoding}.scr" "flow-${encoding}.scb" "${encoding}" flow)
ENDFOREACH()

# An explicit UTF-8 include must not silently reinterpret legacy bytes.
FILE(WRITE "${TEST_ROOT}/invalid.scr" "utf8_text\n#include \"legacy.inc\"\n")
expect_abort("${TEST_ROOT}" COMMAND "${SOURCE_PARSER}" --parse invalid.scr invalid.scb unicode
 DIAGNOSTICS "Invalid iscreen display text" "invalid.scr: option text_object")

FOREACH(width -1 801)
 FILE(WRITE "${TEST_ROOT}/invalid-flow.scr" "text_flow ${width}\n")
 expect_abort("${TEST_ROOT}" TIMEOUT 10 COMMAND "${SOURCE_PARSER}" --parse invalid-flow.scr invalid-flow.scb unicode
  DIAGNOSTICS "Invalid text_flow width")
ENDFOREACH()

# All resource-marker entry points must use the normal contextual parser error.
FOREACH(option text_object text s_text)
 SET(body "text_object 1 \"Caption\" \"@resource:history.typo\"\n")
 IF(NOT option STREQUAL "text_object")
  SET(body "Screen \"screen\" {\nObject \"obj\" {\n${option} \"@resource:history.typo\"\n}\n}\n")
 ENDIF()
 SET(input "bad-resource-${option}.scr")
 FILE(WRITE "${TEST_ROOT}/${input}" "${body}")
 expect_abort("${TEST_ROOT}" COMMAND "${SOURCE_PARSER}" --parse "${input}" "bad-resource-${option}.scb" keyed
  DIAGNOSTICS "Invalid iscreen text resource" "${input}: option ${option}" "history.typo" "ERROR_DIALOG:")
ENDFOREACH()

# A valid SCB can also reference a role omitted from a broken baseline manifest.
FILE(MAKE_DIRECTORY "${TEST_ROOT}/bad-catalog")
FILE(COPY "$ENV{VANGERS_LOCALES}/en" DESTINATION "${TEST_ROOT}/bad-catalog")
FILE(READ "${TEST_ROOT}/bad-catalog/en/manifest.toml" manifest)
STRING(REGEX REPLACE "\"credits[.]A\" = [^\n]*\n" "" manifest "${manifest}")
FILE(WRITE "${TEST_ROOT}/bad-catalog/en/manifest.toml" "${manifest}")
expect_abort("${TEST_ROOT}" ENV "VANGERS_LOCALES=${TEST_ROOT}/bad-catalog"
 COMMAND "${BINARY_PARSER}" --parse keyed.scb unused.scb keyed
 DIAGNOSTICS "Invalid iscreen text resource" "keyed.scb: option text_object" "credits.A" "ERROR_DIALOG:")
