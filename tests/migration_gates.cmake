# Migration process gates. The baseline is the last commit before the final
# headless-domain batch; update it only when a reviewed binding/system change
# is intentionally merged.
set(GATE_BASELINE "e7f792c92d0ff871cb3e88e958214cede2d70fab")
set(SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/..")

execute_process(
	COMMAND git -C "${SOURCE_DIR}" diff --name-only "${GATE_BASELINE}...HEAD"
	OUTPUT_VARIABLE CHANGED_FILES
	ERROR_VARIABLE GIT_ERROR
	RESULT_VARIABLE GIT_RESULT
)
if(NOT GIT_RESULT EQUAL 0)
	message(STATUS "migration gates skipped: ${GIT_ERROR}")
	return()
endif()

string(REPLACE "\r\n" "\n" CHANGED_FILES "${CHANGED_FILES}")
string(REPLACE "\n" ";" CHANGED_FILES "${CHANGED_FILES}")
foreach(FILE ${CHANGED_FILES})
	if(FILE STREQUAL "")
		continue()
	endif()
	if(FILE MATCHES "\\.(scr|inc)$")
		message(FATAL_ERROR "GATE-03: legacy gameplay script changed after the freeze: ${FILE}")
	endif()
	# src/uvs/univang.cpp is the reviewed rule-binding seam for
	# core::PlanItemWorlds/SelectCryptItem; no other gameplay C++ is allowed.
	if(FILE MATCHES "^src/(units|uvs|actint|iscreen|3d|particle|terra|dast|sound)/" AND
	   NOT FILE STREQUAL "src/uvs/univang.cpp")
		message(FATAL_ERROR "GATE-02: gameplay C++ changed after Phase 3: ${FILE}")
	endif()
endforeach()
message(STATUS "migration gates passed")
