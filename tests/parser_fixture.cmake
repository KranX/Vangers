# Exercise the production parsers, keeping their output with the failing command.
FUNCTION(run_parser dir seconds)
 # Zero leaves the time budget to the enclosing CTest case.
 SET(limit "")
 IF(seconds)
  SET(limit TIMEOUT "${seconds}")
 ENDIF()
 EXECUTE_PROCESS(COMMAND ${ARGN} WORKING_DIRECTORY "${dir}" ${limit}
  RESULT_VARIABLE result OUTPUT_VARIABLE stdout ERROR_VARIABLE stderr)
 IF(NOT result STREQUAL "0")
  MESSAGE(FATAL_ERROR "${ARGN} in ${dir} (${result}): ${stdout}\n${stderr}")
 ENDIF()
ENDFUNCTION()

FUNCTION(expect_abort dir)
 CMAKE_PARSE_ARGUMENTS(PARSE_ARGV 1 args "" "TIMEOUT" "COMMAND;DIAGNOSTICS;ENV")
 IF(NOT args_COMMAND OR NOT args_DIAGNOSTICS OR args_UNPARSED_ARGUMENTS)
  MESSAGE(FATAL_ERROR "Expected COMMAND and DIAGNOSTICS for an abort test")
 ENDIF()
 IF(args_TIMEOUT)
  SET(args_TIMEOUT TIMEOUT "${args_TIMEOUT}")
 ENDIF()
 # Only intentional ErrH.Abort paths exit with live models. Keep leak checks elsewhere.
 EXECUTE_PROCESS(COMMAND "${CMAKE_COMMAND}" -E env "ASAN_OPTIONS=$ENV{ASAN_OPTIONS}:detect_leaks=0"
  ${args_ENV} ${args_COMMAND} WORKING_DIRECTORY "${dir}" ${args_TIMEOUT}
  RESULT_VARIABLE result OUTPUT_VARIABLE stdout ERROR_VARIABLE stderr)
 IF(NOT result STREQUAL "1")
  MESSAGE(FATAL_ERROR "${args_COMMAND}: expected exit 1, got ${result}: ${stdout}\n${stderr}")
 ENDIF()
 FOREACH(expected IN LISTS args_DIAGNOSTICS)
  STRING(FIND "${stderr}" "${expected}" pos)
  IF(pos LESS 0)
   MESSAGE(FATAL_ERROR "${args_COMMAND}: missing '${expected}': ${stdout}\n${stderr}")
  ENDIF()
 ENDFOREACH()
ENDFUNCTION()
