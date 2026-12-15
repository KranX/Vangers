if(NOT DEFINED VANGERS_MOD OR NOT EXISTS "${VANGERS_MOD}")
	message(FATAL_ERROR "vangers_mod executable not found: ${VANGERS_MOD}")
endif()
if(NOT DEFINED SOURCE_DIR)
	message(FATAL_ERROR "SOURCE_DIR is required")
endif()

function(normalize_output out_var input)
	string(REPLACE "\r\n" "\n" value "${input}")
	string(REPLACE "\r" "\n" value "${value}")
	set(${out_var} "${value}" PARENT_SCOPE)
endfunction()

function(run_mod_gate mod command output_file)
	set(expected_path "${SOURCE_DIR}/tests/mod_golden/${output_file}")
	if(NOT EXISTS "${expected_path}")
		message(FATAL_ERROR "missing golden file: ${expected_path}")
	endif()
	if(command STREQUAL "validate")
		set(args mod validate "${SOURCE_DIR}/scripts/mods/${mod}")
	elseif(command STREQUAL "schema")
		set(args mod schema "${SOURCE_DIR}/scripts/mods/${mod}")
	elseif(command STREQUAL "hash")
		set(args mod hash "${SOURCE_DIR}/scripts/mods/${mod}")
	else()
		message(FATAL_ERROR "unknown command: ${command}")
	endif()
	execute_process(
		COMMAND "${VANGERS_MOD}" ${args}
		RESULT_VARIABLE result
		OUTPUT_VARIABLE output
		ERROR_VARIABLE error
	)
	if(NOT result EQUAL 0)
		message(FATAL_ERROR "vangers ${args} failed (${result}): ${error}")
	endif()
	normalize_output(output "${output}")
	file(READ "${expected_path}" expected)
	normalize_output(expected "${expected}")
	if(NOT output STREQUAL expected)
		message(FATAL_ERROR
			"mod ${command} output changed for ${mod} (${output_file})\n"
			"--- expected ---\n${expected}\n--- actual ---\n${output}"
		)
	endif()
endfunction()

foreach(mod turret control_point snake timed_race snake_campaign bzone_beacon)
	run_mod_gate("${mod}" validate "${mod}.validate.txt")
	run_mod_gate("${mod}" schema "${mod}.schema.toml")
	run_mod_gate("${mod}" hash "${mod}.hash.txt")
endforeach()

message(STATUS "mod_api_ci: validate/schema/hash golden gates passed")
