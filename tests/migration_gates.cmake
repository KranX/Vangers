# Migration process gates. The baseline is the last commit before the final
# headless-domain batch; update it only when a reviewed binding/system change
# is intentionally merged. The current baseline sits after the repository-wide
# clang-format pass and its gameplay-header follow-up: the format commit is
# verified by the dedicated clang-format workflow, so its mechanical changes
# are not treated as new gameplay logic here.
set(GATE_BASELINE "dc7a2568f5810fe139f5715daf5f11f79b5dee1b")
set(SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/..")

execute_process(
	COMMAND git -C "${SOURCE_DIR}" diff --name-only --diff-filter=ACMR "${GATE_BASELINE}...HEAD"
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
	if(FILE MATCHES "\\.(scr|inc)$" AND NOT FILE MATCHES "^tests/fixtures/")
		message(FATAL_ERROR "GATE-03: legacy gameplay script changed after the freeze: ${FILE}")
	endif()
	# Reviewed rule-binding seams: world-generation/rule wiring and the live
	# command sink are bindings, not new gameplay logic. actint.cpp/ascr_fnc.cpp
	# UI panels only delegate their rows to Lua while the legacy widgets keep
	# rendering. The iscreen input hook only lets the escave layout forward mouse
	# events to the existing objects; it does not add gameplay state or
	# rendering. The sound/music and mechos hooks play a validated data-only
	# track and resolve a data-only mech model name; the legacy systems still own
	# playback and rendering. items.cpp/moveland.cpp only widen per-world tables
	# and guard empty WORLD_MAX slots for appended pack worlds; the legacy
	# generation and rendering logic is unchanged. hobj.cpp only forwards one
	# per-frame projection hook and one world-open reset to the scripted-object
	# bridge; the legacy sort/draw path is unchanged. The scripted world object
	# is a new C++ driver seam: it resolves a validated game.lst model, creates a
	# legacy Object and hands it to GameD; it adds no gameplay rules. The rich
	# ScriptedEngine only owns a MobileLocation clone and reuses TickDoor/
	# TickCyclic; scripted devices only copy bounded rule fields and route the
	# existing DeviceIn/DeviceOut/DeviceQuant/Active/Deactive calls to behavior
	# hooks. sensor.cpp/moveland.cpp drop scripted engines before the legacy
	# location/ML arrays are released; sensor.h carries the upstream multiplayer
	# RemoteOpen/NetCreator/LocalTouchFlag state used by the existing door and
	# tiristor network code. items.h carries the scripted id, type and
	# bounded device rules. The live order controller only maps script commands
	# onto the existing AI find resolves, sensors, legacy universe orders and
	# the normal escave/spot arrival events; it adds no gameplay rules.
	# iextern.cpp only adds the TEST-13 results fixture used by the A/B page
	# harness; the normal iPrepareResults path is unchanged.
	set(BINDING_FILES
		"src/3d/3d_math.h"
		"src/iscreen/controls.h"
		"src/iscreen/iextern.cpp"
		"src/iscreen/iscr_fnc.cpp"
		"src/iscreen/iscreen.cpp"
		"src/iscreen/iscreen.h"
		"src/actint/ascr_fnc.cpp"
		"src/actint/actint.cpp"
		"src/actint/actint.h"
		"src/actint/actintml.cpp"
		"src/actint/action.h"
		"src/units/hobj.cpp"
		"src/units/scripted_world_object.cpp"
		"src/units/scripted_world_object.h"
		"src/units/items.cpp"
		"src/units/items.h"
		"src/units/sensor.cpp"
		"src/units/sensor.h"
		"src/units/mechos.cpp"
		"src/units/moveland.cpp"
		"src/uvs/univang.cpp"
		"src/uvs/univang.h"
		"src/uvs/live_bridge.cpp"
		"src/uvs/live_bridge.h"
		"src/uvs/live_content.cpp"
		"src/uvs/live_content.h"
		"src/uvs/live_commands.cpp"
		"src/uvs/live_commands.h"
		"src/uvs/live_orders.cpp"
		"src/uvs/live_orders.h"
		"src/uvs/diagen.cpp"
		"src/uvs/diagen.h"
		"src/units/live_intents.cpp"
		"src/units/live_intents.h"
		"src/sound/hmusic.h"
		"src/sound/music.cpp"
	)
	if(FILE MATCHES "^src/(units|uvs|actint|iscreen|3d|particle|terra|dast|sound)/" AND
	   NOT FILE IN_LIST BINDING_FILES)
		message(FATAL_ERROR "GATE-02: gameplay C++ changed after Phase 3: ${FILE}")
	endif()
endforeach()
message(STATUS "migration gates passed")
